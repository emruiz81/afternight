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
# LLVMFuzzerTestOneInput through the shared harness and the standalone driver that replays the seeds and mutates them
# deterministically - which makes the campaign runnable where there is no libFuzzer. The libFuzzer generation links
# libFuzzer's own main instead (an_libfuzzer_target). A fuzz target links the engine alone and no test framework: a
# fuzzer recognizes one way to fail.
foreach(_an_target Fuzz_EngineDescriptor Fuzz_EngineConversion Fuzz_EnginePixelMath Fuzz_EngineMetadata
                   Fuzz_EngineCodec Fuzz_EngineSequence)
    an_executable(${_an_target} GLOB ${_an_target} SOURCES FuzzEngine/FuzzHarness.cpp FuzzEngine/FuzzDriver.cpp)
    _an_engine_side(${_an_target})
    an_libfuzzer_target(${_an_target})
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

# The consumer runtime's own suite: that library, the engine it is built on, the platform library and the test
# framework, and nothing else of AfterNight's - no Qt, no Python - the closure the command-line tool and the runtime
# backend rely on. Its images are built through the engine directly.
an_suite(Test_ConsumerRuntime GLOB Test_ConsumerRuntime)
if(WIN32)
    target_compile_options(Test_ConsumerRuntime PRIVATE /utf-8 /Zc:__cplusplus)
endif()
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(Test_ConsumerRuntime PRIVATE /wd4251)
endif()

# The command-line tool's suite: the tool's units but its entry point, with the engine-neutral fixtures and records it
# is held to, and the tool's own binary run beside it, which is therefore built before it. It links what the tool links
# - the runtime, the engine and the platform library - and nothing else of AfterNight's: no Qt, no Python.
an_suite(Test_AfterNightCLI
    GLOB            Test_AfterNightCLI
    SOURCES         ../AfterNightCLI/CommandLine.cpp ../AfterNightCLI/ConsoleText.cpp
                    ../AfterNightCLI/InterruptWatch.cpp ../AfterNightCLI/OneShotRun.cpp
                    ../AfterNightCLI/OutputPolicy.cpp
                    fixtures/common/FixtureCatalogue.cpp fixtures/common/FixtureDigest.cpp
                    fixtures/common/FixtureExpectation.cpp fixtures/common/FixtureFits.cpp
                    fixtures/common/FixtureImage.cpp fixtures/common/PresentationCases.cpp
    PRIVATE_INCLUDE . ../AfterNightCLI
    RUNS            AfterNightCLI)
an_no_contraction(Test_AfterNightCLI)
if(WIN32)
    target_compile_options(Test_AfterNightCLI PRIVATE /utf-8 /Zc:__cplusplus)
endif()
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(Test_AfterNightCLI PRIVATE /wd4251)
endif()

# The runtime backend's driver. It loads the backend module by its file name as the full host does - so the module is
# built before it - runs the embedded Python module through the bundled interpreter, and starts itself again for the
# lifecycle scenarios that need a process of their own. It links what the backend links - the consumer runtime, the
# engine, the platform library and the interpreter - to read the session capsule as the host does, and no Qt and no
# product library, so every module the backend brings into its process is the backend's.
an_suite(Test_ExtensionRuntimeBackend
    GLOB            Test_ExtensionRuntimeBackend
    PRIVATE_INCLUDE . ../AfterNightExtensionRuntimeBackend
    LINK            an::python
    RUNS            AfterNightExtensionRuntimeBackend)
an_no_contraction(Test_ExtensionRuntimeBackend)
an_pybind11_units(Test_ExtensionRuntimeBackend)
if(WIN32)
    target_compile_definitions(Test_ExtensionRuntimeBackend PRIVATE NOMINMAX)
    target_compile_options(Test_ExtensionRuntimeBackend PRIVATE /utf-8 /Zc:__cplusplus /bigobj)
endif()
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(Test_ExtensionRuntimeBackend PRIVATE /wd4251)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(Test_ExtensionRuntimeBackend PRIVATE dl)
    target_link_options(Test_ExtensionRuntimeBackend PRIVATE "LINKER:-z,noexecstack")
endif()

# The isolated executables: each compiles exactly the source list build/scripts/tools/isolated_sources.txt names for it
# - no directory glob - includes exactly the directories that list names and links what it names, so a suite proves the
# closure it names (an_isolated_suite); build/scripts/tools/consumer_targets.py holds the tree to both files. They are
# compiled as the test side's isolated executables always were: UTF-8 sources and a truthful __cplusplus under both
# Windows compilers, objects past the default section limit in Debug, where the larger case files have more sections
# than the default format holds, and C4251 silenced under the Microsoft compiler.
function(_an_isolated name)
    an_isolated_suite(${name} ${ARGN})
    if(WIN32)
        target_compile_options(${name} PRIVATE /Zc:__cplusplus /utf-8 $<$<CONFIG:Debug>:/bigobj>)
    endif()
    if(AN_TOOLCHAIN STREQUAL "msvc")
        target_compile_options(${name} PRIVATE /wd4251)
    endif()
endfunction()

# The fixture layers: the engine-neutral layer with the Qt-only harness, and the engine's fixture adapter, each in an
# executable of its own so that the neutral one reaches nothing of the engine.
_an_isolated(Test_FixtureNeutral)
_an_isolated(Test_FixtureEngine)

