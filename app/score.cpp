/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#include "score.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace acn{
	static auto Score_of(double const cost, double const pivot, double const power)->double;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto acn::Score_of(double const cost, double const pivot, double const power)->double{
	static double constexpr Enough = 0.9, Floor = 0.25, Slope = 0.1;
	static double const Half_pi = std::acos(0.0);

	double const line = pivot / std::pow( std::tan(Enough * Half_pi), 1 / power );

	double const  
		felt
		= cost >= line ? cost : line * std::pow( std::max(cost / line, Floor), Slope )
	;

	return std::atan( std::pow(pivot / felt, power) ) / Half_pi;
}

auto acn::subjects_of(Cost const &cost, double const nof_tokens)->std::array<Subject, 5>{
	return
		{
			Subject{ "load", Score_of(cost.load / nof_tokens, 24.53, 2.1) },
			Subject{ "naming", Score_of(cost.naming / nof_tokens, 0.01731, 2.0) },
			Subject{ "chunk", Score_of(cost.chunk / nof_tokens, 300.6, 2.9) },
			Subject{ "volume", Score_of(cost.volume / nof_tokens, 1.698, 4.0) },
			Subject{ "depth", Score_of(cost.depth / nof_tokens, 1.2154, 2.0) }
		}
	;
}

auto acn::total_of(std::array<Subject, 5> const &subjects)->double{
	return
		1000
		* std::pow(
			std::accumulate(
				subjects.cbegin(), subjects.cend(), 1.0,
				[](double const product, Subject const &s)->double{ return product * s.score; }
			),
			1.0 / subjects.size()
		)
	;
}
