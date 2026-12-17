# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# The target registry, as the CMake build reads it.
#
# build/scripts/tools/consumer_targets.txt states every target of the build - its kind, whether it reaches the engine,
# whether it is made at all, the targets it links and what it compiles - and build/scripts/tools/isolated_sources.txt
# states the explicit source list an isolated test executable compiles. Those two files are the authority: the
# functions that make a target take from its record what a hand-written definition would otherwise repeat, and refuse
# what the registry does not declare, so the build and the checks that hold the build to the registry cannot drift
# apart. build/scripts/tools/consumer_targets.py holds the registry's own rules.
#
# Read here, as build/premake/afternight-targets.lua reads them: a record opens with "<keyword> <name>" at the start
# of a line, each field is an indented "<field> <value>" line, a line indented further continues the field before it,
# and comments and blank lines are ignored. Both files are configure dependencies, so a change to either configures
# the tree again.
#
# Refused here:
# - a target made with no record, or made as another kind than its record states, or made twice;
# - an opt-in record made without the option that asks for it, and an active one made under an option;
# - the AFTERNIGHT_PRODUCT_ENGINE environment variable: whether a target reaches the engine is stated per target, and
#   no flag sets it for every source file at once;
# - an instrumentation this tree cannot be made for (an_registry_check_options);
# - an isolated list that links a target the registry declares as no library, or names an external library or a Qt
#   module the build knows nothing of;
# - at the end of configure, an active record no definition made (an_registry_verify).
#
# Tests: build/scripts/tools/cmake_registry_test.py

include_guard(GLOBAL)

get_filename_component(_AN_REGISTRY_REPOSITORY "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
if(NOT DEFINED AN_REGISTRY_FILE)
    set(AN_REGISTRY_FILE "${_AN_REGISTRY_REPOSITORY}/build/scripts/tools/consumer_targets.txt")
endif()
if(NOT DEFINED AN_ISOLATED_SOURCES_FILE)
    set(AN_ISOLATED_SOURCES_FILE "${_AN_REGISTRY_REPOSITORY}/build/scripts/tools/isolated_sources.txt")
endif()

# The external libraries an isolated list may name, by the name the list uses.
set(AN_REGISTRY_EXTERNALS kddockwidgets python sodium tbb zstd)

# The text of a registry line is kept with its list separators, brackets and backslashes masked, so that CMake's list
# handling cannot split or join it; a value is unmasked when it is handed out.
function(_an_registry_unmask value out)
    string(REPLACE "<an-semicolon>" ";" value "${value}")
    string(REPLACE "<an-left-bracket>" "[" value "${value}")
    string(REPLACE "<an-right-bracket>" "]" value "${value}")
    string(REPLACE "<an-backslash>" "\\" value "${value}")
    set(${out} "${value}" PARENT_SCOPE)
endfunction()

# Reads one file of records into global properties: _AN_<store>_NAMES, the names in file order, and
# _AN_<store>_<name>_<field>, the list of a field's values in the record.
function(_an_registry_read file keyword store)
    if(NOT EXISTS "${file}")
        message(FATAL_ERROR "${file} does not exist; the build reads the target registry and cannot be configured "
                            "without it")
    endif()
    file(READ "${file}" content)
    string(REPLACE "\r" "" content "${content}")
    string(REPLACE "\\" "<an-backslash>" content "${content}")
    string(REPLACE ";" "<an-semicolon>" content "${content}")
    string(REPLACE "[" "<an-left-bracket>" content "${content}")
    string(REPLACE "]" "<an-right-bracket>" content "${content}")
    string(REPLACE "\n" ";" lines "${content}")

    set(names "")
    set(current "")
    set(last_field "")
    set(field_indent 0)
    set(number 0)
    foreach(line IN LISTS lines)
        math(EXPR number "${number} + 1")
        if(line MATCHES "^[ \t]*$" OR line MATCHES "^[ \t]*#")
            continue()
        endif()
        string(REGEX MATCH "^[ \t]*" leading "${line}")
        string(LENGTH "${leading}" indent)
        if(indent EQUAL 0)
            if(NOT line MATCHES "^([^ \t]+)[ \t]+([^ \t]+)[ \t]*$" OR NOT CMAKE_MATCH_1 STREQUAL keyword)
                message(FATAL_ERROR "${file}:${number}: expected \"${keyword} <name>\"")
            endif()
            set(current "${CMAKE_MATCH_2}")
            if(current IN_LIST names)
                message(FATAL_ERROR "${file}: ${current} is declared twice")
            endif()
            list(APPEND names "${current}")
            set(last_field "")
        elseif(current STREQUAL "")
            message(FATAL_ERROR "${file}:${number}: a field outside any record")
        elseif(NOT last_field STREQUAL "" AND indent GREATER field_indent)
            string(STRIP "${line}" text)
            get_property(values GLOBAL PROPERTY "_AN_${store}_${current}_${last_field}")
            list(POP_BACK values previous)
            list(APPEND values "${previous} ${text}")
            set_property(GLOBAL PROPERTY "_AN_${store}_${current}_${last_field}" "${values}")
        else()
            string(STRIP "${line}" stripped)
            string(REGEX MATCH "^([^ \t]+)[ \t]*(.*)$" matched "${stripped}")
            set(field "${CMAKE_MATCH_1}")
            string(STRIP "${CMAKE_MATCH_2}" value)
            set_property(GLOBAL APPEND PROPERTY "_AN_${store}_${current}_${field}" "${value}")
            set(last_field "${field}")
            set(field_indent ${indent})
        endif()
    endforeach()
    set_property(GLOBAL PROPERTY "_AN_${store}_NAMES" "${names}")
endfunction()

_an_registry_read("${AN_REGISTRY_FILE}" target REGISTRY)
_an_registry_read("${AN_ISOLATED_SOURCES_FILE}" sources SOURCES)
if(NOT CMAKE_SCRIPT_MODE_FILE)
    set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
                 "${AN_REGISTRY_FILE}" "${AN_ISOLATED_SOURCES_FILE}")
