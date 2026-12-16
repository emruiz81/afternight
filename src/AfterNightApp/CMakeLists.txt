# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNightApp: the executable, AfterNight - the composition that owns the process's one engine session, registers
# the shells it links, chooses one and starts it, and ends the application in its order. Everything else lives in the
# libraries it links; its own sources are named one by one, its entry point, its start and its single-instance guard,
# and on Windows the resource script that gives the program its icon.
#
# It is built on the Observatory shell, the shell core, the processes and Controls libraries, the consumer runtime and
# the engine, and its registry record gives it the class `engine`. Its include roots, in the order a unit searches them:
# the published surfaces of the runtime, the engine and the platform library, its own directory, the processes' and
# Controls' with their app/ folders, the shell core's, the Observatory's, the extension protocol's and Verdigris's
# headers.

set(_an_sources
    main.cpp
    app/ApplicationMain.h app/ApplicationMain.cpp
    app/ApplicationStart.h app/ApplicationStart.cpp
    app/SingleInstance.h app/SingleInstance.cpp)
if(WIN32)
    list(APPEND _an_sources AfterNightAppResources.rc)
endif()

an_executable(AfterNightApp WINDOWED
    SOURCES         ${_an_sources}
    PRIVATE_INCLUDE ../AfterNightConsumerRuntime/include ../AfterNightEngine/include ../AfterNightPlatform/include
                    . ../AfterNightProcesses ../AfterNightProcesses/app ../AfterNightControls ../AfterNightControls/app
                    ../AfterNightShellCore ../AfterNightShellObservatory ../AfterNightExtensionProtocol
                    ../../3rdparty/src
    LINK            an::kddockwidgets an::tbb
                    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Svg Qt6::Sql Qt6::Network Qt6::Concurrent
    INSTALL_RPATH   "$ORIGIN" "$ORIGIN/lib")
unset(_an_sources)

an_application_manifest(AfterNightApp)
an_vector_floor(AfterNightApp)
an_no_contraction(AfterNightApp)

# UTF-8 sources and a truthful __cplusplus under both Windows compilers; C4251 silenced under the Microsoft compiler.
if(WIN32)
    target_compile_options(AfterNightApp PRIVATE /Zc:__cplusplus /utf-8)
    # Qt's entry-point library, which its package links into a windowed program, defines both WinMain and wWinMain.
    # Microsoft's linker starts a Unicode program at wWinMain; lld-link, handed both, takes WinMain. The Unicode entry
    # is stated, so both linkers start the application at the same place. Its main thread's stack is 4 MiB.
    target_link_options(AfterNightApp PRIVATE /ENTRY:wWinMainCRTStartup /STACK:4194304)
endif()
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(AfterNightApp PRIVATE /wd4251)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_options(AfterNightApp PRIVATE -fPIC)
    target_link_options(AfterNightApp PRIVATE "LINKER:-z,noexecstack")
endif()
