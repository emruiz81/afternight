# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# What the binaries load at run time, deployed beside them.
#
# A deployment target writes a manifest of a set of targets into the tree - their binaries, the run-time libraries of
# the imported targets they link ($<TARGET_RUNTIME_DLLS:...>), what each declares it loads besides (a tool it starts, an
# interpreter's library and modules, the folders it reads), the folders the dependencies' own libraries are found in,
# and on Windows whether the private RAW runtime is deployed - and runs build/scripts/tools/deploy_runtime.py over it
# once those targets are built. The tool resolves every image's imports, copies only what changed and refuses a missing
# source.
#
# A library a run puts on the binaries' path - an instrumented tree's sanitizer runtime, which the campaign runner takes
# from the toolset that built the tree - is named in the global property AN_RUNTIME_PROVIDED: no deployment copies it,
# and an import of it is no import nothing holds.
#
# Two deployments: `runtime`, of everything the tree makes, which `all` includes; and `runtime-engine`, of the engine
# loop's targets alone - the engine, its adapters, the benchmark layer, the engine's suites and fuzz targets - which the
# `<preset>-engine` build presets build, so the engine loop deploys what its suites need without building the product.
# `runtime` also carries what the product's runnable tree holds that no one target states: the Visual C++ runtime on
# Windows, Qt - by windeployqt on Windows, and on Linux its libraries and plugins with the library closure of the
# binaries that state one - and the libraries of the third-party projects the tree builds.
#
# Tests: build/scripts/tools/cmake_registry_test.py (the manifest), build/scripts/tools/deploy_runtime_test.py (the
# deployment)

include_guard(GLOBAL)

set(AN_DEPLOY_RUNTIME "${CMAKE_CURRENT_LIST_DIR}/../build/scripts/tools/deploy_runtime.py")
get_filename_component(AN_DEPLOY_RUNTIME "${AN_DEPLOY_RUNTIME}" ABSOLUTE)

# Where the toolset's redistributable Visual C++ runtime is: the developer environment's VCToolsRedistDir, which every
# configure of a Windows tree runs in.
if(WIN32 AND NOT DEFINED AN_VISUAL_CPP_REDIST)
    file(TO_CMAKE_PATH "$ENV{VCToolsRedistDir}" AN_VISUAL_CPP_REDIST)
endif()

# Declares what a target loads at run time beyond the libraries of the imported targets it links:
#   FILES, each copied by its name into the runnable tree, or into DESTINATION there, or by the name AS gives the one
#     file of the call; PROGRAMS, the same for a program a binary starts, which is deployed executable whatever the mode
#     of its installed copy;
#   TREE <folder> <path>, a folder's files copied to that path of the runnable tree, links kept as links on Linux;
#   OWN <path>, a folder of the runnable tree this deployment replaces whole, merged from every TREE into it;
#   FOLDER <path>, a folder made in the runnable tree, which may stay empty;
#   REQUIRE <path>, a file or folder that must exist for the deployment to be made;
#   CLOSURE: on Linux, the libraries the target's binary and the programs of the call need, and theirs, go into lib/;
#   CLOSURE_COPY: on Linux, the target's binary is copied into lib/ as well.
function(an_runtime_files target)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "CLOSURE;CLOSURE_COPY" "DESTINATION;AS" "FILES;PROGRAMS;TREE;OWN;FOLDER;REQUIRE")
    if(ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "an_runtime_files(${target}) was given what it does not read: ${ARG_UNPARSED_ARGUMENTS}")
    endif()
    list(LENGTH ARG_FILES files)
    list(LENGTH ARG_PROGRAMS programs)
    math(EXPR declared "${files} + ${programs}")
    if(ARG_AS AND NOT declared EQUAL 1)
        message(FATAL_ERROR "an_runtime_files(${target}) AS names one file, and the call declares ${declared}")
    endif()
    foreach(kind IN ITEMS FILES PROGRAMS)
        foreach(file IN LISTS ARG_${kind})
            get_filename_component(name "${file}" NAME)
            if(ARG_AS)
                set(name "${ARG_AS}")
            endif()
            if(ARG_DESTINATION)
                set(name "${ARG_DESTINATION}/${name}")
            endif()
            set(entry "${file}|${name}")
            if(kind STREQUAL "PROGRAMS")
                string(APPEND entry "|program")
                if(ARG_CLOSURE)
                    set_property(TARGET ${target} APPEND PROPERTY AN_RUNTIME_CLOSURE "${AN_RUNNABLE_DIRECTORY}/${name}")
                endif()
            endif()
            set_property(TARGET ${target} APPEND PROPERTY AN_RUNTIME_FILES "${entry}")
        endforeach()
    endforeach()
    list(LENGTH ARG_TREE count)
    math(EXPR odd "${count} % 2")
    if(odd)
        message(FATAL_ERROR "an_runtime_files(${target}) TREE takes a folder and its path in the runnable tree")
    endif()
    while(ARG_TREE)
        list(POP_FRONT ARG_TREE folder path)
        set_property(TARGET ${target} APPEND PROPERTY AN_RUNTIME_TREES "${folder}|${path}")
    endwhile()
    foreach(property IN ITEMS OWN FOLDER REQUIRE)
        if(ARG_${property})
            set_property(TARGET ${target} APPEND PROPERTY AN_RUNTIME_${property} ${ARG_${property}})
        endif()
    endforeach()
    if(ARG_CLOSURE)
        set_property(TARGET ${target} APPEND PROPERTY AN_RUNTIME_CLOSURE "$<TARGET_FILE:${target}>")
    endif()
    if(ARG_CLOSURE_COPY)
        set_property(TARGET ${target} APPEND PROPERTY AN_RUNTIME_CLOSURE_COPY "$<TARGET_FILE:${target}>")
    endif()