endif()

# The names of every record, in the registry's order.
function(an_registry_names out)
    get_property(names GLOBAL PROPERTY _AN_REGISTRY_NAMES)
    set(${out} "${names}" PARENT_SCOPE)
endfunction()

function(_an_registry_require name)
    get_property(names GLOBAL PROPERTY _AN_REGISTRY_NAMES)
    if(NOT name IN_LIST names)
        message(FATAL_ERROR "${name} is not declared in ${AN_REGISTRY_FILE}; declare it in the change that adds it")
    endif()
endfunction()

# One field of a record, its first value, or "-" when the record leaves it out.
function(an_registry_field name field out)
    _an_registry_require(${name})
    get_property(present GLOBAL PROPERTY "_AN_REGISTRY_${name}_${field}" SET)
    set(value "-")
    if(present)
        get_property(values GLOBAL PROPERTY "_AN_REGISTRY_${name}_${field}")
        list(GET values 0 value)
    endif()
    _an_registry_unmask("${value}" value)
    set(${out} "${value}" PARENT_SCOPE)
endfunction()

# The registry targets a record's `depends` names, as a list.
function(an_registry_depends name out)
    an_registry_field(${name} depends depends)
    set(result "")
    if(NOT depends STREQUAL "-")
        string(REPLACE "," ";" parts "${depends}")
        foreach(part IN LISTS parts)
            string(STRIP "${part}" part)
            if(NOT part STREQUAL "")
                list(APPEND result "${part}")
            endif()
        endforeach()
    endif()
    set(${out} "${result}" PARENT_SCOPE)
endfunction()

# The name of a target's binary in a configuration: the record's `output`, else the target's name; in Debug the
# record's `debug`, else that name with `_d`.
function(an_registry_binary_name name config out)
    an_registry_field(${name} output output)
    if(output STREQUAL "-")
        set(output "${name}")
    endif()
    if(config STREQUAL "Debug")
        an_registry_field(${name} debug debug)
        if(debug STREQUAL "-")
            set(debug "${output}_d")
        endif()
        set(output "${debug}")
    endif()
    set(${out} "${output}" PARENT_SCOPE)
endfunction()

function(_an_registry_system out)
    if(DEFINED CMAKE_SYSTEM_NAME AND NOT CMAKE_SYSTEM_NAME STREQUAL "")
        set(${out} "${CMAKE_SYSTEM_NAME}" PARENT_SCOPE)
    else()
        set(${out} "${CMAKE_HOST_SYSTEM_NAME}" PARENT_SCOPE)
    endif()
