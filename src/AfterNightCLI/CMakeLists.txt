# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNightCLI: the command-line tool - one image read, stretched by the display presentation and written with an
# explicit output intent, every step an admitted operation scope.
#
# It links the consumer runtime, the engine and the platform library and nothing else, Qt-free and Python-free, so it
# runs where neither is installed. Its include roots are the three libraries' published surfaces.

an_executable(AfterNightCLI
    GLOB          .
    INSTALL_RPATH "$ORIGIN")

an_application_manifest(AfterNightCLI)

# The engine's contraction policy: the tool compiles the engine's public headers.
an_no_contraction(AfterNightCLI)

# UTF-8 sources and a truthful __cplusplus under the Microsoft compiler, which needs telling, and C4251 silenced.
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(AfterNightCLI PRIVATE /utf-8 /Zc:__cplusplus /wd4251)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(AfterNightCLI PRIVATE "LINKER:-z,noexecstack")
endif()
