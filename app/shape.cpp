/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#include "gather.hpp"
#include "node.hpp"

#include <algorithm>
#include <cctype>
#include <functional>
#include <numeric>

namespace acn{
	static auto opens_scope(CXCursorKind const kind)->bool;
	static auto is_loop(CXCursorKind const kind)->bool;
	static auto is_function(CXCursorKind const kind)->bool;

	static auto Flattened(
		CXCursor const parent, CXCursorKind const grandparent, unsigned const scope_end
	)->std::vector<Node>;

	static auto Head_of(Token_itr const itr, bool const is_range)->std::string;
	static auto Turn_begin(Token_itr itr, Node const &node)->unsigned;
	static auto Loop_of(Source const &src, Node const &node)->Loop;
	static auto Loops_of(Source const &src, std::vector<Node> const &nodes)->std::vector<Loop>;
	static auto Blocks_of(std::vector<Node> const &nodes)->std::vector<Span>;
	static auto Ternaries_of(std::vector<Node> const &nodes)->std::vector<Span>;
	static auto is_callable(CXCursor const reference)->bool;
	static auto Unindexed_names(std::vector<Node> const &nodes)->std::set<unsigned>;
	static auto Init_end(Token_itr itr)->Token_itr;
	static auto Squeezed_width(std::string const &text)->int;
	static auto Line_width(std::string const &text, std::size_t const at)->int;

	static auto Use_at(
		Source const &src, Node const &node, unsigned const decl
	)->std::vector<unsigned>;

	static auto is_used_in(
		Loop const &loop, unsigned const decl, std::vector<unsigned> const &uses
	)->bool;

	static auto Inlined_width(
		Source const &src, Local const &local, unsigned const decl, unsigned const use
	)->int;

	static auto Local_of(
		Source const &src, Node const &node, std::vector<Node> const &nodes,
		std::vector<Loop> const &loops
	)->Local;

	static auto is_local(Source const &src, Node const &node)->bool;

	static auto Locals_of(
		Source const &src, std::vector<Node> const &nodes, std::vector<Loop> const &loops
	)->std::vector<Local>;

