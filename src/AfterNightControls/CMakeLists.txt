# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNightControls: the reusable Qt layer - the engine bridge of session/, the theme, the controls every process
# window is built of, the application services and coordinators the shells and the processes reach through the
# interfaces of controls/IAppContext.h, and the reusable components, widgets and dialogs.
#
# It is built on the consumer runtime and the engine: every unit under its directory, the session bridge among them,
# includes the engine's published headers, and its registry record gives it the class `engine`. It links the extension
# protocol, the docking framework every dockable window derives from, oneTBB, and what it compresses and signs with:
# Zstandard, libsodium and zlib. The power-management library a dialog reads is named by that unit's own pragma.
#
# Its include roots, in the order a unit searches them: the published surfaces of the runtime, the engine and the
# platform library, the module's own directory - from which every header of it is written ("theme/AnDesignTokens.h")
# - and Verdigris's headers.

an_library(AfterNightControls
    GLOB            .
    PRIVATE_INCLUDE ../AfterNightConsumerRuntime/include ../AfterNightEngine/include ../AfterNightPlatform/include
                    . ../../3rdparty/src
    DEFINES         AFTERNIGHTCONTROLS_EXPORTS
    LINK            an::kddockwidgets an::tbb an::zstd an::sodium an::zlib
                    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Svg Qt6::Sql Qt6::Network Qt6::Concurrent
    INSTALL_RPATH   "$ORIGIN" "$ORIGIN/lib")

# The library's icons and data files, compiled in.
an_qt_resources(AfterNightControls AfterNight.qrc)

# Every unit, the resource compiler's among them, is compiled through the precompiled header.
an_precompiled_header(AfterNightControls stdafx.hpp)

# The floor the engine's published inline code is compiled for, and its contraction policy, for the reasons the engine
# states them.
an_vector_floor(AfterNightControls)
an_no_contraction(AfterNightControls)

# UTF-8 sources and a truthful __cplusplus under both Windows compilers; C4251 silenced under the Microsoft compiler.
if(WIN32)
    target_compile_options(AfterNightControls PRIVATE /Zc:__cplusplus /utf-8)
endif()
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(AfterNightControls PRIVATE /wd4251)
endif()

# The bundled Python runtime, which the extension services provision the extensions' environments from and start.
an_python_runtime(AfterNightControls)
