# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNightShellCore: the application without a window - what every shell needs and none owns: the contract a shell
# implements and the choice of one, the application's stores and services, its views, actions, commands, readout and
# projects.
#
# It is built on the processes and Controls libraries, the consumer runtime and the engine, whose published headers the
# libraries below it name, and its registry record gives it the class `engine`. The application links it, and no
# extension host does.
#
# Its include roots, in the order a unit searches them: the published surfaces of the runtime, the engine and the
# platform library, the module's own directory, the processes' and Controls', and Verdigris's headers.

an_library(AfterNightShellCore
    GLOB            .
    PRIVATE_INCLUDE ../AfterNightConsumerRuntime/include ../AfterNightEngine/include ../AfterNightPlatform/include
                    . ../AfterNightProcesses ../AfterNightControls ../../3rdparty/src
    DEFINES         AFTERNIGHTSHELLCORE_EXPORTS
    LINK            an::kddockwidgets an::tbb
                    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Svg Qt6::Sql Qt6::Network Qt6::Concurrent
    INSTALL_RPATH   "$ORIGIN" "$ORIGIN/lib")

an_precompiled_header(AfterNightShellCore stdafx.hpp)

an_vector_floor(AfterNightShellCore)
an_no_contraction(AfterNightShellCore)

# UTF-8 sources and a truthful __cplusplus under both Windows compilers; C4251 silenced under the Microsoft compiler.
if(WIN32)
    target_compile_options(AfterNightShellCore PRIVATE /Zc:__cplusplus /utf-8)
endif()
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(AfterNightShellCore PRIVATE /wd4251)
endif()