endfunction()

# Refuses an environment and options no tree can be made for, before anything is defined.
function(an_registry_check_options)
    if(DEFINED ENV{AFTERNIGHT_PRODUCT_ENGINE})
        message(FATAL_ERROR "AFTERNIGHT_PRODUCT_ENGINE is set; whether a target reaches the engine is stated per "
                            "target in ${AN_REGISTRY_FILE}, and no environment flag overrides it")
    endif()
    _an_registry_system(system)
    set(sanitize "${AFTERNIGHT_SANITIZE}")
    if(NOT sanitize STREQUAL "" AND NOT sanitize STREQUAL "address" AND NOT sanitize STREQUAL "thread")
        message(FATAL_ERROR "AFTERNIGHT_SANITIZE=${sanitize} names no sanitizer this tree can be made for; use "
                            "address or thread")
    endif()
    if(AFTERNIGHT_FUZZ AND NOT sanitize STREQUAL "")
        message(FATAL_ERROR "AFTERNIGHT_FUZZ and AFTERNIGHT_SANITIZE=${sanitize} name two generations; the libFuzzer "
                            "generation carries the address sanitizer already, so ask for one")
    endif()
    if(system STREQUAL "Windows" AND sanitize STREQUAL "thread")
        message(FATAL_ERROR "AFTERNIGHT_SANITIZE=thread has no Microsoft toolchain to build it; ThreadSanitizer is a "
                            "Clang arrangement")
    endif()
    if(system STREQUAL "Windows" AND AFTERNIGHT_FUZZ)
        message(FATAL_ERROR "AFTERNIGHT_FUZZ asks for the libFuzzer generation, and the Windows toolchains have no "
                            "libFuzzer; it is made on Linux")
    endif()
endfunction()

# Admits one target before it is made: it has a record, of the kind it is made as (shared, static, console or
# windowed), and it is made once. An opt-in record is made only under the option that asks for it, named with OPTION
# and on; an active record is made under none.
function(an_registry_admit name kind)
    cmake_parse_arguments(PARSE_ARGV 2 ARG "" "OPTION" "")
    _an_registry_require(${name})
    an_registry_field(${name} kind declared)
    if(NOT declared STREQUAL kind)
        message(FATAL_ERROR "${name} is declared ${declared} in ${AN_REGISTRY_FILE} and is made here as ${kind}")
    endif()
    an_registry_field(${name} state state)
    if(state STREQUAL "opt-in")
        if(NOT ARG_OPTION)
            message(FATAL_ERROR "${name} is opt-in: it is made only when the option that asks for it is on, and this "
                                "definition names none")
        endif()
        if(NOT "${${ARG_OPTION}}")
            message(FATAL_ERROR "${name} is opt-in and ${ARG_OPTION} is not on, so it is not made; make the definition "
                                "conditional on ${ARG_OPTION}")
        endif()
    elseif(state STREQUAL "active")
        if(ARG_OPTION)
            message(FATAL_ERROR "${name} is active: it is made in every tree and under no option, and this definition "
                                "names ${ARG_OPTION}")
        endif()
    else()
        message(FATAL_ERROR "${name} has the state ${state} in ${AN_REGISTRY_FILE}, which is neither active nor opt-in")
    endif()
    get_property(made GLOBAL PROPERTY _AN_REGISTRY_MADE)
    if(name IN_LIST made)
        message(FATAL_ERROR "${name} is made twice")
    endif()
    set_property(GLOBAL APPEND PROPERTY _AN_REGISTRY_MADE "${name}")
endfunction()

