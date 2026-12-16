# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNightConsumerRuntime: what a consumer of the engine owns - the engine session (the one engine context, which
# admits every operation), the operation scope, the image asset under read and write leases with its revision, and the
# consumer's memory allowances.
#
# It links the engine and the platform library and nothing else: no Qt, no Python, no product library, so the
# command-line tool and the extension runtime backend stand on it as the application does. Its published headers are
# written <AfterNightConsumerRuntime/Name.h>; its private headers sit beside the units that include them.

an_library(AfterNightConsumerRuntime
    GLOB           include src
    PUBLIC_INCLUDE include
    DEFINES        AFTERNIGHTCONSUMERRUNTIME_EXPORTS
    INSTALL_RPATH  "$ORIGIN")

# The engine's contraction policy, for the reason the engine states it: the runtime compiles the engine's public
# headers, and nothing here may round in a different place than the engine does.
an_no_contraction(AfterNightConsumerRuntime)

# UTF-8 sources and a truthful __cplusplus under the Microsoft compiler, which needs telling, and C4251 silenced: a
# class with a dll-interface holding a member without one.
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(AfterNightConsumerRuntime PRIVATE /utf-8 /Zc:__cplusplus /wd4251)
endif()

# Hidden visibility, so what AFTERNIGHTCONSUMERRUNTIME_API marks is all the library exports of its own.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_options(AfterNightConsumerRuntime PRIVATE -fvisibility=hidden)
    target_link_options(AfterNightConsumerRuntime PRIVATE "LINKER:-z,noexecstack")
endif()
