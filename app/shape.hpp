/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#pragma once

#include "source.hpp"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace acn{
	struct State;
	struct Lambda;
	struct Local;
	struct Loop;
	struct Shape;

	auto shapes_of(Source const &src)->std::vector<Shape>;
	auto token_in(Shape const &shape, unsigned const offset)->Token_itr;
	auto called_names(Source const &src)->std::vector<std::string>;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

struct acn::State{
	std::string name;
	Span live;
	unsigned decl;
	int nof_read, nof_write;
	bool is_member;
};

struct acn::Lambda{
	Span whole, body;
	unsigned line;
	int nof_parms;
	bool is_called, initializes, is_mutable;

	std::string name;
	int nof_uses;

	std::string takes_all;
	std::map<std::string, bool> captures;
};

struct acn::Local{
	std::string name;
	unsigned line;
	int nof_uses, inlined_width;
	bool is_used_in_loop;
};

struct acn::Loop{
	Span whole, repeated;
	unsigned line;
	std::string head;
};

struct acn::Shape{
	std::string name;
	unsigned line;
	int nof_parms, nof_local_members;
	Token_itr begin, end;

	std::vector<State> states;
	std::vector<Lambda> lambdas;
	std::vector<Local> locals;
	std::vector<Loop> loops;
	std::vector<Span> blocks, ternaries;
	std::set<unsigned> unindexed;

	auto depth_at(unsigned const offset) const->int;
	auto nesting_at(unsigned const offset) const->int;
	auto owner_at(unsigned const offset) const->unsigned;
};
