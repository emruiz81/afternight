# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNightEnginePythonAdapter: the engine's optional Python seam.
#
# The engine links no Python runtime, and a consumer that wants one acquires the adapter explicitly: the adapter links
# the engine's published surface and the Python runtime, the engine links neither the adapter nor Python, and nothing
# links the adapter but its own suite. It is made in every tree whether or not the runtime is present, because the
# absent case is an ordinary outcome the adapter reports: AFTERNIGHT_PYTHON=OFF builds it without the runtime, and it
# then reports itself absent and refuses every call by name. check_build_graph.py fails the graph when either property
# stops holding, and check_installer_payload.py the packagers when the adapter would reach a payload.
#
# Three include roots and no fourth: its own published and private headers, and the engine's published surface - never
# the engine's private root, which an adapter outside the engine's binary would be linking against without the engine
# exporting it.

set(_an_defines AFTERNIGHTENGINEPYTHONADAPTER_EXPORTS)
set(_an_python "")
if(AFTERNIGHT_PYTHON)
    list(APPEND _an_defines AFTERNIGHT_HAS_PYTHON)
    set(_an_python an::python)
endif()

an_library(AfterNightEnginePythonAdapter
    GLOB            include src
    PUBLIC_INCLUDE  include
    PRIVATE_INCLUDE src
    DEFINES         ${_an_defines}
    LINK            ${_an_python}
    INSTALL_RPATH   "$ORIGIN")
unset(_an_defines)

# The engine's contraction policy, for the reason the engine states it: the adapter compiles the engine's public
# headers, and nothing here may round in a different place than the engine does.
an_no_contraction(AfterNightEnginePythonAdapter)
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(AfterNightEnginePythonAdapter PRIVATE /utf-8 /Zc:__cplusplus)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_options(AfterNightEnginePythonAdapter PRIVATE -fvisibility=hidden)
endif()

# What the interpreter loads besides its library, which the imported target declares: the standard library, and the
# extension modules a script imports. Its suite starts the interpreter with the deployed PythonLib as its home.
if(_an_python)
    if(WIN32)
        an_runtime_files(AfterNightEnginePythonAdapter
            FILES "${CMAKE_SOURCE_DIR}/python/python314.zip"
            TREE  "${AN_PYTHON_ROOT}/DLLs" PythonLib/DLLs)
    else()
        an_runtime_files(AfterNightEnginePythonAdapter
            FILES "${AN_PYTHON_ROOT}/lib/libpython3.14.so.1.0"
            TREE  "${AN_PYTHON_ROOT}/lib/python3.14" PythonLib/lib/python3.14)
    endif()
endif()
unset(_an_python)

an_engine_loop(AfterNightEnginePythonAdapter)