endfunction()

# Declares the launcher of a program on Linux: a script written from TEMPLATE beside it, named DESTINATION, with
# @AFTERNIGHT_PROGRAM@ read as the program's file name.
function(an_runtime_launcher target)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "TEMPLATE;DESTINATION" "")
    if(NOT ARG_TEMPLATE OR NOT ARG_DESTINATION)
        message(FATAL_ERROR "an_runtime_launcher(${target}) takes a TEMPLATE and a DESTINATION")
    endif()
    set_property(TARGET ${target} PROPERTY AN_RUNTIME_LAUNCHER
                 "${ARG_TEMPLATE}|${ARG_DESTINATION}|$<TARGET_FILE_NAME:${target}>")
endfunction()

# Declares the bundled Python runtime on a target that embeds the interpreter or starts it: its libraries and its
# interpreters beside the binaries, its standard library archive, and PythonLib - its extension modules, its
# packages with the extension SDK (python/modules) among them, its scripts - which the deployment replaces whole, so a
# package the runtime has since dropped is not kept. On Linux its Qt binding must be there: the application provisions
# the extensions' environments from it.
function(an_python_runtime target)
    if(WIN32)
        file(GLOB libraries "${AN_PYTHON_ROOT}/python3*.dll")
        set(programs "")
        foreach(name IN ITEMS python.exe python3.exe python3.14.exe bin/python.exe bin/python3.exe bin/python3.14.exe)
            if(EXISTS "${AN_PYTHON_ROOT}/${name}")
                list(APPEND programs "${AN_PYTHON_ROOT}/${name}")
            endif()
        endforeach()
        file(GLOB archives "${CMAKE_SOURCE_DIR}/python/*.zip")
        an_runtime_files(${target} FILES ${libraries} ${archives} PROGRAMS ${programs})
        an_runtime_files(${target}
            TREE "${AN_PYTHON_ROOT}/DLLs" PythonLib/DLLs
                 "${AN_PYTHON_ROOT}/Lib/site-packages" PythonLib/Lib/site-packages
                 "${AN_PYTHON_ROOT}/Scripts" PythonLib/Scripts
                 "${CMAKE_SOURCE_DIR}/python/modules" PythonLib/Lib/site-packages
            OWN  PythonLib)
    else()
        file(GLOB libraries "${AN_PYTHON_ROOT}/lib/*.so" "${AN_PYTHON_ROOT}/lib/*.so.*")
        set(programs "")
        foreach(name IN ITEMS python3.14 python3 python)
            if(EXISTS "${AN_PYTHON_ROOT}/bin/${name}")
                list(APPEND programs "${AN_PYTHON_ROOT}/bin/${name}")
            endif()
        endforeach()
        set(site PythonLib/lib/python3.14/site-packages)
        an_runtime_files(${target} FILES ${libraries} PROGRAMS ${programs})
        an_runtime_files(${target} PROGRAMS ${programs} DESTINATION PythonLib/bin)
        an_runtime_files(${target}
            TREE    "${AN_PYTHON_ROOT}/lib" PythonLib/lib
                    "${CMAKE_SOURCE_DIR}/python/modules" ${site}
            OWN     PythonLib
            REQUIRE "${AN_PYTHON_ROOT}/lib/python3.14/site-packages/PySide6"
                    "${AN_PYTHON_ROOT}/lib/python3.14/site-packages/shiboken6")
    endif()
