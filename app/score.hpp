/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#pragma once

#include "cost.hpp"

#include <array>

namespace acn{
	struct Subject;

	auto subjects_of(Cost const &cost, double const nof_tokens)->std::array<Subject, 5>;
	auto total_of(std::array<Subject, 5> const &subjects)->double;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

struct acn::Subject{
	char const *name;
	double score;
};