# The explicit source list of an isolated target, into <prefix>_UNITS, <prefix>_LINUX_UNITS, <prefix>_WINDOWS_UNITS,
# <prefix>_HEADERS, <prefix>_STUBS, <prefix>_INCLUDES, <prefix>_DEFINES, <prefix>_LINKS, <prefix>_EXTERNALS and
# <prefix>_QT. A link names a registry library and an external a library the build knows (AN_REGISTRY_EXTERNALS).
function(an_registry_isolated_list name prefix)
    an_registry_field(${name} sources sources)
    if(NOT sources MATCHES "^@(.+)$")
        message(FATAL_ERROR "${name} compiles source roots, not an explicit list; only an isolated target is made "
                            "from a list")
    endif()
    set(list_name "${CMAKE_MATCH_1}")
    get_property(lists GLOBAL PROPERTY _AN_SOURCES_NAMES)
    if(NOT list_name IN_LIST lists)
        message(FATAL_ERROR "${name} names the source list ${list_name}, which ${AN_ISOLATED_SOURCES_FILE} does not "
                            "declare")
    endif()
    foreach(entry UNITS LINUX_UNITS WINDOWS_UNITS HEADERS STUBS INCLUDES DEFINES LINKS EXTERNALS QT)
        set(result_${entry} "")
    endforeach()

    # The entries of one field of the list, each still masked: a value is unmasked once the part of it that is used
    # has been taken, so that a reason holding a list separator cannot split the entry.
    macro(_an_entries field)
        get_property(_present GLOBAL PROPERTY "_AN_SOURCES_${list_name}_${field}" SET)
        set(entries "")
        if(_present)
            get_property(entries GLOBAL PROPERTY "_AN_SOURCES_${list_name}_${field}")
        endif()
    endmacro()
    macro(_an_unmasked_entries field)
        _an_entries(${field})
        set(_unmasked "")
        foreach(_value IN LISTS entries)
            _an_registry_unmask("${_value}" _value)
            list(APPEND _unmasked "${_value}")
        endforeach()
        set(entries "${_unmasked}")
    endmacro()

    _an_entries(unit)
    foreach(entry IN LISTS entries)
        if(NOT entry MATCHES "^([^ \t]+)[ \t]*(.*)$")
            continue()
        endif()
        _an_registry_unmask("${CMAKE_MATCH_1}" file)
        _an_registry_unmask("${CMAKE_MATCH_2}" only)
        if(only STREQUAL "")
            list(APPEND result_UNITS "${file}")
        elseif(only STREQUAL "only=linux")
            list(APPEND result_LINUX_UNITS "${file}")
        elseif(only STREQUAL "only=windows")
            list(APPEND result_WINDOWS_UNITS "${file}")
        else()
            message(FATAL_ERROR "${AN_ISOLATED_SOURCES_FILE}: ${list_name}: ${file} carries ${only}")
        endif()
    endforeach()
    _an_entries(stub)
    foreach(entry IN LISTS entries)
        string(REGEX MATCH "^[^ \t]+" file "${entry}")
        _an_registry_unmask("${file}" file)
        list(APPEND result_STUBS "${file}")
    endforeach()
    _an_unmasked_entries(header)
    set(result_HEADERS "${entries}")
    _an_unmasked_entries(include)
    set(result_INCLUDES "${entries}")
    _an_unmasked_entries(define)
    set(result_DEFINES "${entries}")
    _an_unmasked_entries(link)
    get_property(names GLOBAL PROPERTY _AN_REGISTRY_NAMES)
    foreach(link IN LISTS entries)
        set(kind "")
        if(link IN_LIST names)
            an_registry_field(${link} kind kind)
        endif()
        if(NOT kind STREQUAL "shared" AND NOT kind STREQUAL "static")
            message(FATAL_ERROR "${list_name} in ${AN_ISOLATED_SOURCES_FILE} links ${link}, which ${AN_REGISTRY_FILE} "
                                "declares as no library")
        endif()
        list(APPEND result_LINKS "${link}")
    endforeach()
    _an_unmasked_entries(external)
    foreach(external IN LISTS entries)
        if(NOT external IN_LIST AN_REGISTRY_EXTERNALS)
            list(JOIN AN_REGISTRY_EXTERNALS ", " known)
            message(FATAL_ERROR "${list_name} in ${AN_ISOLATED_SOURCES_FILE} names the external library ${external}, "
                                "which the build knows nothing of (it knows ${known})")
        endif()
        list(APPEND result_EXTERNALS "${external}")
    endforeach()
    _an_unmasked_entries(qt)
    foreach(entry IN LISTS entries)
        string(REGEX REPLACE "[ \t]+" ";" modules "${entry}")
        list(APPEND result_QT ${modules})
    endforeach()

    foreach(entry UNITS LINUX_UNITS WINDOWS_UNITS HEADERS STUBS INCLUDES DEFINES LINKS EXTERNALS QT)
        set(${prefix}_${entry} "${result_${entry}}" PARENT_SCOPE)
    endforeach()
