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
# warnings are not), and the options above; in an instrumented tree, the instrumentation too
# (cmake/AfterNightSanitizers.cmake).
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
    an_apply_instrumentation(${target})
endfunction()

# The instruction-set floor the engine's side is built for, AVX2: the engine, the units that compile its public
# headers' inline code, and the benchmark layer whose oracles judge it. The product's libraries are not raised.
function(an_vector_floor target)
    if(WIN32)
        target_compile_options(${target} PRIVATE /arch:AVX2)
    else()
        target_compile_options(${target} PRIVATE -mavx2)
    endif()
endfunction()

# No fused multiply-add the source does not write, on Linux: a vector kernel and the scalar reference it is judged
# against must round in the same places, and Clang contracts within a statement by default. clang-cl's is in the
# contract above; the Microsoft compiler never contracts under /fp:precise.
function(an_no_contraction target)
    if(NOT WIN32)
        target_compile_options(${target} PRIVATE -ffp-contract=off)
    endif()
endfunction()

# The completion of the floor in the units the vector library compiles once per packaged instruction set. /arch:AVX2
# implies AES and PCLMUL under the Microsoft compiler and not under Clang, and the library's AVX2 target sits on a
# baseline that requires them; -mavx2 implies none of the rest. Each file asserts the target it ended up with, so a lost
# flag is a compile error rather than a narrower binary. Nothing above the floor is named on a command line: the
# AVX-512 bodies are per-target functions the library emits inside the same object.
function(an_isa_completion target)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "FILES")
    if(AN_TOOLCHAIN STREQUAL "clang-cl")
        set(options -maes -mpclmul)
    elseif(AN_TOOLCHAIN STREQUAL "clang")
        set(options -mfma -mf16c -mbmi -mbmi2 -mlzcnt -mmovbe -maes -mpclmul)
    else()
        return()
    endif()
    foreach(file IN LISTS ARG_FILES)
        get_filename_component(path "${file}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
        if(NOT EXISTS "${path}")
            message(FATAL_ERROR "an_isa_completion(${target}) names ${file}, which does not exist")
        endif()
        set_property(SOURCE "${path}" DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" APPEND PROPERTY COMPILE_OPTIONS
                     ${options})
    endforeach()
endfunction()

# Link-time code generation, in Release: the Microsoft compiler's whole-program optimization, or clang-cl's ThinLTO,
# whose bitcode objects lld-link optimizes without being asked. Linux links without it, and so does an instrumented
# tree: the Microsoft compiler's address sanitizer is incompatible with it.
function(an_link_time_optimization target)
    if(NOT CMAKE_BUILD_TYPE STREQUAL "Release" OR NOT AN_INSTRUMENTATION STREQUAL "none")
        return()
    endif()
    if(AN_TOOLCHAIN STREQUAL "msvc")
        target_compile_options(${target} PRIVATE /GL)
        target_link_options(${target} PRIVATE /LTCG)
    elseif(AN_TOOLCHAIN STREQUAL "clang-cl")
        target_compile_options(${target} PRIVATE -flto=thin)
    endif()
endfunction()

# A target whose units include pybind11's headers. pybind11's argument vector asserts with offsetof that the members of
# its union begin with their tag, on a type that holds a std::vector; a Debug build's checked containers make that type
# non-standard-layout, and clang-cl reports offsetof on one (-Winvalid-offsetof, fatal under warnings as errors) where
# the Microsoft compiler does not, and the assertion itself holds. The warning is turned off in clang-cl's Debug alone,
# so a Release build, whose containers are plain, keeps the check.
function(an_pybind11_units target)
    if(AN_TOOLCHAIN STREQUAL "clang-cl")
        target_compile_options(${target} PRIVATE $<$<CONFIG:Debug>:-Wno-invalid-offsetof>)
    endif()
endfunction()

# A library's precompiled header: every unit of the target is compiled through <header>, the unit the resource compiler
# generates among them. CMake builds it from a unit of its own and forces a wrapper of its own (cmake_pch.hxx), which
# includes the header and nothing else, into every unit; under clang-cl it is built without instantiating templates into
# it (the contract above). The engine's side has none: check_build_graph.py refuses one there.
function(an_precompiled_header target header)
    target_precompile_headers(${target} PRIVATE "${header}")
endfunction()

# A Qt resource collection compiled into a target: Qt's resource compiler writes one unit for <collection>, named after
# it (qrc_<name>.cpp, its registration function the collection's name), with its files stored uncompressed, so the
# program reads an icon or a catalogue in place rather than inflating it. The unit is compiled as the target's others
# are, through its precompiled header too: Qt's function marks it to be left out of one, and CMake leaves out a unit
# whose mark is there at all, whatever its value, so the mark is taken away.
function(an_qt_resources target collection)
    qt6_add_resources(generated "${collection}" OPTIONS -no-compress)
    set_property(SOURCE ${generated} PROPERTY SKIP_PRECOMPILE_HEADERS)
    target_sources(${target} PRIVATE ${generated})
endfunction()

# The application manifest a program carries on Windows, merged into the one it embeds: it declares the process
# long-path aware, so a path past the old 260-character limit reaches the file system wherever Windows has long paths
# turned on.
function(an_application_manifest target)
    if(WIN32)
        target_sources(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/AfterNightPlatform/resources/AfterNight.manifest")
    endif()
endfunction()
