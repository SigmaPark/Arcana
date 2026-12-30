/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#pragma once

#include "cost.hpp"
#include "foul.hpp"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace acn{
	struct Program;
	struct Verdict;

	auto program_of(Source source)->Program;
	auto judge(Program const &program, Program const * const base)->Verdict;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

struct acn::Program{
	std::shared_ptr<Source const> source;
	std::vector<Shape> shapes;
};

struct acn::Verdict{
	Cost cost;
	int nof_tokens;
	std::vector<Foul> fouls;
	std::vector<Item> names;

	auto operator+(Verdict const &v) const->Verdict;
};
