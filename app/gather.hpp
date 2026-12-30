/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#pragma once

#include <initializer_list>
#include <vector>

namespace acn{
	template<class RANGE, class FUNC>
	auto gathered(RANGE const &range, FUNC const &func)->decltype( func(*range.begin()) ){
		decltype( func(*range.begin()) ) res;

		for(auto const &each : range){
			auto const part = func(each);
			res.insert(res.end(), part.begin(), part.end());
		}

		return res;
	}

	template<class T, class PRED, class FUNC>
	auto mapped_if(
		std::vector<T> const &range, PRED const &pred, FUNC const &func
	)->std::vector<decltype( func(range.front()) )>{
		std::vector<decltype( func(range.front()) )> res;

		for(T const &each : range){
			if( pred(each) ){
				res.push_back( func(each) );
			}
		}

		return res;
	}

	template<class T>
	auto joined_all(std::initializer_list< std::vector<T> > const parts)->std::vector<T>{
		return gathered( parts, [](std::vector<T> const &part)->std::vector<T>{ return part; } );
	}
}
