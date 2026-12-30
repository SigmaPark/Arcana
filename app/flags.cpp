/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#include "flags.hpp"
#include "source.hpp"

#include <clang-c/CXCompilationDatabase.h>

#include <filesystem>
#include <memory>
#include <stdexcept>

namespace{
	namespace inner{
		using namespace acn;

		auto Arguments_of(CXCompileCommand const command)->std::vector<std::string>;
	}
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto inner::Arguments_of(CXCompileCommand const command)->std::vector<std::string>{
	std::string const source = text_of( clang_CompileCommand_getFilename(command) );
	unsigned const n = clang_CompileCommand_getNumArgs(command);
	std::vector<std::string> res;

	for(unsigned i = 1; i < n; ++i){
		std::string const arg = text_of( clang_CompileCommand_getArg(command, i) );

		if(arg == "-o"){
			++i;
		}
		else if(arg != "-c" && arg != "--" && arg != source){
			res.push_back(arg);
		}
	}

	return res;
}

auto acn::flags_from(
	std::string const &build_dir, std::string const &path
)->std::vector<std::string>{
	CXCompilationDatabase_Error error;

	std::shared_ptr<void> const  
		database(
			clang_CompilationDatabase_fromDirectory(build_dir.c_str(), &error),
			clang_CompilationDatabase_dispose
		)
	;

	if(error != CXCompilationDatabase_NoError){
		throw std::runtime_error("no compile_commands.json in: " + build_dir);
	}

	std::string const  
		full = std::filesystem::absolute(path).lexically_normal().generic_string()
	;

	std::shared_ptr<void> const  
		own(
			clang_CompilationDatabase_getCompileCommands(database.get(), full.c_str()),
			clang_CompileCommands_dispose
		),
		all(
			clang_CompilationDatabase_getAllCompileCommands(database.get()),
			clang_CompileCommands_dispose
		)
	;

	CXCompileCommands const  
		commands = clang_CompileCommands_getSize(own.get()) != 0 ? own.get() : all.get()
	;

	return
		clang_CompileCommands_getSize(commands) == 0 ? std::vector<std::string>{}
		: inner::Arguments_of( clang_CompileCommands_getCommand(commands, 0) )
	;
}
