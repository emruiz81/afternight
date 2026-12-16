# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNightStylePlugin: the Qt style plugin that wraps Controls' AnProxyStyle and design tokens, so that
# QStyleFactory::create("afternight") finds the product's style in any process that loads Qt's plugins - the application
# and the extension hosts alike. Qt looks for it in the styles/ folder beside the binaries.
#
# It reaches the engine only through Controls, whose class it holds, and includes Controls' headers by Controls' own
# root and none of the engine's, the runtime's or the platform library's. Controls' headers name the docking framework,
# whose headers it reads; on Windows it calls nothing of it, and links Controls alone.

set(_an_docking LINK an::kddockwidgets an::tbb)
if(WIN32)
    set(_an_docking INCLUDE_ONLY kddockwidgets)
endif()

an_library(AfterNightStylePlugin
    GLOB            .
    PRIVATE_INCLUDE ../AfterNightControls . ../../3rdparty/src
    LINK            Qt6::Core Qt6::Gui Qt6::Widgets
    ${_an_docking}
    INSTALL_RPATH   "$ORIGIN/lib")
unset(_an_docking)

# Qt finds a style plugin in the styles/ folder of the runnable tree.
set_target_properties(AfterNightStylePlugin PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${AN_RUNNABLE_DIRECTORY}/styles"
    LIBRARY_OUTPUT_DIRECTORY "${AN_RUNNABLE_DIRECTORY}/styles"
    PDB_OUTPUT_DIRECTORY "${AN_RUNNABLE_DIRECTORY}/styles")

an_vector_floor(AfterNightStylePlugin)

# UTF-8 sources and a truthful __cplusplus under both Windows compilers; C4251 silenced under the Microsoft compiler.
if(WIN32)
    target_compile_options(AfterNightStylePlugin PRIVATE /Zc:__cplusplus /utf-8)
endif()
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(AfterNightStylePlugin PRIVATE /wd4251)
endif()

# Hidden visibility: a plugin exports its entry points alone.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_options(AfterNightStylePlugin PRIVATE -fvisibility=hidden)
endif()
