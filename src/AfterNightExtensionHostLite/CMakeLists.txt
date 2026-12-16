# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNightExtensionHostLite: the extension host for a `protocol` or `rpc` extension, which speaks the extension
# protocol and embeds the interpreter, and nothing else.
#
# It is the licensing boundary (docs/dev/EXTENSION_HOST_MODES_AND_LICENSING.md): it links the protocol library, Qt's
# core and network modules and the bundled Python alone - never the engine, Controls, the processes, the docking
# framework or the platform library, nor any header of theirs. check_build_graph.py fails the graph when its closure
# reaches any of them. Its include roots are the protocol's directory and the interpreter's headers.

an_executable(AfterNightExtensionHostLite
    GLOB            .
    PRIVATE_INCLUDE ../AfterNightExtensionProtocol
    LINK            an::python Qt6::Core Qt6::Network
    INSTALL_RPATH   "$ORIGIN" "$ORIGIN/lib")

an_application_manifest(AfterNightExtensionHostLite)

# UTF-8 sources and a truthful __cplusplus under both Windows compilers.
if(WIN32)
    target_compile_options(AfterNightExtensionHostLite PRIVATE /Zc:__cplusplus /utf-8)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_options(AfterNightExtensionHostLite PRIVATE -fPIC)
endif()

# The bundled Python runtime, which the host embeds.
an_python_runtime(AfterNightExtensionHostLite)
