# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# The installers and the user guide they carry: the targets `installers` and `user-guide`, which `all` leaves out.
#
# Both packagers copy the tree's deployed runnable directory and subtract a list of patterns, so the target first proves
# what they would carry - build/scripts/tools/check_installer_payload.py over the packagers, the target registry and
# the package profile, and render_installer_artwork.py --check over the wizard's pictures - and then makes them: on
# Windows Inno Setup's compiler over installer/win_installer.iss twice, the installer for one account and, with
# /DADMIN, the one for every account; on Linux installer/linux_packager.sh, the AppImage. The packages are written
# into installer/, beside the scripts.
#
# Neither packager states the product's version or the tree it packages: both are handed them here. The version is the
# project's, which the root definition reads from kProductVersion, the one place the application states it, so the
# window, the log, the crash reports and the package that installs them cannot name different releases; the tree is
# this one's runnable directory, bin/<tag>/release. The AppImage is made by the appimagetool
# build/scripts/tools/bootstrap.py --tools downloads and checks, at the version build/versions.json pins, with the
# runtime the bootstrap keeps beside it at the release pinned there, never one appimagetool downloads.
#
# Only a Release tree that carries no instrumentation ships: in any other tree the target says so and fails. Without
# Inno Setup at the minimum build/versions.json names, the target says what to install and fails, so a configure never
# depends on a packager. With AFTERNIGHT_REQUIRE_DOCS, a release's switch, a missing user guide stops both packagers
# where a developer's package would leave it out.
#
# `user-guide` builds the user guide into docs/user-guide/site, where both installers take it from, by
# build/scripts/tools/build_user_guide.py - MkDocs, strictly, in the guide's own environment of hashed requirements.
#
# Tests: build/scripts/tools/cmake_registry_test.py (the targets' commands), build/scripts/tools/
# check_installer_payload_test.py (what the packagers carry, and the version they are handed)

include_guard(GLOBAL)

option(AFTERNIGHT_REQUIRE_DOCS "The installers refuse to be made without the user guide's site, as a release's are" OFF)

get_filename_component(AN_INSTALLER_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/../installer" ABSOLUTE)
if(NOT DEFINED AN_TOOLS_DIRECTORY)
    get_filename_component(AN_TOOLS_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/../build/scripts/tools" ABSOLUTE)
endif()

# Inno Setup's compiler, where its installer registered it, and the version it registered; and the oldest the installer
# script compiles with.
function(_an_inno_setup compiler_out version_out minimum_out)
    file(READ "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../build/versions.json" versions)
    string(JSON minimum ERROR_VARIABLE error GET "${versions}" innosetup minimum)
    if(error)
        message(FATAL_ERROR "build/versions.json names no Inno Setup minimum: ${error}")
    endif()
    set(key "SOFTWARE/Microsoft/Windows/CurrentVersion/Uninstall/Inno Setup 6_is1")
    set(version "")
    set(hints "")
    if(CMAKE_HOST_WIN32)
        foreach(root IN ITEMS HKLM HKCU)
            foreach(view IN ITEMS 32 64)
                cmake_host_system_information(RESULT location QUERY WINDOWS_REGISTRY "${root}/${key}"
                                              VALUE InstallLocation VIEW ${view} ERROR_VARIABLE error)
                if(location AND NOT error)
                    list(APPEND hints "${location}")
                    cmake_host_system_information(RESULT version QUERY WINDOWS_REGISTRY "${root}/${key}"
                                                  VALUE DisplayVersion VIEW ${view} ERROR_VARIABLE error)
                    break()
                endif()
            endforeach()
            if(hints)
                break()
            endif()
        endforeach()
    endif()
    if(NOT DEFINED AN_ISCC)
        find_program(AN_ISCC NAMES ISCC HINTS ${hints} "$ENV{ProgramFiles\(x86\)}/Inno Setup 6"
                     DOC "Inno Setup's compiler, which makes the Windows installers")
    endif()
    set(${compiler_out} "${AN_ISCC}" PARENT_SCOPE)
    set(${version_out} "${version}" PARENT_SCOPE)
    set(${minimum_out} "${minimum}" PARENT_SCOPE)
endfunction()

# The `installers` and `user-guide` targets. Called once, after the runtime targets.
function(an_packaging_targets)
    add_custom_target(user-guide
        COMMAND "${AN_PYTHON}" "${AN_TOOLS_DIRECTORY}/build_user_guide.py"
        WORKING_DIRECTORY "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/.."
        COMMENT "Building the user guide into docs/user-guide/site"
        USES_TERMINAL
        VERBATIM)

    set(checks
        COMMAND "${AN_PYTHON}" "${AN_TOOLS_DIRECTORY}/check_installer_payload.py"
        COMMAND "${AN_PYTHON}" "${AN_TOOLS_DIRECTORY}/render_installer_artwork.py" --check)
    set(refusal "")
    if(NOT CMAKE_BUILD_TYPE STREQUAL "Release"
       OR (DEFINED AN_INSTRUMENTATION AND NOT AN_INSTRUMENTATION STREQUAL "none"))
        set(refusal "The installers package a Release tree that carries no instrumentation: build them from "
                    "clang-cl-release or linux-release (cmake --workflow --preset <preset>-installers).")
    endif()

    set(packagers "")
    if(refusal)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows")
        _an_inno_setup(compiler version minimum)
        if(NOT compiler)
            set(refusal "Inno Setup ${minimum} or later is not installed, so no Windows installer can be made; "
                        "python build/scripts/tools/bootstrap.py --tools reports what it finds.")
        elseif(version AND version VERSION_LESS minimum)
            set(refusal "Inno Setup ${version} (${compiler}) is older than ${minimum}, the oldest the installer "
                        "script compiles with.")
        else()
            set(defines "/DMyAppVersion=${PROJECT_VERSION}" "/DBinTree=${AN_RUNNABLE_TAG}")
            if(AFTERNIGHT_REQUIRE_DOCS)
                list(APPEND defines /DREQUIRE_DOCS)
            endif()
            set(script "${AN_INSTALLER_DIRECTORY}/win_installer.iss")
            set(packagers
                COMMAND "${compiler}" ${defines} "${script}"
                COMMAND "${compiler}" ${defines} /DADMIN "${script}")
        endif()
    else()
        set(environment "APP_VERSION=${PROJECT_VERSION}" "BIN_TREE=${AN_RUNNABLE_TAG}"
                        "APPIMAGE_TOOL=${AN_INSTALLER_DIRECTORY}/appimagetool-x86_64.AppImage"
                        "APPIMAGE_RUNTIME=${AN_INSTALLER_DIRECTORY}/appimage-runtime-x86_64")
        if(AFTERNIGHT_REQUIRE_DOCS)
            list(APPEND environment REQUIRE_DOCS_SITE=1)
        endif()
        set(packagers
            COMMAND "${CMAKE_COMMAND}" -E env ${environment} bash "${AN_INSTALLER_DIRECTORY}/linux_packager.sh")
    endif()

    if(refusal)
        list(JOIN refusal "" refusal)
        add_custom_target(installers
            COMMAND "${CMAKE_COMMAND}" -E echo "${refusal}"
            COMMAND "${CMAKE_COMMAND}" -E false
            VERBATIM)
    else()
        add_custom_target(installers ${checks} ${packagers}
            WORKING_DIRECTORY "${AN_INSTALLER_DIRECTORY}"
            COMMENT "Making the installers of version ${PROJECT_VERSION} from ${AN_RUNNABLE_TAG}"
            USES_TERMINAL
            VERBATIM)
    endif()
    add_dependencies(installers runtime)
endfunction()