endfunction()

# Called once at the end of configure: every active record is made, unless PENDING names it as a record no CMake
# definition makes yet. A name PENDING lists must be a record, and one that is not made. The names are kept in the
# cache, AN_REGISTRY_PENDING, where the checks that hold a tree to the registry read them.
function(an_registry_verify)
    cmake_parse_arguments(PARSE_ARGV 0 ARG "" "" "PENDING")
    get_property(made GLOBAL PROPERTY _AN_REGISTRY_MADE)
    foreach(name IN LISTS ARG_PENDING)
        _an_registry_require(${name})
        if(name IN_LIST made)
            message(FATAL_ERROR "${name} is made now; take it out of the records still pending")
        endif()
    endforeach()
    an_registry_names(names)
    set(missing "")
    foreach(name IN LISTS names)
        an_registry_field(${name} state state)
        if(state STREQUAL "active" AND NOT name IN_LIST made AND NOT name IN_LIST ARG_PENDING)
            string(APPEND missing "\n  ${name} is declared active in ${AN_REGISTRY_FILE} and no CMake definition "
                                  "makes it")
        endif()
    endforeach()
    if(NOT missing STREQUAL "")
        message(FATAL_ERROR "Records with no target:${missing}")
    endif()
    if(NOT CMAKE_SCRIPT_MODE_FILE)
        set(AN_REGISTRY_PENDING "${ARG_PENDING}" CACHE INTERNAL "The registry's records no CMake definition makes yet")
    endif()
endfunction()

# The sources under one module's roots: every header, inline file and C or C++ source, found again whenever one is
# added or removed.
function(_an_glob_sources out)
    set(sources "")
    foreach(root IN LISTS ARGN)
        file(GLOB_RECURSE found CONFIGURE_DEPENDS
             "${CMAKE_CURRENT_SOURCE_DIR}/${root}/*.h" "${CMAKE_CURRENT_SOURCE_DIR}/${root}/*.hpp"
             "${CMAKE_CURRENT_SOURCE_DIR}/${root}/*.inl" "${CMAKE_CURRENT_SOURCE_DIR}/${root}/*.c"
             "${CMAKE_CURRENT_SOURCE_DIR}/${root}/*.cpp")
        list(APPEND sources ${found})
    endforeach()
    list(SORT sources)
    set(${out} "${sources}" PARENT_SCOPE)
endfunction()

