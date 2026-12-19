# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNightPlatform: the process services the application owns rather than an engine - the logger with its LOG_*
# macros, the logging configuration, the Crashpad crash handler - and the few text, path and memory helpers the product
# still needs.
#
# It is a shared library so that the logger and the crash handler exist once per process, whichever module logs. It
# links neither the engine nor Qt, so the command-line tool and the runtime backend can load it, and the Lite host and
# the protocol library never do. spdlog and fmt are header-only here, so Crashpad's client is its only link input.

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Crashpad's client is linked whole, as the engine that carried the handler before linked it, and whole it
    # references zlib, which resolves to the same static vcpkg archive the engine takes.
    set(_an_crashpad
        "$<LINK_LIBRARY:WHOLE_ARCHIVE,an::crashpad_client,an::crashpad_util,an::crashpad_base,an::crashpad_client_common>"
        an::zlib)
else()
    set(_an_crashpad an::crashpad_client an::crashpad_util an::crashpad_base an::crashpad_client_common)
endif()

# One root: the published headers, written <AfterNightPlatform/Name.h>. The implementation includes nothing of its
# own by another path.
an_library(AfterNightPlatform
    GLOB           include src
    PUBLIC_INCLUDE include
    DEFINES        AFTERNIGHTPLATFORM_EXPORTS
    LINK           an::vcpkg_headers ${_an_crashpad})
unset(_an_crashpad)

# The published Logging.h includes spdlog and fmt, which are header-only, so every target that includes it - every one
# that links this library - needs their headers: they are passed on.
target_link_libraries(AfterNightPlatform INTERFACE an::vcpkg_headers)

# UTF-8 sources and a truthful __cplusplus under both Windows compilers. C4251, a class with a dll-interface holding a
# member without one, is a Microsoft compiler warning the shared libraries here silence; clang-cl never raises it.
if(WIN32)
    target_compile_options(AfterNightPlatform PRIVATE /utf-8 /Zc:__cplusplus)
endif()
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(AfterNightPlatform PRIVATE /wd4251)
endif()

# Crashpad's client is four static libraries vcpkg builds without the address sanitizer, and the Microsoft compiler's
# library refuses to link containers its units annotate with ones they do not: in that compiler's instrumented tree this
# library's are left unannotated.
an_unannotated_containers(AfterNightPlatform)

# Hidden visibility, so what AFTERNIGHTPLATFORM_API marks is all the library exports of its own.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_options(AfterNightPlatform PRIVATE -fvisibility=hidden)
    target_link_options(AfterNightPlatform PRIVATE "LINKER:-z,noexecstack" "LINKER:--no-warn-execstack")
endif()

# Crashpad's handler, which the crash handler starts as a process of its own to write a dump of this one. On Linux the
# libraries the library and the handler need go into lib/.
an_runtime_files(AfterNightPlatform PROGRAMS "${AN_CRASHPAD_HANDLER}" CLOSURE)
# The handler is vcpkg's release build in both configurations, and imports the release zlib, which a Debug tree's
# binaries do not: that tree carries it beside the debug one.
if(WIN32 AND CMAKE_BUILD_TYPE STREQUAL "Debug")
    an_runtime_files(AfterNightPlatform FILES "${AN_VCPKG_ROOT}/bin/z.dll")
endif()
