# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNightExtensionRuntimeBackend: the module the full extension host loads by name for a `runtime` extension - the
# five C exports the host finds it by, and the embedded `_afternight_runtime` Python module and the engine session the
# two share. The host never links it: it loads the module at run time (LoadLibrary, dlopen) by its fixed name,
# an_extension_runtime_backend, which its registry record states, and borrows the session it owns through the session
# capsule, a header of this directory the host includes (its INCLUDE_ONLY).
#
# It links the consumer runtime, the engine, the platform library and the interpreter its host owns, and no Qt and no
# product library. Its include roots, in the order a unit searches them: its own directory, published for the host's
# headers, then the published surfaces of the runtime, the engine and the platform library; pybind11's headers come
# with vcpkg's tree and the interpreter's with the bundled Python.

an_library(AfterNightExtensionRuntimeBackend
    GLOB           .
    PUBLIC_INCLUDE .
    LINK           an::python
    INSTALL_RPATH  "$ORIGIN")

an_vector_floor(AfterNightExtensionRuntimeBackend)
an_no_contraction(AfterNightExtensionRuntimeBackend)
an_pybind11_units(AfterNightExtensionRuntimeBackend)

# UTF-8 sources and a truthful __cplusplus under the Microsoft compiler, which needs telling, and C4251 silenced.
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(AfterNightExtensionRuntimeBackend PRIVATE /Zc:__cplusplus /utf-8 /wd4251)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Hidden visibility, so its five exports are all it exports.
    target_compile_options(AfterNightExtensionRuntimeBackend PRIVATE -fvisibility=hidden)
    target_link_options(AfterNightExtensionRuntimeBackend PRIVATE "LINKER:-z,noexecstack")
    # A module the host loads by name meets an unresolved symbol only when it is loaded, so the link refuses one: a
    # symbol a library it links does not export fails here rather than in the host. An instrumented tree leaves its
    # runtime's symbols to the program that loads the module, as every instrumented shared library does, so there the
    # refusal would refuse the instrumentation itself.
    if(AFTERNIGHT_SANITIZE STREQUAL "" AND NOT AFTERNIGHT_FUZZ)
        target_link_options(AfterNightExtensionRuntimeBackend PRIVATE "LINKER:-z,defs")
    endif()
endif()
