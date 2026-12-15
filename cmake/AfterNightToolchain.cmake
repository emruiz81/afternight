# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# The compile contract: every option a first-party target is compiled and linked with, per toolchain and
# configuration, stated rather than inherited.
#
# cmake/AfterNightFlagsInit.cmake empties CMake's own flag strings, so what a target is given is what this module and
# the target's own definition say. The contract is the one the Premake build of record states - its definitions and
# the defaults its generators add without being asked (MSBuild's /diagnostics:column, /Gd, /fp:precise, _WINDLL, the
# Microsoft compiler's /FC /Gm- /Zc:forScope /Zc:inline /Zc:wchar_t, the manifest's settings and /SUBSYSTEM on a DLL) -
# because a flag lost or gained changes rounding, layout or inlining in ways no suite may cover. A difference from
# that build is either repaired here or intended, and an intended one says why where it is made.
#
# Three toolchains: clang-cl, which ships on Windows; the Microsoft compiler, kept buildable beside it; and Clang on
# Linux. AN_TOOLCHAIN names the one a tree is configured with.

include_guard(GLOBAL)

if(MSVC AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    set(AN_TOOLCHAIN "clang-cl")
elseif(MSVC AND CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    set(AN_TOOLCHAIN "msvc")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    set(AN_TOOLCHAIN "clang")
else()
    message(FATAL_ERROR "The build is made with clang-cl or the Microsoft compiler on Windows and with Clang on Linux; "
                        "this tree is configured with ${CMAKE_CXX_COMPILER_ID} on ${CMAKE_SYSTEM_NAME}. Configure it "
                        "through a preset (CMakePresets.json).")
endif()
# Kept in the cache too, where the build's tools read what a tree was configured with.
set(AN_TOOLCHAIN "${AN_TOOLCHAIN}" CACHE INTERNAL "The toolchain the tree is configured with")

if(NOT CMAKE_BUILD_TYPE STREQUAL "Release" AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    message(FATAL_ERROR "A tree is configured for Release or Debug, one per tree, and this one names "
                        "\"${CMAKE_BUILD_TYPE}\". Configure it through a preset (CMakePresets.json).")
endif()

# The runtime library and where debug information goes. Release embeds it in the objects (/Z7), so no compile shares a
# program database and a compiler cache can keep the objects; the linker still writes one. The Microsoft compiler's
# Debug keeps Edit and Continue (/ZI). clang-cl has none and embeds it in Debug too, as its Premake tree does.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
if(AN_TOOLCHAIN STREQUAL "msvc")
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<CONFIG:Debug>,EditAndContinue,Embedded>")
else()
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "Embedded")
endif()

# The run-time checks of a Debug build (/RTC1): the Microsoft compiler's, as MSBuild gives it them; clang-cl is given
# none, as its Visual Studio toolset gives it none.
if(AN_TOOLCHAIN STREQUAL "msvc")
    set(CMAKE_MSVC_RUNTIME_CHECKS "$<$<CONFIG:Debug>:StackFrameErrorCheck;UninitializedVariable>")
else()
    set(CMAKE_MSVC_RUNTIME_CHECKS "")
endif()

# The build uses no C++ modules. Scanning every C++20 unit for them would add a step per unit and a module map to
# every compile.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# an_contract: what every first-party target is compiled and linked with.
add_library(an_contract INTERFACE)

if(WIN32)
    target_compile_options(an_contract INTERFACE
        /W3 /diagnostics:column /GS /Gd /fp:precise /EHsc
        $<$<CONFIG:Release>:/O2 /Oi /GF /Gy>
        $<$<CONFIG:Debug>:/Od /JMC>)
    target_compile_definitions(an_contract INTERFACE
        WIN64 WIN32 _UNICODE UNICODE
        $<$<CONFIG:Release>:NDEBUG>
        $<$<CONFIG:Debug>:_DEBUG DEBUG>
        $<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,SHARED_LIBRARY>:_WINDLL>)
    # A binary's manifest is written by the linker and embedded by CMake's own link step (cmake -E vs_link_*), which
    # merges a target's manifest files into it as MSBuild does; asking the linker to embed it as well would leave that
    # step nothing to merge. Its settings are MSBuild's.
    target_link_options(an_contract INTERFACE
        /DYNAMICBASE /NXCOMPAT
        "/MANIFESTUAC:level='asInvoker' uiAccess='false'"
        $<$<CONFIG:Release>:/INCREMENTAL:NO /OPT:REF /OPT:ICF>
        $<$<CONFIG:Debug>:/INCREMENTAL>
        $<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,SHARED_LIBRARY>:/SUBSYSTEM:WINDOWS>)
    if(AN_TOOLCHAIN STREQUAL "msvc")
        # What MSBuild hands the Microsoft compiler and its linker by default.
        target_compile_options(an_contract INTERFACE
            /FC /Gm- /Zc:forScope /Zc:inline /Zc:wchar_t /external:W0)
        target_link_options(an_contract INTERFACE /DEBUG /TLBID:1)
    else()
        # clang-cl. The target is the one the Visual Studio toolset names. /fp:precise is -ffp-model=precise under
        # clang-cl, which contracts a multiply and an add wherever /arch:AVX2 makes the fused instruction available,
        # where the Microsoft compiler never does; contraction is written where it is meant and nowhere else. A
        # precompiled header is built without instantiating templates into it: with Microsoft's <future> in one, the
        # exception metadata of std::future_error is emitted without its copy constructor, and an abandoned promise's
        # exception frees its message twice.
        target_compile_options(an_contract INTERFACE
            --target=amd64-pc-windows-msvc
            /clang:-ffp-contract=off -Wno-overriding-option
            -fno-pch-instantiate-templates)
        target_link_options(an_contract INTERFACE /DEBUG:FULL)
    endif()
else()
    target_compile_options(an_contract INTERFACE
        -m64
        $<$<CONFIG:Release>:-O3 -g>
        $<$<CONFIG:Debug>:-g>)
    target_compile_definitions(an_contract INTERFACE
        linux __linux__
        $<$<CONFIG:Release>:NDEBUG>
        $<$<CONFIG:Debug>:_DEBUG DEBUG>)
    target_link_options(an_contract INTERFACE -m64)
endif()

# Applies the contract to one first-party target: C++20 and C17 without extensions, warnings as errors (a linker's
# warnings are not), and the options above.
function(an_apply_contract target)
    set_target_properties(${target} PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
        C_STANDARD 17
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS OFF
        COMPILE_WARNING_AS_ERROR ON)
    target_link_libraries(${target} PRIVATE an_contract)
endfunction()