endfunction()

# Adds targets to the engine loop: what `runtime-engine` deploys and the `<preset>-engine` build presets build.
function(an_engine_loop)
    set_property(GLOBAL APPEND PROPERTY AN_ENGINE_LOOP ${ARGN})
endfunction()

# Adds a target of a third-party project the tree builds to what `runtime` holds. On Windows its library is a binary of
# the tree, kept where it is built; on Linux the folder of the build tree it is built into, which holds it and its links
# alone, is copied into lib/, its links as links (cmake/third_party/kddockwidgets.cmake says why).
function(an_runtime_third_party)
    set_property(GLOBAL APPEND PROPERTY AN_RUNTIME_THIRD_PARTY ${ARGN})
endfunction()

function(_an_json_entries property target out)
    set(entries "")
    get_target_property(declared ${target} ${property})
    if(declared)
        foreach(entry IN LISTS declared)
            string(REPLACE "|" ";" pair "${entry}")
            list(GET pair 0 source)
            list(GET pair 1 path)
            set(program "")
            list(LENGTH pair count)
            if(count GREATER 2)
                set(program ", \"program\": true")
            endif()
            list(APPEND entries "{\"source\": \"${source}\", \"destination\": \"${path}\"${program}}")
        endforeach()
    endif()
    set(${out} "${entries}" PARENT_SCOPE)
endfunction()

function(_an_json_strings out)
    set(strings "")
    foreach(value IN LISTS ARGN)
        list(APPEND strings "\"${value}\"")
    endforeach()
    list(REMOVE_DUPLICATES strings)
    list(JOIN strings ", " strings)
    set(${out} "[${strings}]" PARENT_SCOPE)
endfunction()

# The Visual C++ runtime a Windows tree's binaries import, from the toolset's redistributable: the release runtime's
# libraries, which Windows does not provide (it provides the universal CRT). A Debug tree's binaries import the debug
# runtime, which may not be redistributed and which Visual Studio installs; the release runtime's three libraries the
# bundled Python and the release-built libraries it loads import are deployed beside them.
function(_an_visual_cpp_runtime out)
    file(GLOB redistributables LIST_DIRECTORIES true "${AN_VISUAL_CPP_REDIST}/x64/Microsoft.VC*.CRT")
    list(SORT redistributables)
    list(POP_BACK redistributables runtime)
    if(NOT runtime OR NOT IS_DIRECTORY "${runtime}")
        message(FATAL_ERROR "The toolset's redistributable Visual C++ runtime was not found under "
                            "\"${AN_VISUAL_CPP_REDIST}\" (VCToolsRedistDir); configure from the developer environment "
                            "(build\\scripts\\vsenv.cmd)")
    endif()
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        set(names vcruntime140.dll vcruntime140_1.dll msvcp140.dll)
    else()
        set(names vcruntime140.dll vcruntime140_1.dll msvcp140.dll msvcp140_1.dll msvcp140_2.dll msvcp140_atomic_wait.dll)
    endif()
    set(entries "")
    foreach(name IN LISTS names)
        list(APPEND entries "{\"source\": \"${runtime}/${name}\", \"destination\": \"${name}\"}")
    endforeach()
    set(${out} "${entries}" PARENT_SCOPE)
endfunction()