# The sources a target compiles: those under its GLOB roots, then the files SOURCES names, each relative to the
# module's directory or whole.
function(_an_target_sources out)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "GLOB;SOURCES")
    _an_glob_sources(sources ${ARG_GLOB})
    foreach(file IN LISTS ARG_SOURCES)
        get_filename_component(path "${file}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
        list(APPEND sources "${path}")
    endforeach()
    set(${out} "${sources}" PARENT_SCOPE)
endfunction()

# What every target made from a record is given once it exists: its include roots, its defines, its links - the
# registry targets its record depends on, linked PRIVATE, then the external libraries LINK names - the compile contract
# and the outputs. A library passes another on to its consumers only when one of its published headers exposes it, and
# says so where it does. INCLUDE_ONLY names targets whose headers this one includes without linking them: their
# published include directories and definitions, and nothing of their link.
function(_an_target_finish name)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "PUBLIC_INCLUDE;PRIVATE_INCLUDE;DEFINES;LINK;INCLUDE_ONLY;INSTALL_RPATH")
    foreach(root IN LISTS ARG_PUBLIC_INCLUDE)
        get_filename_component(path "${root}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
        target_include_directories(${name} PUBLIC "${path}")
    endforeach()
    foreach(root IN LISTS ARG_PRIVATE_INCLUDE)
        get_filename_component(path "${root}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
        target_include_directories(${name} PRIVATE "${path}")
    endforeach()
    foreach(other IN LISTS ARG_INCLUDE_ONLY)
        if(NOT TARGET ${other})
            message(FATAL_ERROR "${name} includes the headers of ${other}, which is not defined before it")
        endif()
        get_target_property(system ${other} SYSTEM)
        set(scope PRIVATE)
        if(system)
            set(scope SYSTEM PRIVATE)
        endif()
        target_include_directories(${name} ${scope} "$<TARGET_PROPERTY:${other},INTERFACE_INCLUDE_DIRECTORIES>")
        target_compile_definitions(${name} PRIVATE "$<TARGET_PROPERTY:${other},INTERFACE_COMPILE_DEFINITIONS>")
    endforeach()
    target_compile_definitions(${name} PRIVATE ${ARG_DEFINES})
    an_registry_depends(${name} depends)
    target_link_libraries(${name} PRIVATE ${depends} ${ARG_LINK})
    an_apply_contract(${name})
    an_apply_outputs(${name} INSTALL_RPATH ${ARG_INSTALL_RPATH})
endfunction()

# Makes a first-party library from its registry record, which it must have and whose kind it must be.
#
#   an_library(<name> [STATIC] [OPTION <option>]
#              [GLOB <roots>...] [SOURCES <files>...]
#              [PUBLIC_INCLUDE <roots>...] [PRIVATE_INCLUDE <roots>...]
#              [DEFINES <macros>...] [LINK <imported targets>...] [INCLUDE_ONLY <targets>...]
#              [INSTALL_RPATH <entries>...])
#
# GLOB names the roots under the module's directory whose sources it compiles; PUBLIC_INCLUDE the roots its consumers
# include its headers from, PRIVATE_INCLUDE its own, in the order a unit searches them; DEFINES the macros it is
# compiled with; LINK the external libraries it links; INCLUDE_ONLY the targets whose headers it includes without
# linking them. STATIC makes a static library; OPTION names the option an opt-in record is made under. The compile
# contract and the outputs follow.
function(an_library name)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "STATIC" "OPTION"
                          "GLOB;SOURCES;PUBLIC_INCLUDE;PRIVATE_INCLUDE;DEFINES;LINK;INCLUDE_ONLY;INSTALL_RPATH")
    if(ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "an_library(${name}) was given what it does not read: ${ARG_UNPARSED_ARGUMENTS}")
    endif()
    if(ARG_STATIC)
        set(kind static)
        set(type STATIC)
    else()
        set(kind shared)
        set(type SHARED)
    endif()
    set(admission "")
    if(ARG_OPTION)
        set(admission OPTION ${ARG_OPTION})
    endif()
    an_registry_admit(${name} ${kind} ${admission})

    _an_target_sources(sources GLOB ${ARG_GLOB} SOURCES ${ARG_SOURCES})
    add_library(${name} ${type} ${sources})
    # A library states its own export macro in DEFINES; CMake's <name>_EXPORTS would be a second one nothing reads.
    set_target_properties(${name} PROPERTIES DEFINE_SYMBOL "")
    _an_target_finish(${name} PUBLIC_INCLUDE ${ARG_PUBLIC_INCLUDE} PRIVATE_INCLUDE ${ARG_PRIVATE_INCLUDE}
                      DEFINES ${ARG_DEFINES} LINK ${ARG_LINK} INCLUDE_ONLY ${ARG_INCLUDE_ONLY}
                      INSTALL_RPATH ${ARG_INSTALL_RPATH})
endfunction()

# Makes a first-party program from its registry record: a console program, or with WINDOWED one with a window and no
# console, whichever its record declares. The rest as an_library's, but a program publishes no include root.
#
#   an_executable(<name> [WINDOWED] [OPTION <option>] [GLOB <roots>...] [SOURCES <files>...]
#                 [PRIVATE_INCLUDE <roots>...] [DEFINES <macros>...] [LINK <imported targets>...]
#                 [INCLUDE_ONLY <targets>...] [INSTALL_RPATH <entries>...])
function(an_executable name)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "WINDOWED" "OPTION"
                          "GLOB;SOURCES;PRIVATE_INCLUDE;DEFINES;LINK;INCLUDE_ONLY;INSTALL_RPATH")
    if(ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "an_executable(${name}) was given what it does not read: ${ARG_UNPARSED_ARGUMENTS}")
    endif()
    set(kind console)
    set(subsystem "")
    if(ARG_WINDOWED)
        set(kind windowed)
        set(subsystem WIN32)
    endif()
    set(admission "")
    if(ARG_OPTION)
        set(admission OPTION ${ARG_OPTION})
    endif()
    an_registry_admit(${name} ${kind} ${admission})

    _an_target_sources(sources GLOB ${ARG_GLOB} SOURCES ${ARG_SOURCES})
    add_executable(${name} ${subsystem} ${sources})
    _an_target_finish(${name} PRIVATE_INCLUDE ${ARG_PRIVATE_INCLUDE} DEFINES ${ARG_DEFINES} LINK ${ARG_LINK}
                      INCLUDE_ONLY ${ARG_INCLUDE_ONLY} INSTALL_RPATH ${ARG_INSTALL_RPATH})
