# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNightShellObservatory: the application's shell, drawn in the Observatory style - its window of places and tasks,
# its chrome, its pages, its projects and its workspaces - which the application registers through its descriptor.
#
# It is built on the shell core, the processes and Controls libraries, the consumer runtime and the engine, and its
# registry record gives it the class `engine`. The application links it, and no extension host does.
#
# Its include roots, in the order a unit searches them: the published surfaces of the runtime, the engine and the
# platform library, the module's own directory, the shell core's, the processes', Controls', the extension protocol's
# and Verdigris's headers.

an_library(AfterNightShellObservatory
    GLOB            .
    PRIVATE_INCLUDE ../AfterNightConsumerRuntime/include ../AfterNightEngine/include ../AfterNightPlatform/include
                    . ../AfterNightShellCore ../AfterNightProcesses ../AfterNightControls ../AfterNightExtensionProtocol
                    ../../3rdparty/src
    DEFINES         AFTERNIGHTSHELLOBSERVATORY_EXPORTS
    LINK            an::kddockwidgets an::tbb
                    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Svg Qt6::Sql Qt6::Network Qt6::Concurrent
    INSTALL_RPATH   "$ORIGIN" "$ORIGIN/lib")

an_precompiled_header(AfterNightShellObservatory stdafx.hpp)

an_vector_floor(AfterNightShellObservatory)
an_no_contraction(AfterNightShellObservatory)

# UTF-8 sources and a truthful __cplusplus under both Windows compilers; C4251 silenced under the Microsoft compiler.
if(WIN32)
    target_compile_options(AfterNightShellObservatory PRIVATE /Zc:__cplusplus /utf-8)
endif()
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(AfterNightShellObservatory PRIVATE /wd4251)
endif()
