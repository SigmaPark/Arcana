/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$


#include "judge.hpp"
#include "score.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace test{
	struct Case;

	static auto Judged(std::string const &code, std::string const &until = "")->acn::Verdict;
	static auto Against(std::string const &base, std::string const &code)->acn::Verdict;
	static auto Loaded(std::string const &code, acn::Load_option const &opt)->acn::Program;
	static auto Rules_of(acn::Verdict const &verdict)->std::string;
	static auto Body(std::string const &statements)->std::string;
	static auto Fouls_in(std::string const &statements)->std::string;
	static auto Naming_of(std::string const &statements)->double;
	static auto Fouls_after(std::string const &before, std::string const &after)->std::string;
	static auto is_rejected(std::string const &code)->bool;

	static auto Foul_cases()->std::vector<Case>;
	static auto Promise_cases()->std::vector<Case>;
	static auto Cost_cases()->std::vector<Case>;
	static auto Score_cases()->std::vector<Case>;
	static auto Nof_failures(std::vector<Case> const &cases)->int;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

struct test::Case{
	std::string name;
	bool is_passed;
};

auto test::Loaded(std::string const &code, acn::Load_option const &opt)->acn::Program{
	std::string const  
		path = (std::filesystem::temp_directory_path() / "arcana_test_case.cpp").generic_string()
	;

	std::ofstream(path) << code;
	return acn::program_of( acn::load(path, opt) );
}

auto test::Judged(std::string const &code, std::string const &until)->acn::Verdict{
	return acn::judge( Loaded(code, { {}, until, std::nullopt }), nullptr );
}

auto test::Against(std::string const &base, std::string const &code)->acn::Verdict{
	acn::Program const given = Loaded(base, { {}, "", std::nullopt });
	std::vector<std::string> asserts;

	for(acn::Assertion const &a : given.source->asserts){
		asserts.push_back(a.text);
	}

	return acn::judge( Loaded(code, { {}, "", asserts }), &given );
}

auto test::Rules_of(acn::Verdict const &verdict)->std::string{
	std::string res;

	for(acn::Foul const &foul : verdict.fouls){
		res += (res.empty() ? "" : " ") + foul.rule;
	}

	return res;
}

auto test::Body(std::string const &statements)->std::string{
	return
		"void assert(bool); int use(int); int use(int, int); struct Pair{ int first, second; };\n"
		"auto f(int n, Pair p)->int{ " + statements + " }\n"
	;
}

auto test::Fouls_in(std::string const &statements)->std::string{
	return Rules_of(  Judged( Body(statements) )  );
}

auto test::Naming_of(std::string const &statements)->double{
	return Judged( Body(statements) ).cost.naming;
}

auto test::Fouls_after(std::string const &before, std::string const &after)->std::string{
	return Rules_of(  Against( Body(before), Body(after) )  );
}