endfunction()

# Makes a test executable from its registry record, a console program: a Google Test suite, compiled with
# AFTERNIGHT_TESTS and linked to the test framework after the registry targets it depends on, unless NO_GTEST makes it
# a plain program whose exit status is its one case. RUNS names the programs and modules it starts or loads at run time,
# which are built before it, so a suite can never run against a stale host, plugin or tool. The rest as an_executable's.
#
#   an_suite(<name> [NO_GTEST] [OPTION <option>] [GLOB <roots>...] [SOURCES <files>...]
#            [PRIVATE_INCLUDE <roots>...] [DEFINES <macros>...] [LINK <imported targets>...] [RUNS <targets>...]
#            [INSTALL_RPATH <entries>...])
function(an_suite name)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "NO_GTEST" "OPTION"
                          "GLOB;SOURCES;PRIVATE_INCLUDE;DEFINES;LINK;RUNS;INSTALL_RPATH")
    if(ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "an_suite(${name}) was given what it does not read: ${ARG_UNPARSED_ARGUMENTS}")
    endif()
    set(admission "")
    if(ARG_OPTION)
        set(admission OPTION ${ARG_OPTION})
    endif()
    an_registry_admit(${name} console ${admission})

    _an_target_sources(sources GLOB ${ARG_GLOB} SOURCES ${ARG_SOURCES})
    add_executable(${name} ${sources})
    set(defines ${ARG_DEFINES})
    set(framework "")
    if(NOT ARG_NO_GTEST)
        list(PREPEND defines AFTERNIGHT_TESTS)
        set(framework an::gtest)
    endif()
    _an_target_finish(${name} PRIVATE_INCLUDE ${ARG_PRIVATE_INCLUDE} DEFINES ${defines}
                      LINK ${framework} ${ARG_LINK} INSTALL_RPATH ${ARG_INSTALL_RPATH})
    if(ARG_RUNS)
        add_dependencies(${name} ${ARG_RUNS})
    endif()
endfunction()

# Orders the sources of every target the functions here made as the Premake build of record links a project's
# objects: on Windows in its sources' order, which Premake sorts by path, byte by byte, MSBuild linking the compiled
# resources ahead of them; on Linux by the objects' names, byte by byte, as its make files list them - ties, there, by
# path. A program's static objects are made in the order its objects are linked: a test framework registers its cases,
# and runs them, in it, and a static object made from another made in a second unit reads that one made or not by it.
# Called once, after every definition, so that the units a generator writes into the tree - Qt's resource compiler's -
# are ordered with the others.
function(an_order_sources)
    _an_registry_system(system)
    string(ASCII 1 tie)
    get_property(made GLOBAL PROPERTY _AN_REGISTRY_MADE)
    foreach(target IN LISTS made)
        get_target_property(sources ${target} SOURCES)
        if(NOT sources)
            continue()
        endif()
        get_target_property(directory ${target} SOURCE_DIR)
        set(keyed "")
        foreach(source IN LISTS sources)
            cmake_path(ABSOLUTE_PATH source BASE_DIRECTORY "${directory}" NORMALIZE OUTPUT_VARIABLE path)
            if(system STREQUAL "Linux")
                cmake_path(GET path STEM LAST_ONLY stem)
                set(key "${stem}.o${tie}${path}")
            elseif(path MATCHES "\\.[rR][cC]$")
                set(key "0${path}")
            else()
                set(key "1${path}")
            endif()
            list(APPEND keyed "${key}\t${path}")
        endforeach()
        list(SORT keyed)
        list(TRANSFORM keyed REPLACE "^[^\t]*\t" "")
        set_property(TARGET ${target} PROPERTY SOURCES ${keyed})
    endforeach()
