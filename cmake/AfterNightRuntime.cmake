# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# What the binaries load at run time, deployed beside them.
#
# A deployment target writes a manifest of a set of targets into the tree - their binaries, the run-time libraries of
# the imported targets they link ($<TARGET_RUNTIME_DLLS:...>), what each declares it loads besides (a tool it starts, an
# interpreter's library and modules), the folders the dependencies' own libraries are found in, and on Windows whether
# the private RAW runtime is deployed - and runs build/scripts/tools/deploy_runtime.py over it once those targets are
# built. The tool resolves every image's imports, copies only what changed and refuses a missing source.
#
# Two deployments: `runtime`, of everything the tree makes, which `all` includes; and `runtime-engine`, of the engine
# loop's targets alone - the engine, its adapters, the benchmark layer, the engine's suites and fuzz targets - which the
# `<preset>-engine` build presets build, so the engine loop deploys what its suites need without building the product.

include_guard(GLOBAL)

set(AN_DEPLOY_RUNTIME "${CMAKE_CURRENT_LIST_DIR}/../build/scripts/tools/deploy_runtime.py")
get_filename_component(AN_DEPLOY_RUNTIME "${AN_DEPLOY_RUNTIME}" ABSOLUTE)

# Declares what a target loads at run time beyond the libraries of the imported targets it links: FILES, each copied
# by its name into the runnable tree, or into DESTINATION there; PROGRAMS, the same for a program a binary starts,
# which is deployed executable whatever the mode of its installed copy; and TREE <folder> <path>, a folder mirrored to
# that path of the runnable tree.
function(an_runtime_files target)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "DESTINATION" "FILES;PROGRAMS;TREE")
    if(ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "an_runtime_files(${target}) was given what it does not read: ${ARG_UNPARSED_ARGUMENTS}")
    endif()
    foreach(kind IN ITEMS FILES PROGRAMS)
        foreach(file IN LISTS ARG_${kind})
            get_filename_component(name "${file}" NAME)
            if(ARG_DESTINATION)
                set(name "${ARG_DESTINATION}/${name}")
            endif()
            set(entry "${file}|${name}")
            if(kind STREQUAL "PROGRAMS")
                string(APPEND entry "|program")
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
endfunction()

# Adds targets to the engine loop: what `runtime-engine` deploys and the `<preset>-engine` build presets build.
function(an_engine_loop)
    set_property(GLOBAL APPEND PROPERTY AN_ENGINE_LOOP ${ARGN})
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

# A deployment target: `name`, which deploys the run-time files of TARGETS once they are built; with ALL, part of the
# default build.
function(an_runtime_target name)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "ALL" "" "TARGETS")
    set(binaries "")
    set(libraries "")
    set(files "")
    set(trees "")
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
    endforeach()
    get_property(search GLOBAL PROPERTY AN_RUNTIME_SEARCH)
    set(folders "")
    foreach(folder IN LISTS search)
        list(APPEND folders "\"${folder}\"")
    endforeach()
    if(WIN32)
        set(system windows)
    else()
        set(system linux)
    endif()
    set(raw null)
    if(WIN32 AND AFTERNIGHT_RAWSPEED)
        set(raw "{\"triplet\": \"${AN_VCPKG_TRIPLET}\"}")
    endif()
    string(TOLOWER "${CMAKE_BUILD_TYPE}" configuration)
    foreach(part binaries libraries files trees folders)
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
 \"search\": [
  ${folders}],
 \"raw\": ${raw}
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
    an_runtime_target(runtime ALL TARGETS ${made})
    get_property(engine GLOBAL PROPERTY AN_ENGINE_LOOP)
    an_runtime_target(runtime-engine TARGETS ${engine})
endfunction()
