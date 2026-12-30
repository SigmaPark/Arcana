#	SPDX-FileCopyrightText: (c) 2026 Jin-Eon Park <greengb@naver.com> <sigma@gm.gist.ac.kr>
#	SPDX-License-Identifier: MIT License
#=========#=========#=========#=========#=========#=========#=========#=========#=========#=========

cmake_minimum_required(VERSION 3.21)

project(Arcana LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
foreach(cfg ${CMAKE_CONFIGURATION_TYPES})
	string(TOUPPER ${cfg} CFG)
	set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CFG} ${CMAKE_BINARY_DIR})
endforeach()

#=========#=========#=========#=========#=========#=========#=========#=========#=========#=========

file(GLOB LLVM_ROOTS "/usr/lib/llvm-*" "/opt/homebrew/opt/llvm" "/usr/local/opt/llvm")
list(SORT LLVM_ROOTS COMPARE NATURAL ORDER DESCENDING)

foreach(root ${LLVM_ROOT} $ENV{LLVM_ROOT} ${LLVM_ROOTS} "$ENV{ProgramFiles}/LLVM")
	if(NOT LIBCLANG_LIBRARY)
		unset(LIBCLANG_INCLUDE_DIR CACHE)
		find_path(LIBCLANG_INCLUDE_DIR clang-c/Index.h PATHS ${root}/include NO_DEFAULT_PATH)
		if(LIBCLANG_INCLUDE_DIR)
			find_library(LIBCLANG_LIBRARY NAMES clang libclang PATHS ${root}/lib NO_DEFAULT_PATH)
		endif()
	endif()
endforeach()

if(NOT LIBCLANG_INCLUDE_DIR OR NOT LIBCLANG_LIBRARY)
	message(FATAL_ERROR "libclang not found. Pass -DLLVM_ROOT=<LLVM install directory>.")
endif()

message(STATUS "libclang: ${LIBCLANG_LIBRARY}")

#=========#=========#=========#=========#=========#=========#=========#=========#=========#=========

file(GLOB APP_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/app/*.cpp)
list(REMOVE_ITEM APP_SOURCES ${CMAKE_SOURCE_DIR}/app/main.cpp)

add_library(arcana_core STATIC ${APP_SOURCES})
add_executable(arcana app/main.cpp)
add_executable(arcana_test test/test.cpp)

target_include_directories(arcana_core PUBLIC ${CMAKE_SOURCE_DIR}/app)
target_include_directories(arcana_core SYSTEM PUBLIC ${LIBCLANG_INCLUDE_DIR})
target_link_libraries(arcana_core PUBLIC ${LIBCLANG_LIBRARY})
target_link_libraries(arcana PRIVATE arcana_core)
target_link_libraries(arcana_test PRIVATE arcana_core)

foreach(target arcana_core arcana arcana_test)
	if(MSVC)
		target_compile_options(${target} PRIVATE /utf-8 /W4 /WX)
	else()
		target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
	endif()
endforeach()

#=========#=========#=========#=========#=========#=========#=========#=========#=========#=========

enable_testing()

add_test(NAME cases COMMAND arcana_test)
file(GLOB OWN_FILES CONFIGURE_DEPENDS RELATIVE ${CMAKE_SOURCE_DIR} app/*.?pp test/*.cpp)

foreach(file ${OWN_FILES})
	add_test(
		NAME self/${file}
		COMMAND arcana ${file} -p ${CMAKE_BINARY_DIR}
		WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
	)
endforeach()