endfunction()

# The Qt package's target for a module a source list names by its one lower-case word.
set(_AN_QT_MODULES core=Core gui=Gui widgets=Widgets sql=Sql svg=Svg network=Network concurrent=Concurrent testlib=Test)
function(an_qt_module module out)
    foreach(entry IN LISTS _AN_QT_MODULES)
        string(REPLACE "=" ";" pair "${entry}")
        list(GET pair 0 word)
        list(GET pair 1 component)
        if(module STREQUAL word)
            set(${out} "Qt6::${component}" PARENT_SCOPE)
            return()
        endif()
    endforeach()
    message(FATAL_ERROR "A source list in ${AN_ISOLATED_SOURCES_FILE} names the Qt module ${module}, which the build "
                        "does not know")
endfunction()

# Makes an isolated test executable from its registry record and its source list in isolated_sources.txt, and from
# nothing else, so what it proves is the closure its list names: the list's units of the platform and its stubs, each
# compiled once; the list's include directories in its order, then the published headers of the class's engine, which
# it links; its definitions, after AFTERNIGHT_TESTS; and the libraries it names - a registry library for its binary
# alone ($<LINK_ONLY:...>), so that nothing a library hands its consumers reaches the suite unnamed, an external one and
# a Qt module through its imported target - then the test framework and vcpkg's header-only libraries, which every
# suite reads. A list's headers are the checks' business. A suite of Qt reads no directory of the build or the sources
# through Qt Test, and on Linux finds the libraries the deployment puts beside it in lib/. RUNS names the programs and
# modules it starts or loads at run time, which are built before it.
#
#   an_isolated_suite(<name> [RUNS <targets>...])
function(an_isolated_suite name)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "RUNS")
    if(ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "an_isolated_suite(${name}) was given what it does not read: ${ARG_UNPARSED_ARGUMENTS}")
    endif()
    an_registry_admit(${name} console)
    an_registry_isolated_list(${name} list)

    _an_registry_system(system)
    set(units ${list_UNITS} ${list_STUBS})
    if(system STREQUAL "Linux")
        list(APPEND units ${list_LINUX_UNITS})
    elseif(system STREQUAL "Windows")
        list(APPEND units ${list_WINDOWS_UNITS})
    endif()
    list(REMOVE_DUPLICATES units)
    list(TRANSFORM units PREPEND "${CMAKE_SOURCE_DIR}/")
    add_executable(${name} ${units})

    foreach(directory IN LISTS list_INCLUDES)
        target_include_directories(${name} PRIVATE "${CMAKE_SOURCE_DIR}/${directory}")
    endforeach()
    target_compile_definitions(${name} PRIVATE AFTERNIGHT_TESTS ${list_DEFINES})

    set(links "")
    set(named "")
    an_registry_field(${name} class class)
    if(class STREQUAL "engine")
        list(APPEND links AfterNightEngine)
        list(APPEND named AfterNightEngine)
    endif()
    foreach(link IN LISTS list_LINKS)
        if(NOT link IN_LIST named)
            list(APPEND links "$<LINK_ONLY:${link}>")
            list(APPEND named ${link})
        endif()
    endforeach()
    foreach(external IN LISTS list_EXTERNALS)
        list(APPEND links an::${external})
        # On Linux a suite that starts the interpreter links the dynamic loader's library with it, which the
        # interpreter loads its extension modules through.
        if(external STREQUAL "python" AND system STREQUAL "Linux")
            list(APPEND links dl)
        endif()
    endforeach()
    foreach(module IN LISTS list_QT)
        an_qt_module(${module} target)
        list(APPEND links ${target})
    endforeach()
    target_link_libraries(${name} PRIVATE ${links} an::gtest an::vcpkg_headers)

    set(run_path "")
    if(list_QT)
        set_target_properties(${name} PROPERTIES QT_SKIP_DEFAULT_TESTCASE_DIRS ON)
        set(run_path "$ORIGIN/lib")
    endif()
    an_apply_contract(${name})
    an_apply_outputs(${name} INSTALL_RPATH ${run_path})
    if(ARG_RUNS)
        add_dependencies(${name} ${ARG_RUNS})
    endif()
endfunction()
