# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNightProcesses: every user-facing process - each one's control, parameters and UI builder - the launcher and
# registration of the built-in processes, and the Image Integration workflow with its report.
#
# It is built on Controls, the consumer runtime and the engine: every unit under its directory includes the engine's
# published headers, and its registry record gives it the class `engine`. It links what Controls links of the extension
# protocol and the docking framework, oneTBB, and what the workflow compresses and signs with: Zstandard and libsodium.
#
# Its include roots, in the order a unit searches them: the published surfaces of the runtime, the engine and the
# platform library, the module's own directory, then Controls' - so a header of both written "app/<Name>.h" is the
# processes' own - and Verdigris's headers.

an_library(AfterNightProcesses
    GLOB            .
    PRIVATE_INCLUDE ../AfterNightConsumerRuntime/include ../AfterNightEngine/include ../AfterNightPlatform/include
                    . ../AfterNightControls ../../3rdparty/src
    DEFINES         AFTERNIGHTPROCESSES_EXPORTS
    LINK            an::kddockwidgets an::tbb an::zstd an::sodium
                    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Svg Qt6::Sql Qt6::Network Qt6::Concurrent
    INSTALL_RPATH   "$ORIGIN" "$ORIGIN/lib")

# The integration report's style and scripts, compiled in.
an_qt_resources(AfterNightProcesses processes/ImageIntegration/reporting/assets/Report.qrc)

an_precompiled_header(AfterNightProcesses stdafx.hpp)

an_vector_floor(AfterNightProcesses)
an_no_contraction(AfterNightProcesses)

# UTF-8 sources, a truthful __cplusplus and objects past the default section limit under both Windows compilers; C4251
# silenced under the Microsoft compiler.
if(WIN32)
    target_compile_options(AfterNightProcesses PRIVATE /Zc:__cplusplus /utf-8 /bigobj)
endif()
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(AfterNightProcesses PRIVATE /wd4251)
endif()
