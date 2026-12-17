# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# KDDockWidgets, the docking framework every dockable window of the product derives from, built in the tree from the
# submodule the repository pins (kddockwidgets/), by KDAB's own CMake definition, as one more target of the tree.
#
# Its options are pinned here, so that a tree builds the library the product was written against whatever the
# submodule's defaults become: Qt 6, the Qt Widgets front end alone, shared, and none of its examples, tests,
# documentation, bindings or optional logging - spdlog is left out by name, because the library would otherwise use any
# spdlog a search happened to find.
#
# The library is compiled as its own build compiles it, with the options CMake gives a project by default, stated here
# because cmake/AfterNightFlagsInit.cmake empties those defaults for the whole tree: none of the first-party compile
# contract (cmake/AfterNightToolchain.cmake) applies to it, and its warnings are its own. Its definition asks for an older
# CMake and is read under that version's policies, under which the flag strings carry the debug information and the
# run-time checks as well.
#
# A consumer reads its headers as system headers, as every other library's (cmake/AfterNightDependencies.cmake), and
# links it as an::kddockwidgets. Its binary carries the name the product has always loaded - kddockwidgets-qt6, with
# `d` in Debug. On Windows it goes where the first-party binaries go, beside them. On Linux it is built into a folder of
# the build tree that holds it and its links alone, which the deployment copies into the runnable tree's lib/, beside
# the Qt libraries it loads: lib/ also holds the copies the deployment makes of the libraries the binaries load, and
# CMake orders the folders a link searches for the libraries a linked library needs by the files each folder holds, so
# a link that read its library from there would be written one way before the first deployment and another after it.
# Its target is in the folder `third-party`, by which the build's checks tell it from a first-party target: it has no
# registry record, and a target that links it links an external library.

include_guard(GLOBAL)

function(_an_kddockwidgets)
    if(MSVC)
        set(CMAKE_C_FLAGS "/DWIN32 /D_WINDOWS")
        set(CMAKE_CXX_FLAGS "/DWIN32 /D_WINDOWS /GR /EHsc")
        foreach(language C CXX)
            set(CMAKE_${language}_FLAGS_RELEASE "/O2 /Ob2 /DNDEBUG")
            set(CMAKE_${language}_FLAGS_DEBUG "/Zi /Ob0 /Od /RTC1")
        endforeach()
        set(CMAKE_SHARED_LINKER_FLAGS "/machine:x64")
        set(CMAKE_SHARED_LINKER_FLAGS_RELEASE "/INCREMENTAL:NO")
        set(CMAKE_SHARED_LINKER_FLAGS_DEBUG "/debug /INCREMENTAL")
    else()
        set(CMAKE_C_FLAGS "")
        set(CMAKE_CXX_FLAGS "")
        foreach(language C CXX)
            set(CMAKE_${language}_FLAGS_RELEASE "-O3 -DNDEBUG")
            set(CMAKE_${language}_FLAGS_DEBUG "-g")
        endforeach()
        set(CMAKE_SHARED_LINKER_FLAGS "")
        set(CMAKE_SHARED_LINKER_FLAGS_RELEASE "")
        set(CMAKE_SHARED_LINKER_FLAGS_DEBUG "")
    endif()

    # The options are pinned as variables of this call. Its definition declares some of them as cache entries, which
    # under the older CMake it asks for would remove a variable of the same name; the newer behaviour keeps it.
    set(CMAKE_POLICY_DEFAULT_CMP0126 NEW)
    set(KDDockWidgets_QT6 ON)
    set(KDDockWidgets_FRONTENDS qtwidgets)
    set(KDDockWidgets_STATIC OFF)
    set(KDDockWidgets_EXAMPLES OFF)
    set(KDDockWidgets_TESTS OFF)
    set(KDDockWidgets_DOCS OFF)
    set(KDDockWidgets_PYTHON_BINDINGS OFF)
    set(KDDockWidgets_DEVELOPER_MODE OFF)
    set(KDDockWidgets_WERROR OFF)
    set(KDDockWidgets_NO_SPDLOG ON)
    set(KDockWidgets_PRETTY_QTWIDGETS_HEADERS ON)

    add_subdirectory("${CMAKE_SOURCE_DIR}/kddockwidgets" "${CMAKE_BINARY_DIR}/third_party/kddockwidgets" EXCLUDE_FROM_ALL)
endfunction()

_an_kddockwidgets()

# A consumer includes its headers by the paths of its source tree, which its definition publishes for a build that
# holds it (`kddockwidgets/qtwidgets/views/View.h`); its installed tree keeps every one of them under the same path. The
# one header it writes as it configures, its version, its definition leaves in its build directory, where an install
# would take it to kddockwidgets/; it is put under that name here, where the About dialog reads the version from it.
set(_an_kddw_include "${CMAKE_BINARY_DIR}/third_party/kddockwidgets-include")
get_target_property(_an_kddw_binary kddockwidgets BINARY_DIR)
configure_file("${_an_kddw_binary}/kddockwidgets_version.h" "${_an_kddw_include}/kddockwidgets/kddockwidgets_version.h"
               COPYONLY)
target_include_directories(kddockwidgets INTERFACE "$<BUILD_INTERFACE:${_an_kddw_include}>")
unset(_an_kddw_include)
unset(_an_kddw_binary)

set(_an_kddw_output "${AN_RUNNABLE_DIRECTORY}")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(_an_kddw_output "${CMAKE_BINARY_DIR}/third_party/lib")
endif()
# Its own definition gives a single-configuration tree the major version as a suffix; the name the product loads has
# none in Release and `d` in Debug.
set_target_properties(kddockwidgets PROPERTIES
    FOLDER third-party
    SYSTEM ON
    RELEASE_POSTFIX ""
    DEBUG_POSTFIX d
    RUNTIME_OUTPUT_DIRECTORY "${AN_RUNNABLE_DIRECTORY}"
    LIBRARY_OUTPUT_DIRECTORY "${_an_kddw_output}"
    PDB_OUTPUT_DIRECTORY "${AN_RUNNABLE_DIRECTORY}"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Its run path reaches the Qt libraries beside it, as its installed copy's does.
    set_target_properties(kddockwidgets PROPERTIES BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "$ORIGIN/../lib")
endif()
unset(_an_kddw_output)

add_library(an::kddockwidgets ALIAS kddockwidgets)
# Its library is deployed with the product: on Windows a binary of the tree, kept where it is built; on Linux its
# folder, copied into lib/.
an_runtime_third_party(kddockwidgets)
