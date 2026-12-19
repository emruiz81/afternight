# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# The benchmark layer.
#
# EngineBenchCommon holds the scenario catalogue, the fixtures, the oracles, the harness and the result schema, and it
# never includes or links the engine: an oracle that judges the engine's answer must not be computed by the engine. Its
# record depends on nothing, and no engine root reaches it. AfterNightEngineBench, the runner, links it and the engine
# and nothing else of AfterNight's, which check_build_graph.py holds.

an_library(EngineBenchCommon STATIC
    GLOB           common
    PUBLIC_INCLUDE common
    LINK           an::vcpkg_headers)
an_vector_floor(EngineBenchCommon)
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(EngineBenchCommon PRIVATE /utf-8 /Zc:__cplusplus)
endif()

# The runner. FFmpeg for the shared FFV1 fixture writer alone; it decodes through the engine. The benchmark layer's root
# is searched before the engine's, as in every target that compiles the layer's sources beside the engine's.
an_executable(AfterNightEngineBench
    GLOB            engine
    PRIVATE_INCLUDE common
    LINK            an::avformat an::avcodec an::avutil)
an_vector_floor(AfterNightEngineBench)
an_application_manifest(AfterNightEngineBench)
if(AN_TOOLCHAIN STREQUAL "msvc")
    # The adapter defines every scenario's body in one unit, and its Debug object holds more sections than the default
    # object format allows.
    target_compile_options(AfterNightEngineBench PRIVATE /utf-8 /Zc:__cplusplus /bigobj)
endif()

an_engine_loop(EngineBenchCommon AfterNightEngineBench)
