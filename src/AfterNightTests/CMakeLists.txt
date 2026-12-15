# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# The test side: one executable per area, each made from its registry record.

# The engine's side: what links the engine and nothing else of AfterNight's but the benchmark layer and the engine's
# own adapters. It is compiled as the engine is - the same instruction-set floor, and no contraction the source does not
# write, because a test's reference expressions and seeded fixtures are part of the numeric oracle and a compiler must
# not fuse an expected value the engine is required to evaluate with separate roundings.
function(_an_engine_side name)
    an_vector_floor(${name})
    an_no_contraction(${name})
    if(AN_TOOLCHAIN STREQUAL "msvc")
        target_compile_options(${name} PRIVATE /utf-8 /Zc:__cplusplus)
    endif()
    an_engine_loop(${name})
endfunction()

# A direct suite of the engine: everything under its directory, and the engine's published surface as its only
# AfterNight include root - never the engine's private one, so a test cannot reach past the published surface without
# the build graph saying so. A direct suite links the engine and nothing else of AfterNight's, so what it tests is the
# engine and not the product built on it; check_build_graph.py holds that. NO_GTEST makes a plain program whose exit
# status is its one case.
function(an_engine_suite name)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "NO_GTEST" "OPTION" "SOURCES;PRIVATE_INCLUDE;LINK")
    set(passed "")
    if(ARG_NO_GTEST)
        list(APPEND passed NO_GTEST)
    endif()
    if(ARG_OPTION)
        list(APPEND passed OPTION ${ARG_OPTION})
    endif()
    an_suite(${name} ${passed} GLOB ${name} SOURCES ${ARG_SOURCES} PRIVATE_INCLUDE ${ARG_PRIVATE_INCLUDE}
             LINK ${ARG_LINK})
    _an_engine_side(${name})
endfunction()

# The core domain, and the domains that arrived after it, one suite each, so a failure says what kind of claim broke:
# the runtime (the engine context, its lifetime and configuration), the image model, the image operations,
# calibration, stars, registration, astrometry, colour science, stacking, the external adapters (which build with none
# of their libraries present), the kernel substrate and its scalar oracle, the consumer-shape probes and the fault and
# cancellation campaign.
foreach(_an_suite Test_EngineCore Test_EngineRuntime Test_EngineImageOps Test_EngineCalibration Test_EngineStars
                  Test_EngineRegistration Test_EngineAstrometry Test_EngineColor Test_EngineStacking Test_EngineInterop
                  Test_EngineKernels Test_EngineConsumerProbes Test_EngineFaults)
    an_engine_suite(${_an_suite})
endforeach()
unset(_an_suite)

# The image model. It writes its own video fixtures with FFmpeg's libraries, since the engine reads video and has no
# encoder, and its XISF cases write and read back the forms of a unit through OpenXISF's own writer and reader rather
# than the code under test.
an_engine_suite(Test_EngineImage LINK an::avformat an::avcodec an::avutil an::openxisf)

# The public-header smoke client, built as a consumer outside the repository would build: the published headers, the
# import library, and no test framework.
an_engine_suite(Test_EnginePublicHeaders NO_GTEST)

# The library-parity sweep: what the engine computes that OpenCV, GSL or LibRaw also compute, run against that library
# on the same seeded inputs and held to a stated distance. The libraries are linked for their answers only. Its bilinear
# row uses the benchmark layer's engine-neutral long-double oracle to decide which side moved.
an_engine_suite(Test_EngineLibraryParity
    SOURCES         ../AfterNightBench/common/BilinearResampleOracle.cpp
    PRIVATE_INCLUDE ../AfterNightBench/common
    LINK            an::opencv_core an::opencv_imgproc an::gsl an::gslcblas an::libraw)

# The optional Python adapter's suite: the one direct suite that links a second AfterNight library, the shape the
# optional adapter has by construction, which check_build_graph.py permits here and nowhere else.
an_engine_suite(Test_EnginePythonAdapter)

# The opt-in OpenCL proof backend's suite, made with the backend or not at all. Every device case skips by name on a
# host with no OpenCL GPU.
if(TARGET AfterNightEngineOpenClBackend)
    an_engine_suite(Test_EngineOpenClBackend OPTION AFTERNIGHT_OPENCL)
endif()

# The fuzz targets: one program per subject, the shape a coverage-guided fuzzer requires, each driving one
# LLVMFuzzerTestOneInput through the shared harness and, in this build, the standalone driver that replays the seeds and
# mutates them deterministically - which makes the campaign runnable where there is no libFuzzer. A fuzz target links
# the engine alone and no test framework: a fuzzer recognizes one way to fail.
foreach(_an_target Fuzz_EngineDescriptor Fuzz_EngineConversion Fuzz_EnginePixelMath Fuzz_EngineMetadata
                   Fuzz_EngineCodec Fuzz_EngineSequence)
    an_executable(${_an_target} GLOB ${_an_target} SOURCES FuzzEngine/FuzzHarness.cpp FuzzEngine/FuzzDriver.cpp)
    _an_engine_side(${_an_target})
endforeach()
unset(_an_target)

# The benchmark layer's own suite: the layer and the test framework, no engine.
an_suite(Test_EngineBenchCommon GLOB Test_EngineBenchCommon)
an_vector_floor(Test_EngineBenchCommon)
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(Test_EngineBenchCommon PRIVATE /utf-8 /Zc:__cplusplus)
endif()
an_engine_loop(Test_EngineBenchCommon)

# The fixture bridge: the seam between the engine and the engine-neutral benchmark layer, where a benchmark would end up
# measuring a different frame than its scenario described. It compiles the runner's own bridge sources rather than
# copies, so what it tests is what the runner runs, and its raw-dump cases run the runner beside it.
an_suite(Test_EngineFixtureBridge
    GLOB            Test_EngineFixtureBridge
    SOURCES         ../AfterNightBench/engine/FixtureBridge.cpp ../AfterNightBench/engine/RawDumpExport.cpp
    PRIVATE_INCLUDE ../AfterNightBench/common ../AfterNightBench/engine
    RUNS            AfterNightEngineBench)
an_vector_floor(Test_EngineFixtureBridge)
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(Test_EngineFixtureBridge PRIVATE /utf-8 /Zc:__cplusplus)
endif()
an_engine_loop(Test_EngineFixtureBridge)

# The platform library's own suite: that library and the test framework, nothing else of AfterNight's - not the engine,
# no Qt - the property the command-line tool and the runtime backend rely on.
an_suite(Test_Platform GLOB Test_Platform)
if(WIN32)
    target_compile_options(Test_Platform PRIVATE /utf-8 /Zc:__cplusplus)
endif()
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(Test_Platform PRIVATE /wd4251)
endif()
