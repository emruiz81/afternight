# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNight's CMake build.
#
# Configured, built and tested through the presets of CMakePresets.json, one tree per preset under
# build/cmake/<preset>, with Ninja; from a plain Windows shell, prefixed with build\scripts\vsenv.cmd. The target
# registry (build/scripts/tools/consumer_targets.txt) states every target and cmake/AfterNightRegistry.cmake makes
# each from its record; cmake/AfterNightToolchain.cmake states the compile contract; cmake/AfterNightOutputs.cmake
# places the binaries in the runnable tree, bin/<tag>/<configuration>; cmake/AfterNightDependencies.cmake finds every
# external library. A module's own definition lives beside its sources, in src/<Module>/CMakeLists.txt.
#
# The Premake build (build/premake) is the build of record while this one is completed beside it. The two never share
# a file: this one writes build/cmake/<preset> and bin/<toolchain>-cmake/<configuration> only, and a target added to
# the registry is defined in both.

cmake_minimum_required(VERSION 4.3)

# The File API query, before anything else, so that every configure of every tree writes the reply the build's checks
# read: the targets and their direct links, the cache, the files the configure read and the toolchains.
file(WRITE "${CMAKE_BINARY_DIR}/.cmake/api/v1/query/client-afternight/query.json"
     "{\"requests\": [{\"kind\": \"codemodel\", \"version\": 2}, {\"kind\": \"cache\", \"version\": 2}, "
     "{\"kind\": \"cmakeFiles\", \"version\": 1}, {\"kind\": \"toolchains\", \"version\": 1}]}\n")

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
if(NOT AFTERNIGHT_SANITIZE STREQUAL "" OR AFTERNIGHT_FUZZ)
    message(FATAL_ERROR "AFTERNIGHT_SANITIZE and AFTERNIGHT_FUZZ ask for an instrumented tree, which this build does "
                        "not make yet; the Premake generation makes one (set either for 01-create_project_files)")
endif()
include(AfterNightToolchain)
include(AfterNightOutputs)
include(AfterNightDependencies)

# The modules, in link order.
add_subdirectory(src/AfterNightPlatform)

# Every active record is made, but for those named here, which no CMake definition makes yet.
an_registry_verify(PENDING
    AfterNightEngine
    AfterNightEnginePythonAdapter
    AfterNightExtensionProtocol
    AfterNightExtensionHostLite
    AfterNightConsumerRuntime
    Test_ConsumerFaults
    Test_ConsumerRuntime
    Test_AfterNightCLI
    AfterNightCLI
    AfterNightControls
    AfterNightProcesses
    AfterNightShellCore
    AfterNightShellObservatory
    AfterNightApp
    AfterNightStylePlugin
    AfterNightExtensionHost
    AfterNightExtensionRuntimeBackend
    Test_AfterNightApp
    Test_ShellObservatory
    Test_ShellParity
    Test_ExtensionHostNative
    Test_ExtensionRuntimeBackend
    AfterNightWorkflowDriver
    Test_ImageIntegration
    Test_ImageProcessControl
    Test_ImageRTPreviewControl
    Test_ImageViewControl
    Test_MainDashboard
    Test_MaskDrawing
    Test_Persistence
    Test_ProcessFramework
    Test_ThemeSystem
    Test_Widgets
    Test_SystemInformationPanel
    Test_ControlsSession
    Test_ControlsServices
    Test_ControlsViewer
    Test_ControlsProcessFramework
    Test_ControlsHistory
    Test_ControlsFiles
    Test_ControlsAstrometry
    Test_ControlsStatistics
    Test_ControlsSequences
    Test_ControlsExtensionSeam
    Test_ControlsDialogs
    Test_ControlsDocking
    Test_ShellCore
    Test_ProcessesShared
    Test_ProcessesPointwise
    Test_ProcessesStretching
    Test_ProcessesSpatial
    Test_ProcessesMasks
    Test_ProcessesChannels
    Test_ProcessesGeometry
    Test_ProcessesColorTools
    Test_ProcessesPixelMath
    Test_ProcessesExternalTools
    Test_ProcessesPhotometric
    Test_ProcessesStarProfilers
    Test_ProcessesWorkflowTools
    Test_ProcessesCombinations
    Test_ControlsSeams
    Test_Platform
    Test_FixtureNeutral
    Test_FixtureEngine
    Fuzz_ConsumerDocuments
    Fuzz_ConsumerProtocol
    Fuzz_ConsumerPanel
    Fuzz_EngineCodec
    Fuzz_EngineConversion
    Fuzz_EngineDescriptor
    Fuzz_EngineMetadata
    Fuzz_EnginePixelMath
    Fuzz_EngineSequence
    Test_EngineAstrometry
    Test_EngineCalibration
    Test_EngineColor
    Test_EngineConsumerProbes
    Test_EngineCore
    Test_EngineFaults
    Test_EngineFixtureBridge
    Test_EngineImage
    Test_EngineImageOps
    Test_EngineInterop
    Test_EngineKernels
    Test_EngineLibraryParity
    Test_EnginePublicHeaders
    Test_EnginePythonAdapter
    Test_EngineRegistration
    Test_EngineRuntime
    Test_EngineStacking
    Test_EngineStars
    EngineBenchCommon
    Test_EngineBenchCommon
    AfterNightEngineBench
)
