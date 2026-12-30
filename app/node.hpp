/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#pragma once

#include "shape.hpp"

#include <string>
#include <vector>

namespace acn{
	struct Node;
	struct Alias;

	auto nof_leaves(CXType const type, std::string const &path, int const depth = 0)->int;
	auto bare_name(CXType const type)->std::string;
	auto is_constexpr(Tokens const &tokens, Node const &node)->bool;
	auto nof_parameters(CXCursor const function)->int;
	auto is_unnamed(std::string const &name)->bool;
	auto is_reference(CXType const type)->bool;
	auto makes_temporary(CXCursor const variable, Tokens const &tokens)->bool;

	auto aliases_of(Source const &src, std::vector<Node> const &nodes)->std::vector<Alias>;

	auto lambdas_of(
		Source const &src, std::vector<Node> const &nodes, std::vector<Alias> const &aliases
	)->std::vector<Lambda>;

	auto states_of(
		Source const &src, CXCursor const function, std::vector<Node> const &nodes,
		std::vector<Lambda> const &lambdas
	)->std::vector<State>;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

struct acn::Node{
	CXCursor cursor;
	CXCursorKind kind, parent, grandparent;
	Span span;
	unsigned scope_end, statement;
};

struct acn::Alias{
	std::string name, root;
	bool is_const;
};
