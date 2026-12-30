/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#include "source.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace{
	namespace inner{
		using namespace acn;

		auto Read(std::string const &path)->std::string;
		auto Errors_of(CXTranslationUnit const unit)->std::string;

		auto Parse(
			std::string const &path, std::vector<std::string> const &flags
		)->std::shared_ptr<CXTranslationUnitImpl>;

		auto Inactive_spans(
			CXTranslationUnit const unit, char const * const path
		)->std::vector<Span>;

		auto Directive_end(std::string const &text, std::size_t from)->unsigned;
		auto Tokenize(CXTranslationUnit const unit)->Tokens;
		auto Compiled(Tokens const &all, Source const &src)->Tokens;
		auto Asserts_of(Tokens const &tokens)->std::vector<Assertion>;
		auto Without(Tokens const &tokens, std::vector<Assertion> const &asserts)->Tokens;
	}
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto acn::text_of(CXString const str)->std::string{
	char const * const chars = clang_getCString(str);
	std::string const res = chars ? chars : "";
	clang_disposeString(str);
	return res;
}

auto acn::name_of(CXCursor const cursor)->std::string{
	return text_of( clang_getCursorSpelling(cursor) );
}

auto acn::offset_of(CXCursor const cursor)->unsigned{
	unsigned res;
	clang_getExpansionLocation( clang_getCursorLocation(cursor), nullptr, nullptr, nullptr, &res );
	return res;
}

auto acn::line_of(CXCursor const cursor)->unsigned{
	unsigned res;
	clang_getExpansionLocation( clang_getCursorLocation(cursor), nullptr, &res, nullptr, nullptr );
	return res;
}

auto acn::span_of(CXCursor const cursor)->Span{
	CXSourceRange const range = clang_getCursorExtent(cursor);
	Span res;
	clang_getExpansionLocation( clang_getRangeStart(range), nullptr, nullptr, nullptr, &res.from );
	clang_getExpansionLocation( clang_getRangeEnd(range), nullptr, nullptr, nullptr, &res.to );
	return res;
}

auto acn::is_in_main_file(CXCursor const cursor)->bool{
	return clang_Location_isFromMainFile( clang_getCursorLocation(cursor) ) != 0;
}

