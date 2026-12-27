# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# The build's checks and its tools' tests, under CTest, and the File API reply the checks read.
#
# Every check docs/dev/LOCAL_VALIDATION.md lists as common to both platforms that answers in seconds is one test
# labelled `checks`, run from the repository's root with the arguments the list gives it - where the list names a
# runnable tree, this tree's - so `ctest --preset <preset>-checks` is the common check list. check_budgets.py stays
# out, run by hand as before: it measures a compiler for minutes. The campaigns themselves stay out too, and their
# --check forms, which need nothing built, are among the checks.
#
# Every *_test.py under build/scripts/tools is one test labelled `tools`, found by a configure-time glob, so a new tool
# test is run with the rest without being registered, and `ctest --preset <preset>-tools` runs them all. They are given
# the CMake and the Ninja this tree was configured with, which the tests of the build's own definitions configure
# scratch projects with. One that imports NumPy runs under the bundled interpreter where the build's own - the one on the
# path - has none: the bootstrap installs the bundled one with NumPy at its pin on every host, and a system's Python
# need not have it.
#
# The formatter's check, format_changed.py --check, is one test labelled `format`, alone: it reads the working tree's
# change against a base - CLANG_FORMAT_BASE, else origin/main - rather than the tree the preset built, so no preset of
# the suites, the checks or the tools' tests runs it, and `ctest --test-dir build/cmake/<preset> -L format` does.
#
# The checks read a configured tree through its File API reply - the codemodel, the cache, the files the configure read
# and the toolchains (build/scripts/tools/build_graph.py) - which this module asks for with cmake_file_api(QUERY). A
# configure answers that in the same run, the first of an empty tree included, where a query file written during a
# configure would be read only by the next one.
#
# Tests: build/scripts/tools/cmake_registry_test.py

include_guard(GLOBAL)

if(NOT CMAKE_SCRIPT_MODE_FILE)
    cmake_file_api(QUERY API_VERSION 1 CODEMODEL 2.9 CACHE 2 CMAKEFILES 1 TOOLCHAINS 1)
endif()