# The system-information panel's memory parser, held by its suite against the Controls library.
_an_isolated(Test_SystemInformationPanel)

# The Controls suites, each compiling its own cases and linking the Controls library instead of compiling the library's
# sources into itself: the session bridge; the consumer fault campaign over the product's publication and read paths;
# the service interfaces; the image view; the process framework, its window and its real-time preview window; the image
# history; the file and image coordinators; the plate solve and the catalogs; the histogram, statistics and curve
# widgets; the mask drawing tools; the sequences; the extension buffer seam; the settings pages and dialogs; the dock
# library and the application's decorations over it; and the cases that need the Controls classes they exercise
# compiled into the executable.
foreach(_an_suite Test_ControlsSession Test_ConsumerFaults Test_ControlsServices Test_ControlsViewer
                  Test_ControlsProcessFramework Test_ImageProcessControl Test_ImageRTPreviewControl Test_ControlsHistory
                  Test_ControlsFiles Test_ControlsAstrometry Test_ControlsStatistics Test_MaskDrawing
                  Test_ControlsSequences Test_ControlsExtensionSeam Test_ControlsDialogs Test_ControlsDocking
                  Test_ControlsSeams)
    _an_isolated(${_an_suite})
endforeach()
# The Controls units the seams' suite compiles include the library's precompiled header, and with it oneTBB's, which
# asks a Windows linker for its import library by name; the library is named by its path here, where the Premake
# definitions gave every isolated suite vcpkg's library folder to find it in. On Linux the header asks for nothing.
if(WIN32)
    target_link_libraries(Test_ControlsSeams PRIVATE an::tbb)
endif()

# The consumer fuzz targets: the integration's durable documents, the extension protocol and the panel's parsers, each
# with the shared fuzz harness and its standalone driver, which the libFuzzer generation replaces with libFuzzer's main.
foreach(_an_target Fuzz_ConsumerDocuments Fuzz_ConsumerProtocol Fuzz_ConsumerPanel)
    _an_isolated(${_an_target})
    an_libfuzzer_target(${_an_target})
endforeach()

# The processes suites, each compiling its own cases and linking the processes and Controls libraries: the shared
# helpers and the launch path; the pointwise, stretching, spatial, mask, channel, geometry, colour, PixelMath and
# photometric processes; the external tools, whose executable is also the stand-in program the product is pointed at;
# the star profilers; the workflow tools; and the combinations.
foreach(_an_suite Test_ProcessesShared Test_ProcessesPointwise Test_ProcessesStretching Test_ProcessesSpatial
                  Test_ProcessesMasks Test_ProcessesChannels Test_ProcessesGeometry Test_ProcessesColorTools
                  Test_ProcessesPixelMath Test_ProcessesExternalTools Test_ProcessesPhotometric
                  Test_ProcessesStarProfilers Test_ProcessesWorkflowTools Test_ProcessesCombinations)
    _an_isolated(${_an_suite})
endforeach()
unset(_an_suite)

# The integration workflow's suite - its model, frame import, workflow core, stages, persistence, reporting and windows.
_an_isolated(Test_ImageIntegration)

# The process framework's suite. Its extension cases start both extension hosts, and the full host loads the runtime
# backend and the style plugin.
_an_isolated(Test_ProcessFramework
    RUNS AfterNightExtensionHost AfterNightExtensionHostLite AfterNightExtensionRuntimeBackend AfterNightStylePlugin)

# The consumer measurement driver: one measured run of the product's ImageIntegration workflow over a pinned frame set,
# launched by build/scripts/tools/product_measurement.py from each side of a pair. It never ships.
_an_isolated(AfterNightWorkflowDriver)
an_application_manifest(AfterNightWorkflowDriver)

# The viewer's, the dashboard's and the persistence repositories' suites, each linking the Controls library.
foreach(_an_suite Test_ImageViewControl Test_MainDashboard Test_Persistence)
    _an_isolated(${_an_suite})
endforeach()
unset(_an_suite)

# The widgets' and the theme's suites, which create the application's style by its name, as Qt's style plugin offers it.
_an_isolated(Test_Widgets RUNS AfterNightStylePlugin)
_an_isolated(Test_ThemeSystem RUNS AfterNightStylePlugin)

# The shell core's suite: the application without a window.
_an_isolated(Test_ShellCore)

# The Observatory shell's suite: its window driven as a person drives it. Its hosted tasks and its extension pages start
# both extension hosts, and its external-tool cases point the product at the external tools' suite as their stand-in.
_an_isolated(Test_ShellObservatory
    RUNS AfterNightExtensionHost AfterNightExtensionHostLite AfterNightExtensionRuntimeBackend AfterNightStylePlugin
         Test_ProcessesExternalTools)

# The parity scenarios, run for every registered shell, and the application's suite: its start and end, compiled from
# the application's sources.
_an_isolated(Test_ShellParity)
_an_isolated(Test_AfterNightApp)

# The full host's native sources, linked against the processes and Controls libraries. It starts the bundled
# interpreter and loads the runtime backend as the host does; its units include pybind11's headers, as the host's do.
_an_isolated(Test_ExtensionHostNative RUNS AfterNightExtensionRuntimeBackend)
an_pybind11_units(Test_ExtensionHostNative)
