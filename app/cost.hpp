/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#pragma once

#include "shape.hpp"

#include <string>
#include <vector>

namespace acn{
	struct Cost;
	struct Item;

	auto cost_of(Shape const &shape)->Cost;
	auto nof_tokens(Source const &src)->int;
	auto volume_of(Source const &src)->int;
	auto unearned_names(Shape const &shape)->std::vector<Item>;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

struct acn::Cost{
	double load, naming, chunk, volume, depth;

	auto operator+(Cost const &c) const->Cost{
		return
			{
				load + c.load, naming + c.naming, chunk + c.chunk,
				volume + c.volume, depth + c.depth
			}
		;
	}
};

struct acn::Item{
	unsigned line;
	std::string what;
	int price;
};
