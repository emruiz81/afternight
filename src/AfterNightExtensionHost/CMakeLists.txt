# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNightExtensionHost: the isolated-process extension host for a `runtime` extension, which the application starts
# and supervises by its heartbeat. It opens no engine session: it loads the runtime backend by name - never links it -
# and borrows the session the backend owns through the backend's session capsule, a header of the backend it includes
# (INCLUDE_ONLY), once its interpreter starts; the host's native windows and views run in that session.
#
# It links the processes and Controls libraries, the consumer runtime, the engine, the platform library, the protocol,
# the docking framework and the interpreter, and its registry record gives it the class `engine`. Its include roots, in
# the order a unit searches them: the published surfaces of the runtime, the engine and the platform library, the
# processes', Controls', the protocol's, its own directory, Verdigris's headers, then the backend's.

an_executable(AfterNightExtensionHost
    GLOB            .
    PRIVATE_INCLUDE ../AfterNightConsumerRuntime/include ../AfterNightEngine/include ../AfterNightPlatform/include
                    ../AfterNightProcesses ../AfterNightControls ../AfterNightExtensionProtocol . ../../3rdparty/src
    INCLUDE_ONLY    AfterNightExtensionRuntimeBackend
    LINK            an::kddockwidgets an::tbb an::python
                    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Svg Qt6::Sql Qt6::Network Qt6::Concurrent
    INSTALL_RPATH   "$ORIGIN" "$ORIGIN/lib")

an_application_manifest(AfterNightExtensionHost)
an_vector_floor(AfterNightExtensionHost)
an_no_contraction(AfterNightExtensionHost)
an_pybind11_units(AfterNightExtensionHost)

# UTF-8 sources and a truthful __cplusplus under both Windows compilers; under the Microsoft compiler C4251 silenced and
# objects past the default section limit, which pybind11's embedding takes it to. Its main thread's stack is 4 MiB.
if(WIN32)
    target_compile_options(AfterNightExtensionHost PRIVATE /Zc:__cplusplus /utf-8)
    target_link_options(AfterNightExtensionHost PRIVATE /STACK:4194304)
endif()
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(AfterNightExtensionHost PRIVATE /wd4251 /bigobj)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_options(AfterNightExtensionHost PRIVATE -fPIC)
    target_link_options(AfterNightExtensionHost PRIVATE "LINKER:-z,noexecstack")
endif()

# The bundled Python runtime, which the host embeds.
an_python_runtime(AfterNightExtensionHost)
