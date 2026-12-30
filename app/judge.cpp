/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#include "gather.hpp"
#include "judge.hpp"

#include <algorithm>
#include <iterator>
#include <map>
#include <numeric>
#include <utility>

namespace{
	namespace inner{
		using namespace acn;

		auto Nof_named(std::vector<Shape> const &shapes, std::string const &name)->long;

		auto New_function(
			Shape const &shape, Program const &program, Program const &base,
			std::vector<std::string> const &calls
		)->std::vector<Item>;

		auto New_functions(Program const &program, Program const &base)->std::vector<Item>;

		auto Beyond(
			std::vector<Foul> const &found, std::vector<Foul> const &given
		)->std::vector<Foul>;

		auto Fouls_against(Program const &program, Program const &base)->std::vector<Foul>;
	}
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto acn::Verdict::operator+(Verdict const &v) const->Verdict{
	return
		{
			cost + v.cost, nof_tokens + v.nof_tokens,
			joined_all({ fouls, v.fouls }), joined_all({ names, v.names })
		}
	;
}

auto acn::program_of(Source source)->Program{
	auto const held = std::make_shared<Source const>( std::move(source) );
	return{ held, shapes_of(*held) };
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto inner::Nof_named(std::vector<Shape> const &shapes, std::string const &name)->long{
	return
		std::count_if(
			shapes.cbegin(), shapes.cend(),
			[&name](Shape const &s)->bool{ return s.name == name; }
		)
	;
}

auto inner::New_function(
	Shape const &shape, Program const &program, Program const &base,
	std::vector<std::string> const &calls
)->std::vector<Item>{
	long const nof_calls = std::count(calls.cbegin(), calls.cend(), shape.name);

	bool const  
		is_given
		= shape.name.compare(0, 8, "operator") == 0 || Nof_named(base.shapes, shape.name) != 0
	;

	if( is_given || nof_calls == 0 || nof_calls > Nof_named(program.shapes, shape.name) ){
		return{};
	}

	return
		{
			Item{
				shape.line, "new function '" + shape.name + "' is called at one place",
				1 + shape.nof_parms
			}
		}
	;
}

auto inner::New_functions(Program const &program, Program const &base)->std::vector<Item>{
	return
		gathered(
			program.shapes,
			[&program, &base, calls = called_names(*program.source)](
				Shape const &shape
			)->std::vector<Item>{
				return New_function(shape, program, base, calls);
			}
		)
	;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto inner::Beyond(
	std::vector<Foul> const &found, std::vector<Foul> const &given
)->std::vector<Foul>{
	std::map<std::string, int> allowance;
	std::vector<Foul> res;

	for(Foul const &foul : given){
		++allowance[foul.rule + foul.what];
	}

	std::copy_if(
		found.cbegin(), found.cend(), std::back_inserter(res),
		[&allowance](Foul const &foul)->bool{ return allowance[foul.rule + foul.what]-- <= 0; }
	);

	return res;
}

auto inner::Fouls_against(Program const &program, Program const &base)->std::vector<Foul>{
	return
		joined_all(
			{
				Beyond(
					fouls_of(*program.source, program.shapes), fouls_of(*base.source, base.shapes)
				),
				broken_promises(*base.source, base.shapes, *program.source, program.shapes)
			}
		)
	;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto acn::judge(Program const &program, Program const * const base)->Verdict{
	Source const &source = *program.source;

	std::vector<Item> const  
		new_functions = base ? inner::New_functions(program, *base) : std::vector<Item>{}
	;

	return
		{
			std::accumulate(
				program.shapes.cbegin(), program.shapes.cend(),
				Cost{
					0,
					std::accumulate(
						new_functions.cbegin(), new_functions.cend(), 0.0,
						[](double const sum, Item const &item)->double{ return sum + item.price; }
					),
					0, static_cast<double>( volume_of(source) ), 0
				},
				[](Cost const &sum, Shape const &s)->Cost{ return sum + cost_of(s); }
			),
			nof_tokens(base ? *base->source : source),
			base ? inner::Fouls_against(program, *base) : fouls_of(source, program.shapes),
			joined_all( { new_functions, gathered(program.shapes, unearned_names) } )
		}
	;
}
