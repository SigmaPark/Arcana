/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#include "gather.hpp"
#include "node.hpp"

#include <algorithm>

namespace acn{
	static auto is_called(Token_itr first, Token_itr last)->bool;
	static auto Nof_uses(std::string const &name, Token_itr itr, unsigned const end)->int;

	static auto Captures_of(
		Token_itr const open, bool const is_mutable
	)->std::map<std::string, bool>;

	static auto Capture_roots(
		std::vector<Alias> const &aliases, std::map<std::string, bool> captures
	)->std::map<std::string, bool>;

	static auto Lambda_of(
		Source const &src, Node const &node, std::vector<Alias> const &aliases
	)->Lambda;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto acn::is_called(Token_itr first, Token_itr last)->bool{
	while( is(first - 1, "(") && is(last, ")") && !takes_arguments(first - 2) ){
		--first;
		++last;
	}

	return is(last, "(");
}

auto acn::Nof_uses(std::string const &name, Token_itr itr, unsigned const end)->int{
	int res = 0;

	for(; itr->offset < end; ++itr){
		res
		+= itr->text == name
		&& ( is(itr + 1, "(") || is(itr - 1, ",") || is(itr - 1, "(") );
	}

	return res;
}

auto acn::Captures_of(Token_itr const open, bool const is_mutable)->std::map<std::string, bool>{
	std::map<std::string, bool> res;

	for( Token_itr const itr : captures_in(open) ){
		bool const by_ref = is(itr, "&"), by_deref = is(itr, "*");
		Token_itr const name = by_ref || by_deref ? itr + 1 : itr;

		if( is(name + 1, ",") || is(name + 1, "]") || is(name + 1, "...") ){
			res.insert(
				{ name->text, by_ref || ( is(name, "this") && !by_deref ) || is_mutable }
			);
		}
	}

	return res;
}

auto acn::Capture_roots(
	std::vector<Alias> const &aliases, std::map<std::string, bool> captures
)->std::map<std::string, bool>{
	for(auto alias = aliases.crbegin(); alias != aliases.crend(); ++alias){
		if(
			auto const itr = captures.find(alias->name);
			itr != captures.cend() && !alias->root.empty()
		){
			captures.insert({ alias->root, !alias->is_const && itr->second });
		}
	}

	return captures;
}

auto acn::Lambda_of(
	Source const &src, Node const &node, std::vector<Alias> const &aliases
)->Lambda{
	Token_itr const first = token_at(src.tokens, node.span.from);
	Token_itr const last = token_at(src.tokens, node.span.to);
	unsigned const body = span_of( children_of(node.cursor).back() ).from;

	Token_itr const  
		before
		= [first]{
			Token_itr res = first - 1;

			while( is(res, "(") ){
				--res;
			}

			return res;
		}()
	;

	bool const  
		is_assigned = is(before, "="),
		is_braced
		= is(before, "{") && is_name(before - 1) && !is(before - 2, "return"),
		is_mutable
		= std::any_of(
			first, token_at(src.tokens, body),
			[](Token const &t)->bool{ return t.text == "mutable"; }
		)
	;

	std::string const name = is_assigned ? (before - 1)->text : "";
	Token_itr const mark = first + 1;
	bool const takes_all = is(mark + 1, "]") || is(mark + 1, ",");

	return
		{
			node.span, { body, node.span.to }, line_of(node.cursor), nof_parameters(node.cursor),
			is_called(first, last), is_assigned || is_braced, is_mutable,
			name, Nof_uses(name, last, node.scope_end),
			takes_all && ( is(mark, "&") || is(mark, "=") ) ? mark->text : "",
			Capture_roots( aliases, Captures_of(first, is_mutable) )
		}
	;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto acn::lambdas_of(
	Source const &src, std::vector<Node> const &nodes, std::vector<Alias> const &aliases
)->std::vector<Lambda>{
	return
		mapped_if(
			nodes,
			[](Node const &n)->bool{ return n.kind == CXCursor_LambdaExpr; },
			[&src, &aliases](Node const &n)->Lambda{ return Lambda_of(src, n, aliases); }
		)
	;
}