auto test::is_rejected(std::string const &code)->bool{
	try{
		Judged(code);
	}
	catch(std::runtime_error const &){
		return true;
	}

	return false;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto test::Foul_cases()->std::vector<Case>{
	return
		{
			{
				"capture-all",
				Fouls_in("auto const g = [&](int k)->int{ return k + n; }; return g(1) + g(2);")
				== "capture-all"
			},
			{
				"named captures are fine",
				Fouls_in("auto const g = [&n](int k)->int{ return k + n; }; return g(1) + g(2);")
				== ""
			},
			{
				"nested-iife",
				Fouls_in(
					"int const a = [n]{ int const b = [n]{ return n * n; }(); return b + b; }();"
					"return a + a;"
				)
				== "nested-iife"
			},
			{
				"iife-not-init",
				Fouls_in("[&n]{ use(n); }(); return n;") == "iife-not-init"
			},
			{
				"iife that initializes",
				Fouls_in("int const a = [n]{ return n * n; }(); return a + a;") == ""
			},
			{ "empty-loop", Fouls_in("while(use(--n)){} return n;") == "empty-loop" },
			{
				"self-ternary",
				Fouls_in("int a = 0; a = n > 0 ? n : a; return a;") == "self-ternary"
			},
			{
				"nested ternary is fine",
				Fouls_in("return n > 0 ? 1 : n < 0 ? -1 : 0;") == ""
			},
			{
				"assert-disabled",
				Rules_of(  Judged( "int a;\n#define NDEBUG\n" + Body("return n;") )  )
				== "assert-disabled"
			},
			{
				"NDEBUG in a string is fine",
				Rules_of(
					Judged( "char const *a = \"#define NDEBUG\";\n" + Body("return n;") )
				)
				== ""
			}
		}
	;
}

auto test::Promise_cases()->std::vector<Case>{
	std::string const  
		counted = "for(int i = 0; i < n; ++i){ assert(n > 0); use(i); } return n;",
		once = "for(int i = 0; i < n; ++i){ use(i); } return n;"
	;

	return
		{
			{ "kept assert", Fouls_after(counted, counted) == "" },
			{
				"assert-changed when dropped", Fouls_after(counted, once) == "assert-changed"
			},
			{
				"assert-changed when reworded",
				Fouls_after("assert(n > 0); return n;", "assert(0 < n); return n;")
				== "assert-changed"
			},
			{
				"assert-bypassed",
				Fouls_after(counted, "assert(n > 0); " + once) == "assert-bypassed"
			},
			{
				"loop-split",
				Fouls_after(
					once,
					"for(int i = 0; i < n; ++i){ use(i); }"
					"for(int i = 0; i < n; ++i){ use(i, i); } return n;"
				)
				== "loop-split"
			},
			{
				"lost-function",
				Rules_of(
					Against( Body("return n;") + "void g(){}\n", Body("return n;") )
				)
				== "lost-function"
			},
			{
				"a foul of the starting file is not charged",
				Fouls_after("while(use(--n)){} return n;", "while(use(--n)){} return n;") == ""
			}
		}
	;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto test::Cost_cases()->std::vector<Case>{
	std::string const plain = Body("return n;");

	return
		{
			{ "a name read once", Naming_of("int const a = n * n; return a;") == 1 },
			{ "a name read twice", Naming_of("int const a = n * n; return a + a;") == 0 },
			{
				"constexpr names are free",
				Naming_of("int constexpr a = 1, b = 2; return n + a + b;") == 0
			},
			{
				"a name computed before a loop",
				Naming_of(
					"int const a = n * n; int s = 0;"
					"for(int i = 0; i < n; ++i){ s += a; } return s + s;"
				)
				== 0
			},
			{ "nameless member", Naming_of("return p.first;") == 1 },
			{ "nameless index", Naming_of("int a[2] = { n, n }; return a[0] + a[n];") == 1 },
			{ "a call with literals is not an index", Naming_of("return use(1, 0);") == 0 },
			{
				"a lambda called with a literal is not an index",
				Naming_of("auto const g = [](int k)->int{ return k; }; return g(0) + g(1);") == 0
			},
			{ "a cast of a literal is not an index", Naming_of("return n + int(1);") == 0 },
			{
				"a caught exception is free",
				Naming_of("try{ use(n); } catch(int const e){ return e; } return n;") == 0
			},
			{
				"a lambda used at one place",
				Naming_of("auto const g = [](int k)->int{ return k * k; }; return g(n);") >= 2
			},
			{
				"a new function called at one place",
				Against(
					plain, "auto g(int k)->int{ return k; }\n" + Body("return g(n);")
				).cost.naming
				== 2
			},
			{
				"comments and asserts are free",
				Judged( Body("/* why */ assert(n > 0); return n;") ).nof_tokens
				== Judged(plain).nof_tokens
			},
			{
				"nothing counts after -u",
				Judged(plain + "struct Tail{};\n", "struct Tail").cost.volume
				== Judged(plain).cost.volume
			},
			{
				"const lowers the load",
				Judged( Body("int const a = n; return a + a;") ).cost.load
				< Judged( Body("int a = n; return a + a;") ).cost.load
			},
			{ "code that does not compile", is_rejected("int f(){ return x; }\n") }
		}
	;
}

auto test::Score_cases()->std::vector<Case>{
	double const at_line = acn::total_of( acn::subjects_of({ 0, 0, 0, 0, 0 }, 100) );

	return
		{
			{ "no cost still has a ceiling", at_line > 900 && at_line < 1000 },
			{
				"one ruined subject drags the total down",
				acn::total_of( acn::subjects_of({ 0, 0, 0, 0, 10000 }, 100) ) < at_line / 2
			}
		}
	;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto test::Nof_failures(std::vector<Case> const &cases)->int{
	int res = 0;

	for(Case const &c : cases){
		std::cout << (c.is_passed ? "pass  " : "FAIL  ") << c.name << "\n";
		res += !c.is_passed;
	}

	return res;
}

auto main()->int{
	int const  
		nof_failures
		= test::Nof_failures(test::Foul_cases())
		+ test::Nof_failures(test::Promise_cases())
		+ test::Nof_failures(test::Cost_cases())
		+ test::Nof_failures(test::Score_cases())
	;

	std::cout << nof_failures << " failure(s)\n";
	return nof_failures == 0 ? 0 : 1;
}
