# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# Every external library the build links, as an imported target, found where the dependency steps install it.
#
# This is the only place a dependency's location or a library's file name is written: a target links an imported
# target (an::<name>) and never a path. The roots are the trees the install scripts fill - vcpkg's installed tree for
# the preset's triplet, the OpenFITS and OpenXISF install trees, the repository's Qt and the bundled Python - so moving
# a dependency to another root changes this file alone.
#
# A library's headers are system include directories of its imported target (/external:I, -imsvc, -isystem), so a
# warning inside another project's header is not this repository's to fix and fails no build.

include_guard(GLOBAL)

if(NOT DEFINED AN_VCPKG_TRIPLET OR AN_VCPKG_TRIPLET STREQUAL "")
    message(FATAL_ERROR "AN_VCPKG_TRIPLET names the vcpkg triplet whose installed tree the build links; configure "
                        "through a preset (CMakePresets.json), which names it")
endif()
set(AN_VCPKG_ROOT "${CMAKE_SOURCE_DIR}/vcpkg/installed/${AN_VCPKG_TRIPLET}")
if(NOT IS_DIRECTORY "${AN_VCPKG_ROOT}/include")
    message(FATAL_ERROR "${AN_VCPKG_ROOT} holds no installed tree; install the dependencies first")
endif()

# The repository's Qt, by the version the Premake definitions name, and the bundled Python.
file(STRINGS "${CMAKE_SOURCE_DIR}/build/premake/afternight-common.lua" _an_qt_version
     REGEX "^AfterNightCommon\\.QT_VERSION = \"[0-9.]+\"")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" AN_QT_VERSION "${_an_qt_version}")
unset(_an_qt_version)
set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${CMAKE_SOURCE_DIR}/build/premake/afternight-common.lua")
if(WIN32)
    set(AN_QT_ROOT "${CMAKE_SOURCE_DIR}/Qt6/${AN_QT_VERSION}/msvc2022_64")
    set(AN_OPENFITS_ROOT "${CMAKE_SOURCE_DIR}/openfits/build-msvc-install")
    set(AN_OPENXISF_ROOT "${CMAKE_SOURCE_DIR}/openxisf/build-msvc-install")
    set(AN_PYTHON_ROOT "${CMAKE_SOURCE_DIR}/python/python/tools_msvc")
else()
    set(AN_QT_ROOT "${CMAKE_SOURCE_DIR}/Qt6/${AN_QT_VERSION}/gcc_64")
    set(AN_OPENFITS_ROOT "${CMAKE_SOURCE_DIR}/openfits/build-clang-install")
    set(AN_OPENXISF_ROOT "${CMAKE_SOURCE_DIR}/openxisf/build-clang-install")
    set(AN_PYTHON_ROOT "${CMAKE_SOURCE_DIR}/python/python/tools_linux")
endif()

# One static or import library of vcpkg's tree as an imported target, by its file's base name: on Windows
# <name>.lib under lib/ and debug/lib/, on Linux lib<name>.a under the same.
function(_an_vcpkg_library target name)
    if(WIN32)
        set(release "${AN_VCPKG_ROOT}/lib/${name}.lib")
        set(debug "${AN_VCPKG_ROOT}/debug/lib/${name}.lib")
    else()
        set(release "${AN_VCPKG_ROOT}/lib/lib${name}.a")
        set(debug "${AN_VCPKG_ROOT}/debug/lib/lib${name}.a")
    endif()
    if(CMAKE_BUILD_TYPE STREQUAL "Debug" AND EXISTS "${debug}")
        set(location "${debug}")
    else()
        set(location "${release}")
    endif()
    if(NOT EXISTS "${location}")
        message(FATAL_ERROR "${location} does not exist; the dependency steps install ${name} there")
    endif()
    add_library(${target} STATIC IMPORTED GLOBAL)
    set_target_properties(${target} PROPERTIES IMPORTED_LOCATION "${location}")
    target_include_directories(${target} SYSTEM INTERFACE "${AN_VCPKG_ROOT}/include")
endfunction()

# vcpkg's header-only libraries, spdlog and fmt among them: the installed tree's include directory.
add_library(an::vcpkg_headers INTERFACE IMPORTED GLOBAL)
target_include_directories(an::vcpkg_headers SYSTEM INTERFACE "${AN_VCPKG_ROOT}/include")

# Crashpad's client: four static libraries, linked in this order. On Linux its headers live under include/crashpad as
# well, and its client references zlib, which resolves to vcpkg's static archive.
_an_vcpkg_library(an::crashpad_client vcpkg_crashpad_client)
_an_vcpkg_library(an::crashpad_util vcpkg_crashpad_util)
_an_vcpkg_library(an::crashpad_base vcpkg_crashpad_base)
_an_vcpkg_library(an::crashpad_client_common vcpkg_crashpad_client_common)
if(NOT WIN32)
    _an_vcpkg_library(an::zlib z)
    foreach(_an_part client util base client_common)
        target_include_directories(an::crashpad_${_an_part} SYSTEM INTERFACE "${AN_VCPKG_ROOT}/include/crashpad")
    endforeach()
    unset(_an_part)
endif()
