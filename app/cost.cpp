/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#include "cost.hpp"
#include "gather.hpp"

#include <algorithm>
#include <map>
#include <numeric>
#include <set>

namespace{
	namespace inner{
		using namespace acn;

		struct Weight;

		enum class Reach{ none, read, write };

		auto Reach_through(Lambda const &lambda, State const &state)->Reach;
		auto Weight_at(Shape const &shape, State const &state, unsigned const offset)->int;
		auto Load_at(Shape const &shape, unsigned const offset)->int;
		auto Chunk_of(Shape const &shape)->double;
		auto is_index(Token_itr const open, Shape const &shape)->bool;
		auto is_whole_number(Token const &t)->bool;
		auto is_nameless(Token_itr const itr, Shape const &shape)->bool;
		auto Single_uses(std::vector<Local> const &locals)->std::vector<Item>;
		auto Single_places(std::vector<Lambda> const &lambdas)->std::vector<Item>;
		auto Cast_end(Token_itr itr)->Token_itr;
		auto Computed_tokens(Token_itr const open)->int;
		auto Weigh(Token_itr const itr)->Weight;
	}
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

struct inner::Weight{
	Token_itr next;
	int value;
};
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto inner::Reach_through(Lambda const &lambda, State const &state)->Reach{
	auto const itr = lambda.captures.find(state.is_member ? "this" : state.name);

	return
		itr != lambda.captures.cend() ? itr->second ? Reach::write : Reach::read
		: lambda.takes_all.empty() ? Reach::none
		: lambda.takes_all == "&" || lambda.is_mutable ? Reach::write
		: Reach::read
	;
}

auto inner::Weight_at(Shape const &shape, State const &state, unsigned const offset)->int{
	if( !state.live.has(offset) ){
		return 0;
	}

	Reach reach = Reach::write;

	for(Lambda const &l : shape.lambdas){
		if( l.body.has(offset) && state.decl < l.whole.from ){
			reach = std::min( reach, Reach_through(l, state) );
		}
	}

	return
		reach == Reach::none ? 0
		: state.nof_read + (reach == Reach::write ? 2 * state.nof_write : 0)
	;
}

auto inner::Load_at(Shape const &shape, unsigned const offset)->int{
	return
		std::accumulate(
			shape.states.cbegin(), shape.states.cend(), 0,
			[&shape, offset](int const sum, State const &state)->int{
				return sum + Weight_at(shape, state, offset);
			}
		)
	;
}

auto inner::Chunk_of(Shape const &shape)->double{
	std::map<unsigned, double> own;

	for(Token_itr itr = shape.begin; itr != shape.end; ++itr){
		++own[shape.owner_at(itr->offset)];
	}

	double sum = 0;

	for(auto const &[owner, n] : own){
		sum += n * n;
	}

	return sum;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto inner::is_index(Token_itr const open, Shape const &shape)->bool{
	Token_itr const name = open - 1;
	bool const is_member = is(open - 2, ".") || is(open - 2, "->");

	return
		shape.unindexed.count(name->offset) == 0
		&& (
			is(open, "[") ? takes_arguments(name) && !is(name, ">")
			: is(open, "(") && is_name(name)
			&& ( !is_member || is(name, "at") || name->text.size() <= 2 )
		)
	;
}

auto inner::is_whole_number(Token const &t)->bool{
	return
		t.kind == CXToken_Literal && t.text.find_first_of(".\"") == std::string::npos
	;
}

auto inner::is_nameless(Token_itr const itr, Shape const &shape)->bool{
	bool const  
		is_member
		= ( is(itr - 1, ".") || is(itr - 1, "->") ) && ( is(itr, "first") || is(itr, "second") ),
		is_get
		= is(itr, "get") && is(itr + 1, "<") && is_whole_number(itr[2]) && is(itr + 3, ">")
	;

	Token_itr const end = is_index(itr, shape) ? closer(itr) : itr;

	return
		is_member || is_get
		|| (
			std::any_of(itr, end, is_whole_number)
			&& std::all_of(
				itr + 1, end,
				[](Token const &t)->bool{
					return is_whole_number(t) || t.text == "," || t.text == "-";
				}
			)
		)
	;
}

auto inner::Single_uses(std::vector<Local> const &locals)->std::vector<Item>{
	return
		mapped_if(
			locals,
			[](Local const &l)->bool{
				static int constexpr Max_width = 100;
				return l.nof_uses == 1 && !l.is_used_in_loop && l.inlined_width <= Max_width;
			},
			[](Local const &l)->Item{  return{ l.line, "'" + l.name + "' is read once", 1 };  }
		)
	;
}

auto inner::Single_places(std::vector<Lambda> const &lambdas)->std::vector<Item>{
	return
		mapped_if(
			lambdas,
			[](Lambda const &l)->bool{ return !l.is_called && l.nof_uses == 1; },
			[](Lambda const &l)->Item{
				return
					{ l.line, "lambda '" + l.name + "' is used at one place", 1 + l.nof_parms }
				;
			}
		)
	;
}

auto acn::unearned_names(Shape const &shape)->std::vector<Item>{
	std::vector<Item>  
		res
		= joined_all(
			{ inner::Single_uses(shape.locals), inner::Single_places(shape.lambdas) }
		)
	;

	for(Token_itr itr = shape.begin; itr != shape.end; ++itr){
		if( inner::is_nameless(itr, shape) ){
			std::string const access = joined( itr - 1, past(itr) );
			res.push_back({ itr->line, "nameless access '" + access + "'", 1 });
		}
	}

	return res;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto inner::Cast_end(Token_itr itr)->Token_itr{
	for(int depth = 1; depth > 0;){
		++itr;
		depth += is(itr + 1, "<") ? 1 : is(itr + 1, ">") ? -1 : is(itr + 1, ">>") ? -2 : 0;
	}

	return itr + 2;
}

auto inner::Computed_tokens(Token_itr const open)->int{
	int res = 0;

	for( Token_itr const first : captures_in(open) ){
		Token_itr last = first;

		while( !is(last, ",") && !is(last, "]") ){
			last = past(last);
		}

		Token_itr const  
			assign
			= std::find_if( first, last, [](Token const &t)->bool{ return t.text == "="; } )
		;

		res += last - assign > 2 ? static_cast<int>(last - first) : 0;
	}

	return res;
}

auto inner::Weigh(Token_itr const itr)->Weight{
	static std::set<std::string> const  
		Qualifiers
		= { "const", "constexpr", "noexcept", "inline", "static", "typename", "::" }
	;

	bool const is_scope = is_name(itr) && is(itr + 1, "::");

	if( is_scope || Qualifiers.count(itr->text) != 0 ){
		return{ itr + 1, 0 };
	}

	if( is(itr, "static_cast") ){
		return{ Cast_end(itr), -2 };
	}

	bool const  
		is_introducer
		= is(itr, "[") && !is(itr + 1, "[") && !is(itr - 1, "[")
		&& ( !takes_arguments(itr - 1) || is(itr - 1, ">") )
		&& (  is( past(itr), "(" ) || is( past(itr), "{" )  )
	;

	return is_introducer ? Weight{ past(itr), 2 + Computed_tokens(itr) } : Weight{ itr + 1, 1 };
}

auto acn::volume_of(Source const &src)->int{
	Token_itr const end = token_at(src.tokens, src.limit);
	int sum = 0;

	for(Token_itr itr = src.tokens.cbegin() + 1; itr < end;){
		inner::Weight const w = inner::Weigh(itr);
		sum += w.value;
		itr = w.next;
	}

	return sum;
}

auto acn::nof_tokens(Source const &src)->int{
	return static_cast<int>( token_at(src.tokens, src.limit) - src.tokens.cbegin() ) - 1;
}

auto acn::cost_of(Shape const &shape)->Cost{
	static int constexpr Function_fee = 20;
	std::vector<Item> const names = unearned_names(shape);
	double load = 0, depth = 0;

	for(Token_itr itr = shape.begin; itr != shape.end; ++itr){
		int const d = shape.depth_at(itr->offset);
		load += inner::Load_at(shape, itr->offset);
		depth += d * d;
	}

	long const  
		nof_stored
		= std::count_if(
			shape.lambdas.cbegin(), shape.lambdas.cend(),
			[](Lambda const &l)->bool{ return !l.is_called; }
		)
	;

	return
		{
			load,
			std::accumulate(
				names.cbegin(), names.cend(), 0.0,
				[](double const sum, Item const &item)->double{ return sum + item.price; }
			),
			inner::Chunk_of(shape),
			static_cast<double>( Function_fee * (1 + shape.nof_local_members + nof_stored) ),
			depth
		}
	;
}