if(NOT DEFINED AN_TOOLS_DIRECTORY)
    get_filename_component(AN_TOOLS_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/../build/scripts/tools" ABSOLUTE)
endif()

# A check or a tool's test that runs past this many seconds has hung. A tool's test that takes minutes is named in
# AN_SLOW_TOOL_TESTS as <test>=<seconds>, three times what it takes; none does.
set(AN_CHECK_TIMEOUT 600)
set(AN_SLOW_TOOL_TESTS "")

# The bundled interpreter, which the bootstrap installs with the pinned packages.
if(NOT DEFINED AN_BUNDLED_PYTHON AND DEFINED AN_PYTHON_ROOT)
    if(WIN32)
        set(AN_BUNDLED_PYTHON "${AN_PYTHON_ROOT}/python.exe")
    else()
        set(AN_BUNDLED_PYTHON "${AN_PYTHON_ROOT}/bin/python3")
    endif()
endif()

# The interpreter that runs the tools' tests that import NumPy: the build's own where it has it, else the bundled one
# where that has; with neither, the build's own, whose test then fails naming what is missing.
function(an_numpy_python out)
    set(${out} "${AN_PYTHON}" PARENT_SCOPE)
    foreach(candidate IN ITEMS "${AN_PYTHON}" "${AN_BUNDLED_PYTHON}")
        if(NOT EXISTS "${candidate}")
            continue()
        endif()
        execute_process(COMMAND "${candidate}" -c "import numpy" RESULT_VARIABLE lacking OUTPUT_QUIET ERROR_QUIET)
        if(lacking EQUAL 0)
            set(${out} "${candidate}" PARENT_SCOPE)
            return()
        endif()
    endforeach()
endfunction()

# One check: `checks.<name>`, running <script> of the tools' directory with <arguments>.
function(an_check name script)
    add_test(NAME checks.${name} COMMAND "${AN_PYTHON}" "${AN_TOOLS_DIRECTORY}/${script}" ${ARGN}
             WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
    set_tests_properties(checks.${name} PROPERTIES LABELS checks TIMEOUT ${AN_CHECK_TIMEOUT})
endfunction()

# Registers every tool test and every light check of the common list. Called once, after the suites.
function(an_register_checks)
    file(GLOB_RECURSE tests CONFIGURE_DEPENDS "${AN_TOOLS_DIRECTORY}/*_test.py")
    list(SORT tests)
    set(numpy_python "")
    foreach(test IN LISTS tests)
        file(RELATIVE_PATH relative "${AN_TOOLS_DIRECTORY}" "${test}")
        string(REGEX REPLACE "\\.py$" "" stem "${relative}")
        string(REPLACE "/" "." stem "${stem}")
        set(timeout ${AN_CHECK_TIMEOUT})
        foreach(entry IN LISTS AN_SLOW_TOOL_TESTS)
            string(REPLACE "=" ";" pair "${entry}")
            list(GET pair 0 slow)
            list(GET pair 1 seconds)
            if(stem STREQUAL slow)
                set(timeout ${seconds})
            endif()
        endforeach()
        set(python "${AN_PYTHON}")
        file(STRINGS "${test}" imports_numpy REGEX "^[ \t]*(import|from) numpy([ .]|$)")
        if(imports_numpy)
            if(NOT numpy_python)
                an_numpy_python(numpy_python)
            endif()
            set(python "${numpy_python}")
        endif()
        add_test(NAME tools.${stem} COMMAND "${python}" "${test}" WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
        set_tests_properties(tools.${stem} PROPERTIES
            LABELS tools
            TIMEOUT ${timeout}
            ENVIRONMENT "AFTERNIGHT_CMAKE=${CMAKE_COMMAND};AFTERNIGHT_NINJA=${CMAKE_MAKE_PROGRAM}")
    endforeach()

    add_test(NAME format.changed COMMAND "${AN_PYTHON}" "${AN_TOOLS_DIRECTORY}/format_changed.py" --check
             WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
    set_tests_properties(format.changed PROPERTIES LABELS format TIMEOUT ${AN_CHECK_TIMEOUT})

    # What reads the symbols a published header declares exported: LLVM's reader, beside the compiler where the
    # compiler is LLVM's, and on Linux under the compiler's own version too.
    set(hints "")
    set(names llvm-readobj)
    if(CMAKE_CXX_COMPILER)
        get_filename_component(compiler_directory "${CMAKE_CXX_COMPILER}" DIRECTORY)
        list(APPEND hints "${compiler_directory}")
        string(REGEX MATCH "^[0-9]+" major "${CMAKE_CXX_COMPILER_VERSION}")
        if(major)
            list(APPEND names llvm-readobj-${major})
        endif()
    endif()
    find_program(AN_LLVM_READOBJ NAMES ${names} HINTS ${hints})
    set(binary_tool "")
    if(AN_LLVM_READOBJ)
        set(binary_tool --binary-tool "${AN_LLVM_READOBJ}")
    endif()

    an_check(check_include_layers check_include_layers.py)
    an_check(check_forbidden_constructs check_forbidden_constructs.py)
    an_check(check_process_state check_process_state.py)
    an_check(check_public_documentation check_public_documentation.py)
    an_check(check_engine_documentation check_engine_documentation.py)
    an_check(check_build_graph check_build_graph.py)
    an_check(check_header_architecture check_header_architecture.py)
    an_check(check_public_api check_public_api.py)
    an_check(check_public_api.binaries check_public_api.py ${binary_tool} --binaries "${AN_RUNNABLE_DIRECTORY}")
    an_check(check_installer_payload check_installer_payload.py)
    an_check(render_installer_artwork render_installer_artwork.py --check)
    an_check(check_deployed_runtimes check_deployed_runtimes.py --binaries "${AN_RUNNABLE_DIRECTORY}")
    an_check(check_gpu_backend_optionality check_gpu_backend_optionality.py)
    an_check(remove_gpu_proof remove_gpu_proof.py)
    an_check(run_fuzz_campaign run_fuzz_campaign.py --check)
    an_check(run_sanitizer_campaign run_sanitizer_campaign.py --check)
    an_check(run_fault_campaign run_fault_campaign.py --check)
    an_check(run_conformance_campaign run_conformance_campaign.py --check)
    an_check(run_performance_campaign run_performance_campaign.py --check)
    an_check(check_dependency_provenance check_dependency_provenance.py)
    an_check(check_safety_register check_safety_register.py)
    an_check(check_license_headers check_license_headers.py)
    an_check(check_markdown_links check_markdown_links.py)
    an_check(check_case_references check_case_references.py)
    an_check(check_signoff check_signoff.py)
    an_check(panel_kinds_reference panel_kinds_reference.py --check)
    an_check(generate_skimage_goldens generate_skimage_goldens.py check)
    an_check(check_consumer_state check_consumer_state.py)
    an_check(check_consumer_layering check_consumer_layering.py)
    an_check(consumer_targets consumer_targets.py check)
    an_check(product_measurement product_measurement.py check)
    an_check(check_shell_capabilities check_shell_capabilities.py --require-shell observatory)
endfunction()
