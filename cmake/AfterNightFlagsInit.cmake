# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# CMake's default flag strings, replaced before the project's languages are enabled.
#
# Named by CMAKE_USER_MAKE_RULES_OVERRIDE in every preset, so CMake reads it after its compiler and platform files and
# before it caches the flag strings they chose. Those defaults are not the build's: on Windows they add /DWIN32
# /D_WINDOWS /GR /EHsc, /Ob2, /RTC1 in Debug and /machine:x64 to every link, and on Linux -O3 -DNDEBUG, each of which
# a target would carry without anyone having written it. Here every string is emptied, and
# cmake/AfterNightToolchain.cmake states the whole contract, option by option, on the targets that take it.
#
# What a link names by default on Windows is stated here, because CMake appends it to every link line: the system
# import libraries every Windows binary of the product has always linked, in that order.

foreach(_an_language C CXX)
    set(CMAKE_${_an_language}_FLAGS_INIT "")
    foreach(_an_configuration DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
        set(CMAKE_${_an_language}_FLAGS_${_an_configuration}_INIT "")
    endforeach()
    if(CMAKE_HOST_WIN32)
        set(CMAKE_${_an_language}_STANDARD_LIBRARIES_INIT
            "kernel32.lib user32.lib gdi32.lib winspool.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib odbc32.lib odbccp32.lib")
    else()
        set(CMAKE_${_an_language}_STANDARD_LIBRARIES_INIT "")
    endif()
endforeach()

foreach(_an_kind EXE SHARED MODULE STATIC)
    set(CMAKE_${_an_kind}_LINKER_FLAGS_INIT "")
    foreach(_an_configuration DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
        set(CMAKE_${_an_kind}_LINKER_FLAGS_${_an_configuration}_INIT "")
    endforeach()
endforeach()

unset(_an_language)
unset(_an_configuration)
unset(_an_kind)