	static auto Body_of(CXCursor const function)->Span;
	static auto Shape_of(Source const &src, CXCursor const function, Span const &body)->Shape;
	static auto Shapes_in(Source const &src, CXCursor const cursor)->std::vector<Shape>;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto acn::opens_scope(CXCursorKind const kind)->bool{
	return
		is_loop(kind)
		|| kind == CXCursor_CompoundStmt || kind == CXCursor_IfStmt || kind == CXCursor_SwitchStmt
		|| kind == CXCursor_CXXCatchStmt || kind == CXCursor_LambdaExpr
	;
}

auto acn::is_loop(CXCursorKind const kind)->bool{
	return
		kind == CXCursor_ForStmt || kind == CXCursor_CXXForRangeStmt
		|| kind == CXCursor_WhileStmt || kind == CXCursor_DoStmt
	;
}

auto acn::is_function(CXCursorKind const kind)->bool{
	return
		kind == CXCursor_FunctionDecl || kind == CXCursor_CXXMethod
		|| kind == CXCursor_ConversionFunction || kind == CXCursor_FunctionTemplate
		|| kind == CXCursor_Constructor || kind == CXCursor_Destructor
	;
}

auto acn::Flattened(
	CXCursor const parent, CXCursorKind const grandparent, unsigned const scope_end
)->std::vector<Node>{
	std::vector<Node> res;
	CXCursorKind const parent_kind = clang_getCursorKind(parent);

	for( CXCursor const c : children_of(parent) ){
		CXCursorKind const kind = clang_getCursorKind(c);
		Span const span = span_of(c);
		unsigned const inner_end = opens_scope(kind) ? span.to : scope_end;
		std::vector<Node> const below = Flattened(c, parent_kind, inner_end);

		res.push_back(
			{
				c, kind, parent_kind, grandparent, span, scope_end,
				parent_kind == CXCursor_DeclStmt ? span_of(parent).from : span.from
			}
		);

		res.insert(res.end(), below.cbegin(), below.cend());
	}

	return res;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto acn::Head_of(Token_itr const itr, bool const is_range)->std::string{
	std::string const head = joined( itr, is(itr, "do") ? itr + 1 : past(itr + 1) );
	return is_range ? head.substr( head.rfind(':') + 1 ) : head;
}

auto acn::Turn_begin(Token_itr itr, Node const &node)->unsigned{
	if(node.kind == CXCursor_CXXForRangeStmt){
		return span_of( children_of(node.cursor).back() ).from;
	}

	while( node.kind == CXCursor_ForStmt && !is(itr, ";") ){
		++itr;
	}

	return itr->offset;
}

auto acn::Loop_of(Source const &src, Node const &node)->Loop{
	Token_itr const first = token_at(src.tokens, node.span.from);

	return
		{
			node.span, { Turn_begin(first, node), node.span.to }, first->line,
			Head_of(first, node.kind == CXCursor_CXXForRangeStmt)
		}
	;
}

auto acn::Loops_of(Source const &src, std::vector<Node> const &nodes)->std::vector<Loop>{
	return
		mapped_if(
			nodes,
			[](Node const &n)->bool{ return is_loop(n.kind); },
			[&src](Node const &n)->Loop{ return Loop_of(src, n); }
		)
	;
}

auto acn::Blocks_of(std::vector<Node> const &nodes)->std::vector<Span>{
	return
		mapped_if(
			nodes,
			[](Node const &n)->bool{
				return is_loop(n.kind) || ( n.kind == CXCursor_CompoundStmt && !is_loop(n.parent) );
			},
			[](Node const &n)->Span{ return n.span; }
		)
	;
}

auto acn::Ternaries_of(std::vector<Node> const &nodes)->std::vector<Span>{
	return
		mapped_if(
			nodes,
			[](Node const &n)->bool{ return n.kind == CXCursor_ConditionalOperator; },
			[](Node const &n)->Span{ return n.span; }
		)
	;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto acn::is_callable(CXCursor const reference)->bool{
	return
		is_function(  clang_getCursorKind( clang_getCursorReferenced(reference) )  )
		|| bare_name( clang_getCursorType(reference) ).find("(lambda") != std::string::npos
	;
}

auto acn::Unindexed_names(std::vector<Node> const &nodes)->std::set<unsigned>{
	static std::set<CXCursorKind> const  
		Name_kinds
		= {
			CXCursor_VarDecl, CXCursor_ParmDecl, CXCursor_CXXFunctionalCastExpr,
			CXCursor_TypeRef, CXCursor_TemplateRef, CXCursor_OverloadedDeclRef
		}
	;

	std::set<unsigned> res;

	for(Node const &n : nodes){
		if(
			Name_kinds.count(n.kind) != 0
			|| ( n.kind == CXCursor_DeclRefExpr && is_callable(n.cursor) )
		){
			res.insert( offset_of(n.cursor) );
		}
	}

	return res;
}

auto acn::Init_end(Token_itr itr)->Token_itr{
	while( !is(itr, ";") && !is(itr, ",") && !is(itr, ")") && !is(itr, "") ){
		itr = past(itr);
	}

	return itr;
}

auto acn::Squeezed_width(std::string const &text)->int{
	auto const  
		is_space_f
		= [](char const c)->bool{ return std::isspace( static_cast<unsigned char>(c) ) != 0; }
	;

	return
		std::inner_product(
			text.cbegin() + 1, text.cend(), text.cbegin(), 1, std::plus<>{},
			[is_space_f](char const c, char const prev)->int{
				return !is_space_f(c) || !is_space_f(prev);
			}
		)
	;
}

auto acn::Line_width(std::string const &text, std::size_t const at)->int{
	std::size_t const begin = text.rfind('\n', at) + 1;
	std::string const line = text.substr( begin, text.find('\n', at) - begin );
	std::string const code = line.substr( 0, line.find("//") );

	return
		static_cast<int>(
			code.find_last_not_of(" \t\r") + 1 + 3 * std::count(code.cbegin(), code.cend(), '\t')
		)
	;
}

auto acn::Use_at(
	Source const &src, Node const &node, unsigned const decl
)->std::vector<unsigned>{
	if(node.kind != CXCursor_DeclRefExpr){
		return{};
	}

	CXCursor const origin = clang_getCursorReferenced(node.cursor);
	unsigned const at = offset_of(node.cursor);

	bool const  
		is_use
		= !clang_Cursor_isNull(origin) && is_in_main_file(origin) && offset_of(origin) == decl
		&& std::none_of(
			src.asserts.cbegin(), src.asserts.cend(),
			[at](Assertion const &a)->bool{ return a.span.has(at); }
		)
	;

	return is_use ? std::vector<unsigned>{ at } : std::vector<unsigned>{};
}

auto acn::is_used_in(
	Loop const &loop, unsigned const decl, std::vector<unsigned> const &uses
)->bool{
	return
		!loop.repeated.has(decl)
		&& std::any_of(
			uses.cbegin(), uses.cend(),
			[&loop](unsigned const at)->bool{ return loop.repeated.has(at); }
		)
	;
}

auto acn::Inlined_width(
	Source const &src, Local const &local, unsigned const decl, unsigned const use
)->int{
	Token_itr const next = token_at(src.tokens, decl) + 1;
	Token_itr const first = is(next, "=") ? next + 1 : next;
	Token_itr const end = Init_end(first);

	if(first == end){
		return 0;
	}

	Token_itr const last = end - 1;

	std::string const  
		init = src.text.substr(first->offset, last->offset + last->text.size() - first->offset)
	;

	return
		Squeezed_width(init) + Line_width(src.text, use) - static_cast<int>(local.name.size())
	;
}

auto acn::Local_of(
	Source const &src, Node const &node, std::vector<Node> const &nodes,
	std::vector<Loop> const &loops
)->Local{
	unsigned const decl = offset_of(node.cursor);

	std::vector<unsigned> const  
		uses
		= gathered(
			nodes,
			[&src, decl](Node const &n)->std::vector<unsigned>{ return Use_at(src, n, decl); }
		)
	;

	Local  
		res{
			name_of(node.cursor), line_of(node.cursor), static_cast<int>(uses.size()), 0,
			std::any_of(
				loops.cbegin(), loops.cend(),
				[decl, &uses](Loop const &loop)->bool{ return is_used_in(loop, decl, uses); }
			)
		}
	;

	res.inlined_width = uses.empty() ? 0 : Inlined_width(src, res, decl, uses.back());
	return res;
}

auto acn::is_local(Source const &src, Node const &node)->bool{
	bool const  
		is_given
		= node.parent == CXCursor_CXXForRangeStmt || node.parent == CXCursor_CXXCatchStmt
		|| (node.parent == CXCursor_DeclStmt && node.grandparent == CXCursor_ForStmt)
	;

	return
		node.kind == CXCursor_VarDecl && !is_given && !is_unnamed( name_of(node.cursor) )
		&& !is_constexpr(src.tokens, node)
	;
}

auto acn::Locals_of(
	Source const &src, std::vector<Node> const &nodes, std::vector<Loop> const &loops
)->std::vector<Local>{
	return
		mapped_if(
			nodes,
			[&src](Node const &n)->bool{ return is_local(src, n); },
			[&src, &nodes, &loops](Node const &n)->Local{ return Local_of(src, n, nodes, loops); }
		)
	;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto acn::Shape::nesting_at(unsigned const offset) const->int{
	return
		static_cast<int>(
			std::count_if(
				blocks.cbegin(), blocks.cend(),
				[offset](Span const &s)->bool{ return s.has(offset); }
			)
		)
	;
}

auto acn::Shape::depth_at(unsigned const offset) const->int{
	auto const  
		outermost
		= std::find_if(
			lambdas.cbegin(), lambdas.cend(),
			[offset](Lambda const &l)->bool{ return l.body.has(offset); }
		)
	;

	bool const  
		is_free
		= outermost != lambdas.cend()
		&& (
			outermost->is_called
			? outermost->initializes && nesting_at(outermost->whole.from) <= 1
			: outermost->nof_uses > 1
		)
	;

	return std::max( nesting_at(offset) - 1 - is_free, 0 );
}

auto acn::Shape::owner_at(unsigned const offset) const->unsigned{
	auto const  
		innermost
		= std::find_if(
			lambdas.crbegin(), lambdas.crend(),
			[offset](Lambda const &l)->bool{ return l.body.has(offset); }
		)
	;

	return innermost == lambdas.crend() ? 0 : innermost->body.from;
}

auto acn::nof_parameters(CXCursor const function)->int{
	std::vector<CXCursor> const parts = children_of(function);

	return
		static_cast<int>(
			std::count_if(
				parts.cbegin(), parts.cend(),
				[](CXCursor const c)->bool{ return clang_getCursorKind(c) == CXCursor_ParmDecl; }
			)
		)
	;
}

auto acn::Body_of(CXCursor const function)->Span{
	for( CXCursor const c : children_of(function) ){
		if( clang_getCursorKind(c) == CXCursor_CompoundStmt ){
			return span_of(c);
		}
	}

	return{ 0, 0 };
}

auto acn::Shape_of(Source const &src, CXCursor const function, Span const &body)->Shape{
	Span const whole = span_of(function);
	std::vector<Node> const nodes = Flattened(function, CXCursor_InvalidFile, whole.to);
	std::vector<Lambda> const lambdas = lambdas_of( src, nodes, aliases_of(src, nodes) );
	std::vector<Loop> const loops = Loops_of(src, nodes);

	long const  
		nof_local_members
		= std::count_if(
			nodes.cbegin(), nodes.cend(),
			[](Node const &n)->bool{ return is_function(n.kind) && !Body_of(n.cursor).is_empty(); }
		)
	;

	return
		{
			name_of(function), line_of(function), nof_parameters(function),
			static_cast<int>(nof_local_members),
			token_at(src.tokens, body.from), token_at(src.tokens, body.to),
			states_of(src, function, nodes, lambdas), lambdas,
			Locals_of(src, nodes, loops), loops, Blocks_of(nodes), Ternaries_of(nodes),
			Unindexed_names(nodes)
		}
	;
}

auto acn::Shapes_in(Source const &src, CXCursor const cursor)->std::vector<Shape>{
	static std::set<CXCursorKind> const  
		Holders
		= {
			CXCursor_Namespace, CXCursor_UnexposedDecl, CXCursor_LinkageSpec,
			CXCursor_StructDecl, CXCursor_ClassDecl, CXCursor_ClassTemplate,
			CXCursor_ClassTemplatePartialSpecialization, CXCursor_TranslationUnit
		}
	;

	CXCursorKind const kind = clang_getCursorKind(cursor);

	if(
		kind != CXCursor_TranslationUnit
		&& ( !is_in_main_file(cursor) || span_of(cursor).from >= src.limit )
	){
		return{};
	}

	if( Holders.count(kind) != 0 ){
		return
			gathered(
				children_of(cursor),
				[&src](CXCursor const c)->std::vector<Shape>{ return Shapes_in(src, c); }
			)
		;
	}

	Span const body = is_function(kind) ? Body_of(cursor) : Span{ 0, 0 };

	return
		body.is_empty() ? std::vector<Shape>{}
		: std::vector<Shape>{ Shape_of(src, cursor, body) }
	;
}

auto acn::shapes_of(Source const &src)->std::vector<Shape>{
	return Shapes_in( src, clang_getTranslationUnitCursor(src.unit.get()) );
}

auto acn::token_in(Shape const &shape, unsigned const offset)->Token_itr{
	return
		std::lower_bound(
			shape.begin, shape.end, offset,
			[](Token const &t, unsigned const at)->bool{ return t.offset < at; }
		)
	;
}

auto acn::called_names(Source const &src)->std::vector<std::string>{
	static std::set<CXCursorKind> const  
		Reference_kinds
		= { CXCursor_DeclRefExpr, CXCursor_MemberRefExpr, CXCursor_OverloadedDeclRef }
	;

	return
		gathered(
			children_of( clang_getTranslationUnitCursor(src.unit.get()) ),
			[](CXCursor const top)->std::vector<std::string>{
				if( !is_in_main_file(top) ){
					return{};
				}

				std::vector<std::string> res;

				for( Node const &node : Flattened(top, CXCursor_InvalidFile, 0) ){
					if( Reference_kinds.count(node.kind) != 0 ){
						res.push_back( name_of(node.cursor) );
					}
				}

				return res;
			}
		)
	;
}
