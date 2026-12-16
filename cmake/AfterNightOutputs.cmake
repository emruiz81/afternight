# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# Where a target's files go and what they are called.
#
# A tree's binaries, their symbol files and what the product loads at run time go to its runnable tree,
# bin/<tag>/<configuration>: the place the installers, the continuous-integration artifacts, the campaign runners and
# the crash symbolication guide name, and from which the suites find the repository by walking up. Objects, import
# libraries and Ninja's files stay in the build tree, build/cmake/<preset>. The tag is the toolchain's (clang-cl, msvc,
# clang); while the Premake build is the build of record its trees are bin/<toolchain>/<configuration>, so a CMake
# tree's tag carries "-cmake" and neither build can overwrite the other's binaries.
#
# A binary's name is its registry record's `output`, or the target's name, with `_d` in Debug unless the record names
# its `debug` one. Linux shared objects are unversioned. On Linux a binary's run path is written as the installed one,
# relative to $ORIGIN, so no absolute path of the machine that built it is ever written into it, and the debug
# information of a Release binary the product ships - a record of the `main` workspace - is split into <binary>.debug
# beside it, with a link to it: the packages carry the binary without it, and a crash dump is symbolicated with it
# (docs/dev/CRASH_SYMBOLICATION.md). A suite, a fuzz target and the benchmark layer ship nowhere and keep theirs inside,
# and so does a static library, whose objects a link reads.

include_guard(GLOBAL)

if(NOT DEFINED AN_RUNNABLE_TAG OR AN_RUNNABLE_TAG STREQUAL "")
    set(AN_RUNNABLE_TAG "${AN_TOOLCHAIN}-cmake" CACHE STRING "The runnable tree's tag: bin/<tag>/<configuration>")
endif()
string(TOLOWER "${CMAKE_BUILD_TYPE}" _an_configuration)
set(AN_RUNNABLE_DIRECTORY "${CMAKE_SOURCE_DIR}/bin/${AN_RUNNABLE_TAG}/${_an_configuration}" CACHE INTERNAL
    "The runnable tree, where the tree's binaries go")
unset(_an_configuration)

# Places one target's files and names its binary from its registry record. INSTALL_RPATH lists the run path entries a
# Linux binary carries, each relative to $ORIGIN.
function(an_apply_outputs target)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "INSTALL_RPATH")
    an_registry_binary_name(${target} "${CMAKE_BUILD_TYPE}" binary)
    set_target_properties(${target} PROPERTIES
        OUTPUT_NAME "${binary}"
        RUNTIME_OUTPUT_DIRECTORY "${AN_RUNNABLE_DIRECTORY}"
        LIBRARY_OUTPUT_DIRECTORY "${AN_RUNNABLE_DIRECTORY}"
        PDB_OUTPUT_DIRECTORY "${AN_RUNNABLE_DIRECTORY}"
        ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set_target_properties(${target} PROPERTIES
            BUILD_WITH_INSTALL_RPATH ON
            INSTALL_RPATH "${ARG_INSTALL_RPATH}")
        an_registry_field(${target} workspace workspace)
        get_target_property(type ${target} TYPE)
        if(workspace STREQUAL "main" AND NOT type STREQUAL "STATIC_LIBRARY")
            an_split_debug_info(${target})
        endif()
    endif()
endfunction()

# The Linux Release debug split: the binary's debug information kept in <binary>.debug beside it, the binary stripped
# of it, and a link from the binary to the file.
function(an_split_debug_info target)
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_BUILD_TYPE STREQUAL "Release")
        return()
    endif()
    find_program(AN_OBJCOPY NAMES objcopy llvm-objcopy REQUIRED)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${AN_OBJCOPY}" --only-keep-debug "$<TARGET_FILE:${target}>" "$<TARGET_FILE:${target}>.debug"
        COMMAND "${AN_OBJCOPY}" --strip-debug --strip-unneeded "$<TARGET_FILE:${target}>"
        COMMAND "${AN_OBJCOPY}" "--add-gnu-debuglink=$<TARGET_FILE:${target}>.debug" "$<TARGET_FILE:${target}>"
        VERBATIM)
endfunction()