# Qt's libraries and plugins in a Linux tree: the modules the binaries and the plugins need, by name, into lib/ - Qt
# Test among them, which the suites load - every plugin of the kinds the application and the suites load into plugins/,
# and qt.conf naming both. lib/ and plugins/ are replaced whole.
function(_an_linux_qt_runtime files_out trees_out)
    set(files "")
    foreach(module IN ITEMS DBus Widgets Gui Network Egl OpenGL Sql Svg Wayland WlShell Xcb Test)
        file(GLOB libraries "${AN_QT_ROOT}/lib/libQt6${module}*.so*")
        foreach(library IN LISTS libraries)
            get_filename_component(name "${library}" NAME)
            list(APPEND files "{\"source\": \"${library}\", \"destination\": \"lib/${name}\"}")
        endforeach()
    endforeach()
    file(WRITE "${CMAKE_BINARY_DIR}/runtime/qt.conf" "[Paths]\nPlugins = plugins\nLibraries = lib\n")
    list(APPEND files "{\"source\": \"${CMAKE_BINARY_DIR}/runtime/qt.conf\", \"destination\": \"qt.conf\"}")
    set(trees "")
    foreach(kind IN ITEMS platforms imageformats iconengines sqldrivers tls platformthemes wayland-shell-integration
                          wayland-decoration-client wayland-graphics-integration-client xcbglintegrations
                          egldeviceintegrations)
        if(IS_DIRECTORY "${AN_QT_ROOT}/plugins/${kind}")
            list(APPEND trees "{\"source\": \"${AN_QT_ROOT}/plugins/${kind}\", \"destination\": \"plugins/${kind}\"}")
        endif()
    endforeach()
    set(${files_out} "${files}" PARENT_SCOPE)
    set(${trees_out} "${trees}" PARENT_SCOPE)
endfunction()

