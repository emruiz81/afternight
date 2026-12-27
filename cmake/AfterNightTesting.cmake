# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# The suites under CTest.
#
# Every test executable the build makes - a target made from a registry record whose name starts with Test_ - is one
# CTest test, registered here from the record, so a suite is added by its directory, its record and, for an isolated
# suite, its source list, and no runner keeps a list of names. One test per executable, not per case: each suite keeps
# one storage root and its cases run in the order and the process they always ran in.
#
# CTest runs each suite through build/scripts/tools/run_suite.py, the target's TEST_LAUNCHER, which makes and removes
# its storage root, sets its environment and ends what it leaves running; in the executable's own directory, as the
# suites expect; with AFTERNIGHT_TEST_REQUIRE_EXTENSION_HOST=1, so a case that starts the full extension host fails
# rather than skips when the host is not deployed beside it. The test `stale-scratch` sweeps what earlier runs left in
# the temporary directory; every suite requires it as a fixture, so it runs once, first, whenever a suite runs.
#
# Labels: `product` for a suite the registry gives the product's runner, `engine` for every other one - the engine's
# own suites, the benchmark layer's and the fixture bridge - and `slow` for those whose whole run took over two minutes
# on the build of record. A suite's timeout is three times that run, and never under ten minutes, so a hung suite
# stops the sweep without a slow one being stopped.
#
# Tests: build/scripts/tools/cmake_registry_test.py (the labels and the timeouts)

include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/AfterNightRegistry.cmake")

set(AN_SUITE_LAUNCHER "${CMAKE_CURRENT_LIST_DIR}/../build/scripts/tools/run_suite.py")
get_filename_component(AN_SUITE_LAUNCHER "${AN_SUITE_LAUNCHER}" ABSOLUTE)

# The suites that ran longer than two minutes on the build of record, with three times that run in seconds: the
# timeout of each that runs longer than ten minutes so, and the `slow` label of all four. Test_ImageIntegration writes
# thousands of small files, which the hosted Windows runner does much slower than the build of record: its limit is
# three times its run there, 660 to 730 s when the runner's disk is not slow, and one slow run went past 1,020 s.
set(AN_SLOW_SUITES
    Test_ProcessFramework=2760
    Test_ImageIntegration=2100
    Test_ProcessesCombinations=750
    Test_ShellObservatory=600)
set(AN_SUITE_TIMEOUT 600)

# The labels of one suite, from its record.
function(an_suite_labels name out)
    an_registry_field(${name} runner runner)
    if(runner STREQUAL "product")
        set(labels product)
    else()
        set(labels engine)
    endif()
    foreach(entry IN LISTS AN_SLOW_SUITES)
        string(REPLACE "=" ";" pair "${entry}")
        list(GET pair 0 slow)
        if(name STREQUAL slow)
            list(APPEND labels slow)
        endif()
    endforeach()
    set(${out} "${labels}" PARENT_SCOPE)
endfunction()

# The seconds one suite may run before CTest stops it.
function(an_suite_timeout name out)
    set(timeout ${AN_SUITE_TIMEOUT})
    foreach(entry IN LISTS AN_SLOW_SUITES)
        string(REPLACE "=" ";" pair "${entry}")
        list(GET pair 0 slow)
        list(GET pair 1 seconds)
        if(name STREQUAL slow AND seconds GREATER timeout)
            set(timeout ${seconds})
        endif()
    endforeach()
    set(${out} "${timeout}" PARENT_SCOPE)
endfunction()

# Registers every test executable made so far, and the stale-scratch sweep before them. Called once, after every
# module's definition.
function(an_register_suites)
    get_property(made GLOBAL PROPERTY _AN_REGISTRY_MADE)
    set(suites "")
    foreach(name IN LISTS made)
        if(name MATCHES "^Test_")
            list(APPEND suites ${name})
        endif()
    endforeach()
    list(SORT suites)

    set(swept "")
    foreach(name IN LISTS suites)
        list(APPEND swept --suite ${name})
    endforeach()
    add_test(NAME stale-scratch COMMAND "${AN_PYTHON}" "${AN_SUITE_LAUNCHER}" --sweep ${swept})
    set_tests_properties(stale-scratch PROPERTIES FIXTURES_SETUP stale-scratch)

    foreach(name IN LISTS suites)
        set_target_properties(${name} PROPERTIES TEST_LAUNCHER "${AN_PYTHON};${AN_SUITE_LAUNCHER}")
        add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY "$<TARGET_FILE_DIR:${name}>")
        an_suite_labels(${name} labels)
        an_suite_timeout(${name} timeout)
        set_tests_properties(${name} PROPERTIES
            LABELS "${labels}"
            TIMEOUT ${timeout}
            ENVIRONMENT AFTERNIGHT_TEST_REQUIRE_EXTENSION_HOST=1
            FIXTURES_REQUIRED stale-scratch)
    endforeach()
endfunction()
