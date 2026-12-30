/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#include "gather.hpp"
#include "node.hpp"

#include <algorithm>
#include <array>
#include <set>

namespace{
	namespace inner{
		using namespace acn;

		auto Root_of(CXCursor const cursor)->std::string;
		auto Bindings_of(Token_itr itr, State const &whole)->std::vector<State>;
		auto Handle_of(CXType const type, State const &s, std::string const &path)->State;
		auto Declared(Source const &src, Node const &node)->std::vector<State>;
		auto Computed_captures(Lambda const &lambda, Source const &src)->std::vector<State>;
		auto Members_of(CXCursor const function, Source const &src)->std::vector<State>;
		auto Alias_of(Source const &src, Node const &node)->std::vector<Alias>;
		auto Index_key(Token_itr const name)->std::string;
		auto Split_by_index(State const &s, Token_itr itr, unsigned const end)->State;
	}
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto acn::is_unnamed(std::string const &name)->bool{ return name.empty() || name[0] == '['; }

auto acn::is_constexpr(Tokens const &tokens, Node const &node)->bool{
	Token_itr itr = token_at(tokens, node.statement);

	while( itr->offset < node.span.to && !is(itr, "=") && !is(itr, "constexpr") ){
		++itr;
	}

	return is(itr, "constexpr");
}

auto inner::Root_of(CXCursor const cursor)->std::string{
	if( clang_getCursorKind(cursor) == CXCursor_DeclRefExpr ){
		return name_of(cursor);
	}

	for( CXCursor const c : children_of(cursor) ){
		if( std::string const root = Root_of(c); !root.empty() ){
			return root;
		}
	}

	return "";
}

auto inner::Bindings_of(Token_itr itr, State const &whole)->std::vector<State>{
	std::vector<State> res;

	while( !is(itr, "[") ){
		++itr;
	}

	for( ; !is(itr, "]"); ++itr ){
		if( is_name(itr) ){
			res.push_back({ itr->text, whole.live, whole.decl, 1, whole.nof_write != 0, false });
		}
	}

	return res;
}

auto inner::Handle_of(CXType const type, State const &s, std::string const &path)->State{
	CXType const  
		canonical = clang_getCanonicalType(type),
		object = is_reference(type) ? clang_getPointeeType(canonical) : canonical
	;

	State res = s;

	if(object.kind == CXType_Pointer){
		CXType const pointee = clang_getPointeeType(object);
		int const n = nof_leaves(pointee, path);
		res.nof_read += n;
		res.nof_write += clang_isConstQualifiedType(pointee) ? 0 : n;
	}
	else if(
		std::string const name = text_of( clang_getTypeSpelling(type) );
		name.find("iterator") != std::string::npos
	){
		++res.nof_read;
		res.nof_write += name.find("const_iterator") == std::string::npos;
	}

	return res;
}

auto inner::Declared(Source const &src, Node const &node)->std::vector<State>{
	CXType const type = clang_getCursorType(node.cursor);
	Token_itr const first = token_at(src.tokens, node.span.from);

	bool const  
		is_fixed
		= is_constexpr(src.tokens, node)
		&& bare_name(type).find("(lambda") == std::string::npos
	;

	if( (node.kind != CXCursor_VarDecl && node.kind != CXCursor_ParmDecl) || is_fixed ){
		return{};
	}

	bool const is_ref = is_reference(type);
	CXType const canonical = clang_getCanonicalType(type);
	CXType const object = is_ref ? clang_getPointeeType(canonical) : canonical;
	Token_itr const next = token_at(src.tokens, node.span.to);
	int const n = nof_leaves(object, src.path);

	State const  
		whole{
			name_of(node.cursor),
			{ is(next, ";") ? next->offset + 1 : node.span.to, node.scope_end },
			node.span.from, n, clang_isConstQualifiedType(object) ? 0 : n, false
		}
	;

	if(node.kind == CXCursor_ParmDecl){
		return
			whole.name.empty() ? std::vector<State>{}
			: std::vector<State>{ Handle_of(type, whole, src.path) }
		;
	}

	if( is_unnamed(whole.name) ){
		return is_ref ? std::vector<State>{} : Bindings_of(first, whole);
	}

	return
		is_ref && !makes_temporary(node.cursor, src.tokens) ? std::vector<State>{}
		: std::vector<State>{ whole }
	;
}

auto inner::Computed_captures(Lambda const &lambda, Source const &src)->std::vector<State>{
	std::vector<State> res;

	for(  Token_itr const itr : captures_in( token_at(src.tokens, lambda.whole.from) )  ){
		if( is_name(itr) && is(itr + 1, "=") ){
			res.push_back(
				{ itr->text, lambda.body, lambda.body.from, 1, lambda.is_mutable, false }
			);
		}
	}

	return res;
}

auto inner::Members_of(CXCursor const function, Source const &src)->std::vector<State>{
	return
		gathered(
			children_of( clang_getCursorSemanticParent(function) ),
			[&src, live = span_of(function), is_const = clang_CXXMethod_isConst(function) != 0](
				CXCursor const member
			)->std::vector<State>{
				CXType const type = clang_getCursorType(member);

				if( clang_getCursorKind(member) != CXCursor_FieldDecl ){
					return{};
				}

				int const n = nof_leaves(type, src.path);
				bool const is_fixed = is_const || clang_isConstQualifiedType(type);
				return{  State{ name_of(member), live, 0, n, is_fixed ? 0 : n, true }  };
			}
		)
	;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto inner::Index_key(Token_itr const name)->std::string{
	static std::set<std::string> const Fixed_members = { "back", "x", "y", "z", "w" };

	if( is(name - 1, "(") && is(name - 2, ">") && is(name - 4, "<") && is(name - 5, "get") ){
		return(name - 3)->text;
	}

	Token_itr const member = is(name + 1, ".") ? name + 2 : name;

	if( member != name && is(member, "front") ){
		return "0";
	}

	if( member != name && Fixed_members.count(member->text) != 0 ){
		return member->text;
	}

	Token_itr const open = member + 1;

	bool const  
		is_fixed
		= ( member == name || is(member, "at") ) && ( is(open, "[") || is(open, "(") )
		&& std::all_of(
			open + 1, closer(open),
			[](Token const &t)->bool{
				return
					t.kind == CXToken_Literal || t.text == "," || t.text == "-" || t.text == "+"
				;
			}
		)
	;

	return is_fixed ? joined( open + 1, closer(open) ) : "";
}

auto inner::Split_by_index(State const &s, Token_itr itr, unsigned const end)->State{
	std::set<std::string> keys;

	for(; itr->offset < end; ++itr){
		if(itr->text == s.name){
			keys.insert( Index_key(itr) );
		}
	}

	keys.erase("");
	State res = s;

	if( int const n = static_cast<int>(keys.size()); n > s.nof_read ){
		res.nof_read = n;
		res.nof_write = s.nof_write == 0 ? 0 : n;
	}

	return res;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto inner::Alias_of(Source const &src, Node const &node)->std::vector<Alias>{
	CXType const type = clang_getCursorType(node.cursor);
	CXType const origin = clang_getPointeeType( clang_getCanonicalType(type) );
	std::string const name = name_of(node.cursor);

	if(
		node.kind != CXCursor_VarDecl || !is_reference(type) || is_unnamed(name)
		|| makes_temporary(node.cursor, src.tokens)
	){
		return{};
	}

	return
		{
			Alias{
				name, Root_of( clang_Cursor_getVarDeclInitializer(node.cursor) ),
				clang_isConstQualifiedType(origin) != 0
			}
		}
	;
}

auto acn::aliases_of(Source const &src, std::vector<Node> const &nodes)->std::vector<Alias>{
	return
		gathered(
			nodes,
			[&src](Node const &node)->std::vector<Alias>{ return inner::Alias_of(src, node); }
		)
	;
}

auto acn::states_of(
	Source const &src, CXCursor const function, std::vector<Node> const &nodes,
	std::vector<Lambda> const &lambdas
)->std::vector<State>{
	std::vector<State> const  
		members = inner::Members_of(function, src),
		declared
		= gathered(
			nodes,
			[&src](Node const &node)->std::vector<State>{ return inner::Declared(src, node); }
		),
		computed
		= gathered(
			lambdas,
			[&src](Lambda const &l)->std::vector<State>{ return inner::Computed_captures(l, src); }
		)
	;

	return
		gathered(
			std::array< std::vector<State>, 3 >{ members, declared, computed },
			[first = token_at( src.tokens, span_of(function).from ), end = span_of(function).to](
				std::vector<State> states
			)->std::vector<State>{
				for(State &s : states){
					s = inner::Split_by_index(s, first, end);
				}

				return states;
			}
		)
	;
}