# A deployment target: `name`, which deploys the run-time files of TARGETS once they are built; with ALL, part of the
# default build; with PRODUCT, it also carries what the product's runnable tree holds that no one target states.
function(an_runtime_target name)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "ALL;PRODUCT" "" "TARGETS")
    if(WIN32)
        set(system windows)
    else()
        set(system linux)
    endif()
    set(binaries "")
    set(libraries "")
    set(files "")
    set(trees "")
    set(owned "")
    set(folders "")
    set(required "")
    set(roots "")
    set(copies "")
    set(launcher null)
    foreach(target IN LISTS ARG_TARGETS)
        get_target_property(type ${target} TYPE)
        if(type MATCHES "^(EXECUTABLE|SHARED_LIBRARY|MODULE_LIBRARY)$")
            list(APPEND binaries "\"$<TARGET_FILE:${target}>\"")
            if(WIN32)
                list(APPEND libraries "\"$<JOIN:$<TARGET_RUNTIME_DLLS:${target}>,\"$<COMMA>\">\"")
            endif()
        endif()
        _an_json_entries(AN_RUNTIME_FILES ${target} declared)
        list(APPEND files ${declared})
        _an_json_entries(AN_RUNTIME_TREES ${target} declared)
        list(APPEND trees ${declared})
        foreach(property IN ITEMS OWN FOLDER REQUIRE CLOSURE CLOSURE_COPY)
            get_target_property(values ${target} AN_RUNTIME_${property})
            if(values)
                list(APPEND property_${property} ${values})
            endif()
        endforeach()
        get_target_property(declared ${target} AN_RUNTIME_LAUNCHER)
        if(declared AND system STREQUAL "linux")
            string(REPLACE "|" ";" parts "${declared}")
            list(GET parts 0 template)
            list(GET parts 1 path)
            list(GET parts 2 program)
            set(launcher "{\"template\": \"${template}\", \"destination\": \"${path}\", \"program\": \"${program}\"}")
        endif()
    endforeach()

    set(qt null)
    if(ARG_PRODUCT)
        get_property(third_party GLOBAL PROPERTY AN_RUNTIME_THIRD_PARTY)
        foreach(target IN LISTS third_party)
            if(system STREQUAL "linux")
                list(APPEND trees "{\"source\": \"$<TARGET_FILE_DIR:${target}>\", \"destination\": \"lib\"}")
            else()
                list(APPEND binaries "\"$<TARGET_FILE:${target}>\"")
            endif()
        endforeach()
        if(WIN32)
            _an_visual_cpp_runtime(declared)
            list(APPEND files ${declared})
            list(APPEND property_FOLDER accessiblebridge)
            if(TARGET Qt6::Core)
                set(qt "{\"deploy\": \"${AN_QT_ROOT}/bin/windeployqt.exe\", \"libraries\": \"${AN_QT_ROOT}/bin\", \
\"plugins\": [\"qminimal\", \"qoffscreen\"]}")
            endif()
        elseif(TARGET Qt6::Core)
            _an_linux_qt_runtime(declared_files declared_trees)
            list(APPEND files ${declared_files})
            list(APPEND trees ${declared_trees})
            list(APPEND property_OWN lib plugins)
        endif()
    endif()

    set(closure null)
    if(system STREQUAL "linux" AND property_CLOSURE)
        _an_json_strings(roots ${property_CLOSURE})
        _an_json_strings(copies ${property_CLOSURE_COPY})
        set(closure "{\"roots\": ${roots}, \"copies\": ${copies}, \"into\": \"lib\", \"plugins\": \"plugins\", \
\"qt\": \"${AN_QT_ROOT}/lib\"}")
    endif()
    _an_json_strings(owned ${property_OWN})
    _an_json_strings(folders ${property_FOLDER})
    _an_json_strings(required ${property_REQUIRE})

    get_property(provided GLOBAL PROPERTY AN_RUNTIME_PROVIDED)
    _an_json_strings(provided ${provided})
    get_property(search GLOBAL PROPERTY AN_RUNTIME_SEARCH)
    set(folders_searched "")
    foreach(folder IN LISTS search)
        list(APPEND folders_searched "\"${folder}\"")
    endforeach()
    set(raw null)
    if(WIN32 AND AFTERNIGHT_RAWSPEED)
        set(raw "{\"triplet\": \"${AN_VCPKG_TRIPLET}\", \"private\": \"${AN_RAW_ROOT}\", \"general\": \"${AN_VCPKG_ROOT}\"}")
    endif()
    string(TOLOWER "${CMAKE_BUILD_TYPE}" configuration)
    # A declaration more than one target makes - every target that embeds the bundled Python declares its runtime - is
    # written once, where it was first made, so each folder is walked once and the order of the trees is kept.
    foreach(part binaries libraries files trees folders_searched)
        list(REMOVE_DUPLICATES ${part})
        list(JOIN ${part} ",\n  " ${part})
    endforeach()

    set(manifest "${CMAKE_BINARY_DIR}/runtime/${name}.json")
    file(GENERATE OUTPUT "${manifest}" CONTENT "{
 \"format\": 1,
 \"system\": \"${system}\",
 \"configuration\": \"${configuration}\",
 \"destination\": \"${AN_RUNNABLE_DIRECTORY}\",
 \"binaries\": [
  ${binaries}],
 \"libraries\": [
  ${libraries}],
 \"files\": [
  ${files}],
 \"trees\": [
  ${trees}],
 \"owned\": ${owned},
 \"folders\": ${folders},
 \"required\": ${required},
 \"search\": [
  ${folders_searched}],
 \"provided\": ${provided},
 \"raw\": ${raw},
 \"qt\": ${qt},
 \"closure\": ${closure},
 \"launcher\": ${launcher}
}
")
    set(all "")
    if(ARG_ALL)
        set(all ALL)
    endif()
    add_custom_target(${name} ${all}
        COMMAND "${AN_PYTHON}" "${AN_DEPLOY_RUNTIME}" --manifest "${manifest}"
        COMMENT "Deploying what the binaries of ${name} load at run time into ${AN_RUNNABLE_DIRECTORY}"
        VERBATIM)
    if(ARG_TARGETS)
        add_dependencies(${name} ${ARG_TARGETS})
    endif()
endfunction()

# The two deployments of the tree, made once every module is defined.
function(an_runtime_targets)
    get_property(made GLOBAL PROPERTY _AN_REGISTRY_MADE)
    an_runtime_target(runtime ALL PRODUCT TARGETS ${made})
    get_property(engine GLOBAL PROPERTY AN_ENGINE_LOOP)
    an_runtime_target(runtime-engine TARGETS ${engine})
endfunction()
