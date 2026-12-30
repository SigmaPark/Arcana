/*  SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
*   SPDX-License-Identifier: MIT License
*/
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

#include "flags.hpp"
#include "judge.hpp"
#include "score.hpp"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>

namespace fs = std::filesystem;

namespace{
	namespace inner{
		using namespace acn;

		struct Options;

		using Arg_itr = std::vector<std::string>::const_iterator;

		auto Take_arg(Arg_itr const itr, Arg_itr const end, Options &opt)->Arg_itr;
		auto Parse_args(std::vector<std::string> const &args)->Options;
		auto is_source(fs::path const &path)->bool;
		template<class ITR>
		auto Sources_in(ITR const directory)->std::set<std::string>;

		auto Sources_of(std::string const &target, bool const recursive)->std::set<std::string>;
		auto Judge_file(std::string const &path, Options const &opt)->Verdict;
		void Print_score(std::string const &title, Verdict const &verdict);
		void Print(std::string const &path, Verdict const &verdict, bool const verbose);
		auto Run(Options const &opt)->int;
	}
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

struct inner::Options{
	std::vector<std::string> targets, flags;
	std::string base, until, build_dir;
	bool recursive, verbose;
};

auto inner::Take_arg(Arg_itr const itr, Arg_itr const end, Options &opt)->Arg_itr{
	static std::map<std::string, bool Options::*> const  
		Switches = {  { "-r", &Options::recursive }, { "-v", &Options::verbose }  }
	;

	static std::map<std::string, std::string Options::*> const  
		Values
		= {  { "-b", &Options::base }, { "-u", &Options::until }, { "-p", &Options::build_dir }  }
	;

	auto const flag = Switches.find(*itr);
	auto const value = Values.find(*itr);

	if(flag != Switches.cend()){
		opt.*flag->second = true;
		return itr + 1;
	}

	if(value != Values.cend()){
		if(itr + 1 == end){
			throw std::invalid_argument(*itr + " requires an argument");
		}

		opt.*value->second = *(itr + 1);
		return itr + 2;
	}

	if( itr->compare(0, 1, "-") == 0 ){
		throw std::invalid_argument("unknown option: " + *itr);
	}

	opt.targets.push_back(*itr);
	return itr + 1;
}

auto inner::Parse_args(std::vector<std::string> const &args)->Options{
	Arg_itr const end = std::find(args.cbegin(), args.cend(), "--");

	Options  
		res{
			{}, { end == args.cend() ? end : end + 1, args.cend() }, "", "", "", false, false
		}
	;

	for(Arg_itr itr = args.cbegin(); itr != end;){
		itr = Take_arg(itr, end, res);
	}

	return res;
}

auto inner::is_source(fs::path const &path)->bool{
	static std::set<std::string> const  
		Extensions = { ".cpp", ".cc", ".cxx", ".hpp", ".h", ".cu", ".cuh" }
	;

	return fs::is_regular_file(path) && Extensions.count(path.extension().string()) != 0;
}

template<class ITR>
auto inner::Sources_in(ITR const directory)->std::set<std::string>{
	std::set<std::string> res;

	for(fs::directory_entry const &entry : directory){
		if( is_source(entry.path()) ){
			res.insert(entry.path().generic_string());
		}
	}

	return res;
}

auto inner::Sources_of(std::string const &target, bool const recursive)->std::set<std::string>{
	if( fs::is_regular_file(target) ){
		return{ target };
	}

	if( !fs::is_directory(target) ){
		throw std::invalid_argument("no such file or directory: " + target);
	}

	return
		recursive ? Sources_in( fs::recursive_directory_iterator(target) )
		: Sources_in( fs::directory_iterator(target) )
	;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto inner::Judge_file(std::string const &path, Options const &opt)->Verdict{
	Load_option load_opt{ {}, opt.until, std::nullopt };

	if(!opt.build_dir.empty()){
		load_opt.flags = flags_from(opt.build_dir, path);
	}

	load_opt.flags.insert(load_opt.flags.end(), opt.flags.cbegin(), opt.flags.cend());

	if(opt.base.empty()){
		return judge(  program_of( load(path, load_opt) ), nullptr  );
	}

	Program const base = program_of( load(opt.base, load_opt) );
	load_opt.given_asserts.emplace();

	for(Assertion const &a : base.source->asserts){
		load_opt.given_asserts->push_back(a.text);
	}

	return judge(  program_of( load(path, load_opt) ), &base  );
}

void inner::Print_score(std::string const &title, Verdict const &verdict){
	std::array<Subject, 5> const subjects = subjects_of(verdict.cost, verdict.nof_tokens);
	std::cout << title << ": " << std::fixed << std::setprecision(1) << total_of(subjects) << " ";

	for(Subject const &s : subjects){
		std::cout << " " << s.name << " " << std::setprecision(3) << s.score;
	}

	std::cout << "\n";
}

void inner::Print(std::string const &path, Verdict const &verdict, bool const verbose){
	for(Foul const &foul : verdict.fouls){
		std::cout << path << ":" << foul.line << " [" << foul.rule << "] " << foul.what << "\n";
	}

	for(Item const &item : verbose ? verdict.names : std::vector<Item>{}){
		std::cout
		<< path << ":" << item.line << " (naming " << item.price << ") " << item.what << "\n";
	}

	Print_score(path, verdict);
}

auto inner::Run(Options const &opt)->int{
	std::set<std::string> const  
		paths
		= [&opt]{
			std::set<std::string> res;

			for(std::string const &target : opt.targets){
				res.merge( Sources_of(target, opt.recursive) );
			}

			return res;
		}()
	;

	if(!opt.base.empty() && paths.size() != 1){
		throw std::invalid_argument("-b compares exactly one file");
	}

	Verdict sum{  { 0, 0, 0, 0, 0 }, 0, {}, {}  };

	for(std::string const &path : paths){
		Verdict const verdict = Judge_file(path, opt);
		Print(path, verdict, opt.verbose);
		sum = sum + verdict;
	}

	if(paths.size() > 1){
		Print_score( "[arcana] " + std::to_string(paths.size()) + " files", sum );
	}

	std::cout << "[arcana] " << sum.fouls.size() << " foul(s)\n";
	return sum.fouls.empty() ? 0 : 1;
}
//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$//--//--//--//--//-$

auto main(int const argc, char const * const * const argv)->int{
	try{
		inner::Options const opt = inner::Parse_args({ argv + 1, argv + argc });

		if(!opt.targets.empty()){
			return inner::Run(opt);
		}

		std::cerr
		<< "usage:\n"
		<< "  arcana <file|directory>... [-r] [-v] [-p <build>] [-u <text>] [-- <compiler flags>]\n"
		<< "  arcana <file> -b <starting file> "
		<< "[-v] [-p <build>] [-u <text>] [-- <compiler flags>]\n";
	}
	catch(std::exception const &e){
		std::cerr << "error: " << e.what() << "\n";
	}

	return 2;
}
