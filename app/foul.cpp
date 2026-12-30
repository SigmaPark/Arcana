/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#include "foul.hpp"
#include "gather.hpp"

#include <algorithm>
#include <map>
#include <numeric>
#include <regex>
#include <set>

namespace acn{
	struct Check;

	static auto Broken(std::vector<Check> const &checks)->std::vector<Foul>;
	static auto Lambda_fouls(Lambda const &lambda, Shape const &shape)->std::vector<Foul>;
	static auto Loop_fouls(Loop const &loop, Shape const &shape)->std::vector<Foul>;

	static auto Repeats(
		Token_itr const itr, std::string const &name, Token_itr const end
	)->bool;

	static auto Ternary_fouls(Span const &ternary, Shape const &shape)->std::vector<Foul>;
	static auto Tie_fouls(Shape const &shape)->std::vector<Foul>;
	static auto Shape_fouls(Shape const &shape)->std::vector<Foul>;

	static auto Nof_repeated_loops(std::vector<Shape> const &shapes)->int;
	static auto Nof_loops_at(std::vector<Shape> const &shapes, unsigned const offset)->int;

	static auto Loops_around(
		std::vector<Shape> const &shapes, std::vector<Assertion> const &asserts
	)->std::map<std::string, int>;

	static auto is_defined(std::string const &name, std::vector<Shape> const &shapes)->bool;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

struct acn::Check{
	bool is_broken;
	Foul foul;
};

auto acn::Broken(std::vector<Check> const &checks)->std::vector<Foul>{
	std::vector<Foul> res;

	for(Check const &c : checks){
		if(c.is_broken){
			res.push_back(c.foul);
		}
	}

	return res;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto acn::Lambda_fouls(Lambda const &lambda, Shape const &shape)->std::vector<Foul>{
	std::string const place = "in " + shape.name;

	return
		Broken(
			{
				{
					!lambda.takes_all.empty(),
					{ lambda.line, "capture-all", "[" + lambda.takes_all + "] " + place }
				},
				{
					lambda.is_called && shape.nesting_at(lambda.whole.from) > 1,
					{ lambda.line, "nested-iife", place }
				},
				{
					lambda.is_called && !lambda.initializes,
					{ lambda.line, "iife-not-init", place }
				}
			}
		)
	;
}

auto acn::Loop_fouls(Loop const &loop, Shape const &shape)->std::vector<Foul>{
	Token_itr const first = token_in(shape, loop.whole.from);
	Token_itr const body = is(first, "do") ? first + 1 : past(first + 1);

	return
		Broken(
			{
				{
					is(body, ";") || ( is(body, "{") && is(body + 1, "}") ),
					{ loop.line, "empty-loop", "in " + shape.name }
				}
			}
		)
	;
}

auto acn::Repeats(
	Token_itr const itr, std::string const &name, Token_itr const end
)->bool{
	return
		is(itr + 1, name)
		&& ( is(itr, "?") ? is(itr + 2, ":") : is(itr, ":") && itr + 2 >= end )
	;
}

auto acn::Ternary_fouls(Span const &ternary, Shape const &shape)->std::vector<Foul>{
	Token_itr const first = token_in(shape, ternary.from), name = first - 2, before = first - 3;

	bool const  
		is_assigned
		= is(first - 1, "=") && is_name(name)
		&& ( is(before, ";") || is(before, "{") || is(before, "}") || is(before, ")") )
	;

	Token_itr const end = token_in(shape, ternary.to);
	Token_itr itr = first;

	while( itr != end && !Repeats(itr, name->text, end) ){
		++itr;
	}

	return
		Broken(
			{
				{
					is_assigned && itr != end,
					{ first->line, "self-ternary", name->text + " in " + shape.name }
				}
			}
		)
	;
}

auto acn::Tie_fouls(Shape const &shape)->std::vector<Foul>{
	std::vector<Foul> res;

	for(Token_itr itr = shape.begin; itr != shape.end; ++itr){
		if(  is(itr, "tie") && is(itr + 1, "(") && is( past(itr + 1), "=" )  ){
			res.push_back({ itr->line, "tie-assign", "in " + shape.name });
		}
	}

	return res;
}

auto acn::Shape_fouls(Shape const &shape)->std::vector<Foul>{
	std::vector<Foul> const  
		in_lambdas
		= gathered(
			shape.lambdas,
			[&shape](Lambda const &l)->std::vector<Foul>{ return Lambda_fouls(l, shape); }
		),
		in_loops
		= gathered(
			shape.loops,
			[&shape](Loop const &l)->std::vector<Foul>{ return Loop_fouls(l, shape); }
		),
		in_ternaries
		= gathered(
			shape.ternaries,
			[&shape](Span const &s)->std::vector<Foul>{ return Ternary_fouls(s, shape); }
		)
	;

	return joined_all( { in_lambdas, in_loops, in_ternaries, Tie_fouls(shape) } );
}

auto acn::fouls_of(Source const &src, std::vector<Shape> const &shapes)->std::vector<Foul>{
	static std::regex const  
		Switched_off("(^|\\n)[ \\t]*#[ \\t]*(define[ \\t]+NDEBUG|(define|undef)[ \\t]+assert)\\b")
	;

	std::smatch match;
	bool const is_off = std::regex_search(src.text, match, Switched_off);

	unsigned const  
		line
		= 1
		+ static_cast<unsigned>(
			std::count(
				src.text.cbegin(), is_off ? match[1].second : src.text.cbegin(), '\n'
			)
		)
	;

	return
		joined_all(
			{
				gathered(shapes, Shape_fouls),
				is_off
				? std::vector<Foul>{  { line, "assert-disabled", "asserts must stay active" }  }
				: std::vector<Foul>{}
			}
		)
	;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto acn::Nof_repeated_loops(std::vector<Shape> const &shapes)->int{
	std::size_t res = 0;

	for(Shape const &shape : shapes){
		std::set<std::string> heads;

		for(Loop const &loop : shape.loops){
			heads.insert(loop.head);
		}

		res += shape.loops.size() - heads.size();
	}

	return static_cast<int>(res);
}

auto acn::Nof_loops_at(std::vector<Shape> const &shapes, unsigned const offset)->int{
	std::vector<Loop> const  
		loops
		= gathered( shapes, [](Shape const &s)->std::vector<Loop>{ return s.loops; } )
	;

	return
		static_cast<int>(
			std::count_if(
				loops.cbegin(), loops.cend(),
				[offset](Loop const &loop)->bool{ return loop.repeated.has(offset); }
			)
		)
	;
}

auto acn::Loops_around(
	std::vector<Shape> const &shapes, std::vector<Assertion> const &asserts
)->std::map<std::string, int>{
	std::map<std::string, int> res;

	for(Assertion const &a : asserts){
		int &nof_loops = res[a.text];
		nof_loops = std::max( nof_loops, Nof_loops_at(shapes, a.span.from) );
	}

	return res;
}

auto acn::is_defined(std::string const &name, std::vector<Shape> const &shapes)->bool{
	return
		std::any_of(
			shapes.cbegin(), shapes.cend(),
			[&name](Shape const &s)->bool{ return s.name == name; }
		)
	;
}

auto acn::broken_promises(
	Source const &base, std::vector<Shape> const &base_shapes,
	Source const &src, std::vector<Shape> const &shapes
)->std::vector<Foul>{
	std::vector<Check> checks;
	std::map<std::string, int> const kept = Loops_around(shapes, src.asserts);

	for( auto const &[text, nof_loops] : Loops_around(base_shapes, base.asserts) ){
		auto const itr = kept.find(text);
		bool const is_gone = itr == kept.cend();
		std::string const statement = "assert(" + text + ")";

		checks.push_back(
			{  is_gone, { 1, "assert-changed", statement + " is gone or reworded" }  }
		);

		checks.push_back(
			{
				!is_gone && itr->second < nof_loops,
				{ 1, "assert-bypassed", statement + " left its loop" }
			}
		);
	}

	for(Shape const &s : base_shapes){
		checks.push_back(
			{
				!is_defined(s.name, shapes),
				{ 1, "lost-function", s.name + " no longer exists" }
			}
		);
	}

	checks.push_back(
		{
			Nof_repeated_loops(shapes) > Nof_repeated_loops(base_shapes),
			{ 1, "loop-split", "more loops run over the same thing twice" }
		}
	);

	return Broken(checks);
}
