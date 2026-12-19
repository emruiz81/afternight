# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNightExtensionProtocol: the protocol an extension host and the application speak - its messages, their framing
# and the shared buffers images cross in - shared by the application, both extension hosts and the tests.
#
# It is the licensing boundary (docs/dev/EXTENSION_HOST_MODES_AND_LICENSING.md): it links Qt's core and network modules
# and nothing of AfterNight's, so the Lite host, which links it alone, carries no engine, no Controls, no processes and
# no docking framework. check_build_graph.py fails the graph when that stops holding.
#
# One root, the module's own directory, which a target that names the protocol's headers states itself, and Verdigris's
# headers. It formats with fmt, header-only from vcpkg's tree.

an_library(AfterNightExtensionProtocol
    GLOB            .
    PRIVATE_INCLUDE . ../../3rdparty/src
    DEFINES         AFTERNIGHTEXTENSIONPROTOCOL_EXPORTS
    LINK            an::vcpkg_headers Qt6::Core Qt6::Network
    INSTALL_RPATH   "$ORIGIN/lib")

# UTF-8 sources and a truthful __cplusplus under both Windows compilers; C4251 silenced under the Microsoft compiler.
if(WIN32)
    target_compile_options(AfterNightExtensionProtocol PRIVATE /Zc:__cplusplus /utf-8)
endif()
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(AfterNightExtensionProtocol PRIVATE /wd4251)
endif()

# On Linux the library is deployed into lib/ as well, its one run path, with the libraries it needs.
an_runtime_files(AfterNightExtensionProtocol CLOSURE CLOSURE_COPY)
