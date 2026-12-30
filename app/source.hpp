/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#pragma once

#include <clang-c/Index.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace acn{
	struct Span;
	struct Token;
	struct Assertion;
	struct Load_option;
	struct Source;

	using Tokens = std::vector<Token>;
	using Token_itr = Tokens::const_iterator;

	auto load(std::string const &path, Load_option const &opt)->Source;
	auto token_at(Tokens const &tokens, unsigned const offset)->Token_itr;
	auto is(Token_itr const itr, std::string_view const text)->bool;
	auto is_name(Token_itr const itr)->bool;
	auto opens(Token_itr const itr)->bool;
	auto closer(Token_itr itr)->Token_itr;
	auto past(Token_itr const itr)->Token_itr;
	auto takes_arguments(Token_itr const itr)->bool;
	auto captures_in(Token_itr const open)->std::vector<Token_itr>;
	auto joined(Token_itr itr, Token_itr const end)->std::string;

	auto text_of(CXString const str)->std::string;
	auto name_of(CXCursor const cursor)->std::string;
	auto span_of(CXCursor const cursor)->Span;
	auto offset_of(CXCursor const cursor)->unsigned;
	auto is_in_main_file(CXCursor const cursor)->bool;
	auto line_of(CXCursor const cursor)->unsigned;
	auto children_of(CXCursor const cursor)->std::vector<CXCursor>;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

struct acn::Span{
	unsigned from, to;

	auto has(unsigned const at) const->bool{ return at >= from && at < to; }
	auto is_empty() const->bool{ return from >= to; }
};

struct acn::Token{
	unsigned offset, line;
	std::string text;
	CXTokenKind kind;
};

struct acn::Assertion{
	std::string text;
	unsigned line;
	Span span;
};

struct acn::Load_option{
	std::vector<std::string> flags;
	std::string until;
	std::optional< std::vector<std::string> > given_asserts;
};

struct acn::Source{
	std::string path, text;
	std::shared_ptr<CXTranslationUnitImpl> unit;
	Tokens tokens;
	std::vector<Assertion> asserts;
	unsigned limit;
};