auto acn::children_of(CXCursor const cursor)->std::vector<CXCursor>{
	std::vector<CXCursor> res;

	clang_visitChildren(
		cursor,
		[](CXCursor const child, CXCursor, CXClientData const data)->CXChildVisitResult{
			static_cast< std::vector<CXCursor> * >(data)->push_back(child);
			return CXChildVisit_Continue;
		},
		&res
	);

	return res;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto acn::token_at(Tokens const &tokens, unsigned const offset)->Token_itr{
	return
		std::lower_bound(
			tokens.cbegin() + 1, tokens.cend() - 1, offset,
			[](Token const &t, unsigned const at)->bool{ return t.offset < at; }
		)
	;
}

auto acn::is(Token_itr const itr, std::string_view const text)->bool{ return itr->text == text; }

auto acn::is_name(Token_itr const itr)->bool{ return itr->kind == CXToken_Identifier; }

auto acn::opens(Token_itr const itr)->bool{ return is(itr, "(") || is(itr, "[") || is(itr, "{"); }

auto acn::closer(Token_itr itr)->Token_itr{
	for( int depth = opens(itr); depth != 0 && !is(itr, ""); ){
		++itr;
		depth += opens(itr) - ( is(itr, ")") || is(itr, "]") || is(itr, "}") );
	}

	return itr;
}

auto acn::past(Token_itr const itr)->Token_itr{ return closer(itr) + 1; }

auto acn::takes_arguments(Token_itr const itr)->bool{
	return is_name(itr) || is(itr, ">") || is(itr, ")") || is(itr, "]");
}

auto acn::captures_in(Token_itr const open)->std::vector<Token_itr>{
	std::vector<Token_itr> res;

	if( is(open + 1, "]") ){
		return res;
	}

	res.push_back(open + 1);

	for( Token_itr itr = open + 1, end = closer(open); itr != end; itr = past(itr) ){
		if( is(itr, ",") ){
			res.push_back(itr + 1);
		}
	}

	return res;
}

auto acn::joined(Token_itr itr, Token_itr const end)->std::string{
	std::string res;

	for(; itr != end; ++itr){
		res += itr->text;
	}

	return res;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto inner::Read(std::string const &path)->std::string{
	std::ifstream in(path, std::ios::binary);

	if(!in){
		throw std::runtime_error("cannot read: " + path);
	}

	return std::string{ std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
}

auto inner::Errors_of(CXTranslationUnit const unit)->std::string{
	std::string res;

	for( unsigned i = 0; i != clang_getNumDiagnostics(unit); ++i ){
		CXDiagnostic const diag = clang_getDiagnostic(unit, i);

		if( clang_getDiagnosticSeverity(diag) >= CXDiagnostic_Error ){
			res
			+= "\n  "
			+ text_of( clang_formatDiagnostic(diag, CXDiagnostic_DisplaySourceLocation) );
		}

		clang_disposeDiagnostic(diag);
	}

	return res;
}

auto inner::Parse(
	std::string const &path, std::vector<std::string> const &flags
)->std::shared_ptr<CXTranslationUnitImpl>{
	std::vector<char const *> args = { "-xc++", "-std=c++17" };

	std::transform(
		flags.cbegin(), flags.cend(), std::back_inserter(args),
		[](std::string const &flag)->char const *{ return flag.c_str(); }
	);

	args.insert(args.end(), { "-UNDEBUG", "-Wno-pragma-once-outside-header" });

	std::shared_ptr<void> const index( clang_createIndex(1, 0), clang_disposeIndex );

	std::shared_ptr<CXTranslationUnitImpl> const  
		unit(
			clang_parseTranslationUnit(
				index.get(), path.c_str(), args.data(), static_cast<int>(args.size()),
				nullptr, 0, CXTranslationUnit_DetailedPreprocessingRecord
			),
			[index](CXTranslationUnit const u){ clang_disposeTranslationUnit(u); }
		)
	;

	if(!unit){
		throw std::runtime_error("cannot parse: " + path);
	}

	if( std::string const errors = Errors_of(unit.get()); !errors.empty() ){
		throw std::runtime_error("does not compile: " + path + errors);
	}

	return unit;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto inner::Inactive_spans(
	CXTranslationUnit const unit, char const * const path
)->std::vector<Span>{
	CXSourceRangeList * const list = clang_getSkippedRanges( unit, clang_getFile(unit, path) );
	std::vector<Span> res(list->count);

	std::transform(
		list->ranges, list->ranges + list->count, res.begin(),
		[](CXSourceRange const range)->Span{
			Span s;
			clang_getFileLocation( clang_getRangeStart(range), nullptr, nullptr, nullptr, &s.from );
			clang_getFileLocation( clang_getRangeEnd(range), nullptr, nullptr, nullptr, &s.to );
			return s;
		}
	);

	clang_disposeSourceRangeList(list);
	return res;
}

auto inner::Directive_end(std::string const &text, std::size_t from)->unsigned{
	do{
		from = text.find('\n', from + 1);
	}
	while( from != std::string::npos && text[text.find_last_not_of("\r", from - 1)] == '\\' );

	return static_cast<unsigned>( std::min(from, text.size()) );
}

auto inner::Tokenize(CXTranslationUnit const unit)->Tokens{
	CXToken *raw;
	unsigned n;

	clang_tokenize(
		unit, clang_getCursorExtent( clang_getTranslationUnitCursor(unit) ), &raw, &n
	);

	Tokens res(n);

	std::transform(
		raw, raw + n, res.begin(),
		[unit](CXToken const token)->Token{
			unsigned line, offset;

			clang_getFileLocation(
				clang_getTokenLocation(unit, token), nullptr, &line, nullptr, &offset
			);

			return
				{
					offset, line, text_of( clang_getTokenSpelling(unit, token) ),
					clang_getTokenKind(token)
				}
			;
		}
	);

	clang_disposeTokens(unit, raw, n);
	return res;
}

auto inner::Compiled(Tokens const &all, Source const &src)->Tokens{
	std::vector<Span> const inactive = Inactive_spans(src.unit.get(), src.path.c_str());
	Tokens res = {  Token{ 0, 0, "", CXToken_Punctuation }  };
	unsigned resume = 0;

	for(Token const &t : all){
		if(t.offset >= resume && t.text == "#"){
			resume = Directive_end(src.text, t.offset);
		}

		if(
			t.offset >= resume && t.kind != CXToken_Comment
			&& std::none_of(
				inactive.cbegin(), inactive.cend(),
				[&t](Span const &s)->bool{ return s.has(t.offset); }
			)
		){
			res.push_back(t);
		}
	}

	res.push_back( { static_cast<unsigned>(src.text.size()), 0, "", CXToken_Punctuation } );
	return res;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto inner::Asserts_of(Tokens const &tokens)->std::vector<Assertion>{
	std::vector<Assertion> res;

	for(Token_itr itr = tokens.cbegin() + 1; itr != tokens.cend() - 1; ++itr){
		if( is(itr, "assert") && is(itr + 1, "(") ){
			Token_itr const end = past(itr + 1);

			res.push_back(
				{  joined(itr + 2, end - 1), itr->line, { itr->offset, end->offset + 1 }  }
			);
		}
	}

	return res;
}

auto inner::Without(Tokens const &tokens, std::vector<Assertion> const &asserts)->Tokens{
	Tokens res;

	std::copy_if(
		tokens.cbegin(), tokens.cend(), std::back_inserter(res),
		[&asserts](Token const &t)->bool{
			return
				std::none_of(
					asserts.cbegin(), asserts.cend(),
					[&t](Assertion const &a)->bool{ return a.span.has(t.offset); }
				)
			;
		}
	);

	return res;
}

auto acn::load(std::string const &path, Load_option const &opt)->Source{
	Source res{ path, inner::Read(path), inner::Parse(path, opt.flags), {}, {}, 0 };
	Tokens const compiled = inner::Compiled( inner::Tokenize(res.unit.get()), res );
	res.asserts = inner::Asserts_of(compiled);

	if(opt.given_asserts){
		res.asserts.erase(
			std::remove_if(
				res.asserts.begin(), res.asserts.end(),
				[&given = *opt.given_asserts](Assertion const &a)->bool{
					return std::find(given.cbegin(), given.cend(), a.text) == given.cend();
				}
			),
			res.asserts.end()
		);
	}

	res.tokens = inner::Without(compiled, res.asserts);

	res.limit
	= static_cast<unsigned>(
		opt.until.empty() ? res.text.size()
		: std::min( res.text.find("\n" + opt.until), res.text.size() )
	);

	return res;
}
