/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#include "node.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <numeric>
#include <set>

namespace{
	namespace inner{
		using namespace acn;

		auto is_own(CXCursor const declaration, std::string const &path)->bool;
		auto Unwrapped(CXCursor cursor)->CXCursor;

		auto Leaves_of_fields(
			CXCursor const declaration, std::string const &path, int const depth
		)->int;

		auto Leaves_of_arguments(CXType const type, std::string const &path, int const depth)->int;
	}
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto inner::is_own(CXCursor const declaration, std::string const &path)->bool{
	namespace fs = std::filesystem;

	CXFile file;
	CXSourceLocation const where = clang_getCursorLocation(declaration);
	clang_getExpansionLocation(where, &file, nullptr, nullptr, nullptr);

	if( file == nullptr || clang_Location_isInSystemHeader(where) ){
		return false;
	}

	std::string const  
		written = text_of( clang_getFileName(file) ),
		home = ( fs::absolute(path).lexically_normal().parent_path() / "" ).generic_string(),
		at = fs::absolute(written).lexically_normal().generic_string()
	;

	return at.compare(0, home.size(), home) == 0;
}

auto acn::bare_name(CXType const type)->std::string{
	std::string const res = text_of(  clang_getTypeSpelling( clang_getCanonicalType(type) )  );
	return res.compare(0, 6, "const ") == 0 ? res.substr(6) : res;
}

auto inner::Leaves_of_fields(
	CXCursor const declaration, std::string const &path, int const depth
)->int{
	std::vector<CXCursor> const members = children_of(declaration);

	return
		std::accumulate(
			members.cbegin(), members.cend(), 0,
			[&path, depth](int const sum, CXCursor const member)->int{
				return
					clang_getCursorKind(member) != CXCursor_FieldDecl ? sum
					: sum + nof_leaves( clang_getCursorType(member), path, depth )
				;
			}
		)
	;
}

auto inner::Leaves_of_arguments(CXType const type, std::string const &path, int const depth)->int{
	static std::set<std::string> const Bundles = { "optional", "pair", "tuple", "variant" };

	std::string const name = name_of( clang_getTypeDeclaration(type) ), bare = bare_name(type);

	if(name == "array"){
		return
			std::atoi( bare.c_str() + bare.rfind(',') + 1 )
			* nof_leaves( clang_Type_getTemplateArgumentAsType(type, 0), path, depth )
		;
	}

	int const nof_args = Bundles.count(name) == 0 ? 0 : clang_Type_getNumTemplateArguments(type);
	int sum = 0;

	for(int i = 0; i < nof_args; ++i){
		sum += nof_leaves( clang_Type_getTemplateArgumentAsType(type, i), path, depth );
	}

	return sum;
}

auto acn::nof_leaves(CXType const type, std::string const &path, int const depth)->int{
	static int constexpr Max_depth = 5;

	CXType const canonical = clang_getCanonicalType(type);
	CXCursor const declaration = clang_getTypeDeclaration(canonical);

	return
		std::max(
			1,
			depth > Max_depth ? 1
			: inner::is_own(declaration, path)
			? inner::Leaves_of_fields(declaration, path, depth + 1)
			: bare_name(type).compare(0, 5, "std::") != 0 ? 1
			: inner::Leaves_of_arguments(canonical, path, depth + 1)
		)
	;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto acn::is_reference(CXType const type)->bool{
	CXTypeKind const kind = clang_getCanonicalType(type).kind;
	return kind == CXType_LValueReference || kind == CXType_RValueReference;
}

auto inner::Unwrapped(CXCursor cursor)->CXCursor{
	while(
		clang_getCursorKind(cursor) == CXCursor_UnexposedExpr
		|| clang_getCursorKind(cursor) == CXCursor_ParenExpr
	){
		std::vector<CXCursor> const inner = children_of(cursor);

		if(inner.empty()){
			break;
		}

		cursor = inner.back();
	}

	return cursor;
}

auto acn::makes_temporary(CXCursor const variable, Tokens const &tokens)->bool{
	static std::set<CXCursorKind> const  
		Naming_kinds
		= {
			CXCursor_DeclRefExpr, CXCursor_MemberRefExpr,
			CXCursor_ArraySubscriptExpr, CXCursor_ConditionalOperator
		}
	;

	CXCursor const written = clang_Cursor_getVarDeclInitializer(variable);

	if( clang_Cursor_isNull(written) ){
		return false;
	}

	CXCursor const init = inner::Unwrapped(written);
	CXCursorKind const kind = clang_getCursorKind(init);
	CXType const type = clang_getCursorType(init);

	bool const  
		is_converted
		= bare_name(type)
		!= bare_name(
			clang_getPointeeType(  clang_getCanonicalType( clang_getCursorType(variable) )  )
		)
	;

	if(kind == CXCursor_CXXStaticCastExpr){
		return is_converted && clang_getCanonicalType(type).kind != CXType_LValueReference;
	}

	return
		is_converted
		|| (
			kind == CXCursor_UnaryOperator ? !is(  token_at( tokens, span_of(init).from ), "*"  )
			: kind == CXCursor_CallExpr
			? !is_reference(  clang_getCursorResultType( clang_getCursorReferenced(init) )  )
			: Naming_kinds.count(kind) == 0
		)
	;
}
