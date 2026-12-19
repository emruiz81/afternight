# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# A scratch project whose configured tree is the fixture of the build-graph tools' CMake front end.
#
# Its targets carry the names of AfterNight's own, so the rules that hold the real build read it as they read the real
# tree, and each is the smallest thing that shows one fact a rule reads: a shared library with a published include
# root and per-file instruction-set completions, an imported library, a static library, a program, a precompiled
# header on a product library, a test executable, a fuzz target and a target that builds nothing; src/AfterNightCLI is a module whose
# record no definition makes yet. Nothing here is built: the fixture is what configuring it with Ninja and clang-cl
# writes - the File API reply and compile_commands.json - with the project's own directory written as @SOURCE@.
# build/scripts/tools/cmake_tree_fixture.py puts it back where a configure wrote it, and says how it is made again.

cmake_minimum_required(VERSION 4.3)

cmake_file_api(QUERY API_VERSION 1 CODEMODEL 2.9 CACHE 2 CMAKEFILES 1 TOOLCHAINS 1)

project(Fixture LANGUAGES CXX)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/bin/fixture/release")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/bin/fixture/release")
set(CMAKE_PDB_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/bin/fixture/release")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(AN_REGISTRY_PENDING "AfterNightCLI" CACHE INTERNAL "The records no definition makes yet")
set(AN_RUNNABLE_DIRECTORY "${CMAKE_SOURCE_DIR}/bin/fixture/release" CACHE PATH "Where the binaries are deployed")

# An imported shared library, as the build declares every external one.
add_library(an::tbb SHARED IMPORTED GLOBAL)
set_target_properties(an::tbb PROPERTIES
    IMPORTED_LOCATION "${CMAKE_SOURCE_DIR}/deps/bin/tbb12.dll"
    IMPORTED_IMPLIB "${CMAKE_SOURCE_DIR}/deps/lib/tbb12.lib")
target_include_directories(an::tbb SYSTEM INTERFACE "${CMAKE_SOURCE_DIR}/deps/include")

add_library(AfterNightPlatform SHARED src/AfterNightPlatform/src/Logger.cpp)
target_include_directories(AfterNightPlatform PUBLIC src/AfterNightPlatform/include)

add_library(AfterNightEngine SHARED src/AfterNightEngine/src/core/Status.cpp
                                    src/AfterNightEngine/src/backends/cpu/StretchCpu.cpp)
target_include_directories(AfterNightEngine PUBLIC src/AfterNightEngine/include)
target_compile_options(AfterNightEngine PRIVATE /arch:AVX2 /clang:-ffp-contract=off)
set_source_files_properties(src/AfterNightEngine/src/backends/cpu/StretchCpu.cpp PROPERTIES COMPILE_OPTIONS "-maes;-mpclmul")
target_link_libraries(AfterNightEngine PRIVATE an::tbb)

add_library(AfterNightEnginePythonAdapter SHARED src/AfterNightEnginePythonAdapter/Adapter.cpp)
target_link_libraries(AfterNightEnginePythonAdapter PRIVATE AfterNightEngine)

add_library(AfterNightExtensionProtocol SHARED src/AfterNightExtensionProtocol/Protocol.cpp)
add_executable(AfterNightExtensionHostLite src/AfterNightExtensionHostLite/main.cpp)
target_link_libraries(AfterNightExtensionHostLite PRIVATE AfterNightExtensionProtocol)

add_library(AfterNightControls SHARED src/AfterNightControls/Controls.cpp)
target_precompile_headers(AfterNightControls PRIVATE src/AfterNightControls/stdafx.h)
target_link_libraries(AfterNightControls PRIVATE AfterNightEngine AfterNightPlatform)

add_library(AfterNightProcesses SHARED src/AfterNightProcesses/Processes.cpp)
target_link_libraries(AfterNightProcesses PRIVATE AfterNightControls AfterNightEngine AfterNightPlatform)

add_library(EngineBenchCommon STATIC src/AfterNightBench/common/Oracle.cpp)

add_executable(Test_EngineCore src/AfterNightTests/Test_EngineCore/CoreTest.cpp)
target_link_libraries(Test_EngineCore PRIVATE AfterNightEngine EngineBenchCommon)

add_executable(Fuzz_EngineCodec src/AfterNightTests/FuzzEngine/FuzzCodec.cpp)
target_link_libraries(Fuzz_EngineCodec PRIVATE AfterNightEngine)

add_custom_target(runtime COMMAND "${CMAKE_COMMAND}" -E true)
