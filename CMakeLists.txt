# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNight's CMake build.
#
# Configured, built and tested through the presets of CMakePresets.json, one tree per preset under
# build/cmake/<preset>, with Ninja; from a plain Windows shell, prefixed with build\scripts\vsenv.cmd. The target
# registry (build/scripts/tools/consumer_targets.txt) states every target and cmake/AfterNightRegistry.cmake makes
# each from its record; cmake/AfterNightToolchain.cmake states the compile contract; cmake/AfterNightOutputs.cmake
# places the binaries in the runnable tree, bin/<tag>/<configuration>; cmake/AfterNightSanitizers.cmake instruments an
# instrumented tree's targets (AFTERNIGHT_SANITIZE, AFTERNIGHT_FUZZ); cmake/AfterNightDependencies.cmake finds every
# external library; cmake/AfterNightChecks.cmake registers the build's checks and its tools' tests, and asks for the File
# API reply the checks read every tree through; cmake/AfterNightPackaging.cmake makes the installers, handing both
# packagers the version read below. A module's own definition lives beside its sources, in src/<Module>/CMakeLists.txt.
#
# A tree writes its build tree, build/cmake/<preset>, and its runnable tree, bin/<tag>/<configuration>, and nothing
# else.

# 4.2 is the first release whose File API states the libraries a target links itself, which the isolation checks read. A
# later one keeps the policies of 4.3, the newest the build was made under.
cmake_minimum_required(VERSION 4.2...4.3)

# The product's version, from the one place the application states it.
set(_an_version_header "${CMAKE_SOURCE_DIR}/src/AfterNightShellCore/core/ApplicationSession.h")
file(STRINGS "${_an_version_header}" _an_version_line REGEX "kProductVersion\\[\\] = \"[0-9]+\\.[0-9]+\\.[0-9]+\"")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" AN_PRODUCT_VERSION "${_an_version_line}")
if(AN_PRODUCT_VERSION STREQUAL "")
    message(FATAL_ERROR "${_an_version_header} states no kProductVersion the build can read")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_an_version_header}")
unset(_an_version_header)
unset(_an_version_line)

project(AfterNight VERSION ${AN_PRODUCT_VERSION} LANGUAGES C CXX)

# The private RAW stack is built in unless an explicit OFF leaves it out for a rollback build; the optional Python
# adapter likewise, OFF building it without the runtime, where it reports itself absent. The OpenCL proof backend has
# the opposite default: a tree has no GPU target unless AFTERNIGHT_OPENCL asks for one by name.
option(AFTERNIGHT_RAWSPEED "Build the private RAW decoding stack into the engine" ON)
option(AFTERNIGHT_PYTHON "Build the engine's Python adapter with the bundled Python runtime" ON)
option(AFTERNIGHT_OPENCL "Build the OpenCL proof backend and its suite (Windows, never shipped)" OFF)
set(AFTERNIGHT_SANITIZE "" CACHE STRING "The sanitizer the tree is instrumented with: address or thread")
set_property(CACHE AFTERNIGHT_SANITIZE PROPERTY STRINGS "" address thread)
option(AFTERNIGHT_FUZZ "Instrument the tree for libFuzzer (Linux)" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
include(AfterNightRegistry)
an_registry_check_options()
include(AfterNightToolchain)
include(AfterNightOutputs)
include(AfterNightSanitizers)
include(AfterNightDependencies)
include(AfterNightTesting)
include(AfterNightRuntime)
include(AfterNightChecks)
include(AfterNightPackaging)
enable_testing()

# What a target the registry no longer builds left in a runnable tree - its binary, its symbols, its import library -
# would pass for current, satisfy a loader looking beside it and reach a packager sweeping the directory, and nothing
# rebuilds or deletes it: every configure removes it (build/scripts/tools/active_targets.py invalidate).
execute_process(COMMAND "${AN_PYTHON}" "${CMAKE_SOURCE_DIR}/build/scripts/tools/active_targets.py" invalidate
                WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}" RESULT_VARIABLE _an_result OUTPUT_VARIABLE _an_output
                ERROR_VARIABLE _an_output)
if(NOT _an_result EQUAL 0)
    message(FATAL_ERROR "build/scripts/tools/active_targets.py invalidate failed:\n${_an_output}")
endif()
string(STRIP "${_an_output}" _an_output)
message(STATUS "${_an_output}")
unset(_an_result)
unset(_an_output)

# The modules, in link order, then the test side.
add_subdirectory(src/AfterNightPlatform)
add_subdirectory(src/AfterNightEngine)
add_subdirectory(src/AfterNightEnginePythonAdapter)
if(AFTERNIGHT_OPENCL AND WIN32)
    add_subdirectory(src/AfterNightEngineOpenClBackend)
elseif(AFTERNIGHT_OPENCL)
    message(STATUS "AFTERNIGHT_OPENCL makes nothing here: the OpenCL proof backend is made on Windows alone")
endif()
add_subdirectory(src/AfterNightBench)
add_subdirectory(src/AfterNightConsumerRuntime)
add_subdirectory(src/AfterNightExtensionProtocol)
# The docking framework, a third-party project built in the tree, before the first library that links it.
include("${CMAKE_SOURCE_DIR}/cmake/third_party/kddockwidgets.cmake")
add_subdirectory(src/AfterNightControls)
add_subdirectory(src/AfterNightStylePlugin)
add_subdirectory(src/AfterNightProcesses)
add_subdirectory(src/AfterNightShellCore)
add_subdirectory(src/AfterNightShellObservatory)
add_subdirectory(src/AfterNightExtensionRuntimeBackend)
add_subdirectory(src/AfterNightApp)
add_subdirectory(src/AfterNightCLI)
add_subdirectory(src/AfterNightExtensionHost)
add_subdirectory(src/AfterNightExtensionHostLite)
add_subdirectory(src/AfterNightTests)

# Every target's sources in one order, which decides the order its objects are linked in (an_order_sources says why).
an_order_sources()

# Every test executable under CTest, the checks and the tools' tests beside them, the deployments of what the binaries
# load at run time, and the installers made from that deployment.
an_register_suites()
an_register_checks()
an_runtime_targets()
an_packaging_targets()

# Every active record is made.
an_registry_verify()
