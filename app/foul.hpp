/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#pragma once

#include "shape.hpp"

#include <string>
#include <vector>

namespace acn{
	struct Foul;

	auto fouls_of(Source const &src, std::vector<Shape> const &shapes)->std::vector<Foul>;

	auto broken_promises(
		Source const &base, std::vector<Shape> const &base_shapes,
		Source const &src, std::vector<Shape> const &shapes
	)->std::vector<Foul>;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

struct acn::Foul{
	unsigned line;
	std::string rule, what;
};
