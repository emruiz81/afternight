# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# The instrumented trees: a sanitizer's, which AFTERNIGHT_SANITIZE asks for (address or thread), and the libFuzzer
# generation, which AFTERNIGHT_FUZZ asks for. Each is a preset of its own - msvc-asan, linux-asan, linux-tsan,
# linux-fuzz - with its own build tree and its own runnable tree, so an instrumented object, library or binary never
# shares a path with an ordinary build's and nothing is renamed to keep them apart.
#
# A sanitizer run has to be reproducible as a whole - which targets were instrumented, with what - and an
# uninstrumented binary passes one silently, printing exactly what a clean instrumented run prints. So the
# instrumentation is the tree's, not a flag typed into a shell: every first-party target the tree makes is
# instrumented - the engine, its adapters, the benchmark layer and the suites that link them, the product's libraries,
# programs and suites alike - because a sanitizer sees only the code it compiled, and an instrumented suite in front of
# an ordinary library covers none of that library. A target its definition leaves out says why there
# (an_uninstrumented). The libraries vcpkg builds and the docking framework the tree builds are third-party code and are
# not instrumented. The configure records the tree's instrumentation beside its binaries (.engine-instrumentation),
# which the campaign runners (build/scripts/tools/run_sanitizer_campaign.py, run_fuzz_campaign.py) and the deployment
# check read; the runners also refuse a binary that carries none.
#
#   address  The address sanitizer, and on Clang the undefined-behaviour sanitizer with it; the Microsoft compiler has
#            no undefined-behaviour sanitizer, so that half of the matrix is Linux's. On Windows the instrumented tree
#            is the Microsoft compiler's (msvc-asan), although clang-cl ships: it is the build the sanitizer matrix's
#            Windows rows were proved with, and the campaign runner finds its runtime in that compiler's toolset.
#            clang-cl's would be a second Windows sanitizer runtime to keep, for source Linux's Clang already reads with
#            its own sanitizers, so a clang-cl tree refuses it.
#   thread   ThreadSanitizer, a Clang arrangement: Linux alone. It proves a happens-before edge by watching the code
#            that makes it, and the engine's edges are made inside oneTBB, so the tree finds a oneTBB instrumented with
#            it (AN_TSAN_ONETBB_DIR, which build/scripts/tools/bootstrap.py --tsan-onetbb fills) and the campaign
#            runner puts it first on the library path. Without it every edge the scheduler makes is invisible and the
#            rows report the library's synchronisation rather than the engine's, so the configure refuses a tree
#            without it.
#   fuzzer   The libFuzzer generation, Linux alone: coverage counters with the address and undefined-behaviour
#            sanitizers in every library and suite (fuzzer-no-link: the counters without libFuzzer's main), so a fuzz
#            target - which alone links libFuzzer and takes its main, the standalone driver left out - is guided by the
#            code it hands an input to and not only by its own. A target in front of an uninstrumented library mutates
#            blind and keeps a corpus of one byte.
#
# The options the registry module refuses (an_registry_check_options) are refused before this module is read; here, the
# address sanitizer in a clang-cl tree, and a thread tree without its instrumented oneTBB.
#
# Tests: build/scripts/tools/cmake_registry_test.py

include_guard(GLOBAL)

# The tree's instrumentation, by one name: none, address, thread or fuzzer. Kept in the cache too, where the build's
# tools read what a tree was configured with.
if(AFTERNIGHT_FUZZ)
    set(AN_INSTRUMENTATION "fuzzer")
elseif(NOT "${AFTERNIGHT_SANITIZE}" STREQUAL "")
    set(AN_INSTRUMENTATION "${AFTERNIGHT_SANITIZE}")
else()
    set(AN_INSTRUMENTATION "none")
endif()
set(AN_INSTRUMENTATION "${AN_INSTRUMENTATION}" CACHE INTERNAL "The instrumentation the tree is configured with")

if(AN_INSTRUMENTATION STREQUAL "address" AND AN_TOOLCHAIN STREQUAL "clang-cl")
    message(FATAL_ERROR "AFTERNIGHT_SANITIZE=address asks for the Windows address sanitizer, which is the Microsoft "
                        "compiler's: configure the msvc-asan preset. A clang-cl tree would carry a second sanitizer "
                        "runtime, which the campaign runner does not look for.")
endif()

# The standalone fuzz driver, which supplies a fuzz target's main where libFuzzer does not.
get_filename_component(AN_FUZZ_DRIVER "${CMAKE_CURRENT_LIST_DIR}/../src/AfterNightTests/FuzzEngine/FuzzDriver.cpp"
                       ABSOLUTE)

# an_instrumentation: what every instrumented first-party target is compiled and linked with.
add_library(an_instrumentation INTERFACE)
if(AN_INSTRUMENTATION STREQUAL "address" AND AN_TOOLCHAIN STREQUAL "msvc")
    # The instrumentation adds sections to every object, and a unit of the process framework's suite passes the number
    # the default object format holds, which a larger one lifts and changes nothing else of.
    target_compile_options(an_instrumentation INTERFACE /fsanitize=address /bigobj)
    # Incremental linking and Edit and Continue are both incompatible with the sanitizer; Release links without the one
    # and embeds its debug information already. The librarian takes no link option, so a static library is given none.
    target_link_options(an_instrumentation INTERFACE /INCREMENTAL:NO)
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "Embedded")
    # Every instrumented binary imports the sanitizer's runtime, which the toolset carries beside its compiler and the
    # campaign runner puts on the binaries' path from there: the deployment leaves it to the run.
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        set_property(GLOBAL APPEND PROPERTY AN_RUNTIME_PROVIDED clang_rt.asan_dbg_dynamic-x86_64.dll)
    else()
        set_property(GLOBAL APPEND PROPERTY AN_RUNTIME_PROVIDED clang_rt.asan_dynamic-x86_64.dll)
    endif()
elseif(AN_INSTRUMENTATION STREQUAL "address")
    # -fno-sanitize=vptr: the undefined-behaviour sanitizer's virtual-pointer check needs run-time type information from
    # every library in the process, which the external ones the engine links do not all carry. -Wno-pass-failed: the
    # instrumentation keeps the vectorization hints of the geometry resampler from being honoured, and under warnings as
    # errors a code-generation note would fail the build rather than a correctness signal.
    target_compile_options(an_instrumentation INTERFACE
        -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize=vptr -Wno-pass-failed)
    target_link_options(an_instrumentation INTERFACE -fsanitize=address,undefined)
elseif(AN_INSTRUMENTATION STREQUAL "thread")
    target_compile_options(an_instrumentation INTERFACE -fsanitize=thread -fno-omit-frame-pointer -Wno-pass-failed)
    target_link_options(an_instrumentation INTERFACE -fsanitize=thread)
elseif(AN_INSTRUMENTATION STREQUAL "fuzzer")
    target_compile_options(an_instrumentation INTERFACE
        -fsanitize=fuzzer-no-link,address,undefined -fno-omit-frame-pointer -fno-sanitize=vptr -Wno-pass-failed)
    target_link_options(an_instrumentation INTERFACE -fsanitize=address,undefined)
endif()

# The oneTBB a thread tree's rows load in place of the distribution's: the same version, its implementation
# instrumented, so the headers the engine is compiled against are the ones production compiles.
if(AN_INSTRUMENTATION STREQUAL "thread")
    set(AN_TSAN_ONETBB_DIR "" CACHE PATH
        "The directory holding the oneTBB instrumented with ThreadSanitizer, which a thread tree's rows load")
    set(_an_tbb "${AN_TSAN_ONETBB_DIR}/libtbb.so.12")
    if(AN_TSAN_ONETBB_DIR STREQUAL "" OR NOT EXISTS "${_an_tbb}")
        message(FATAL_ERROR "A ThreadSanitizer tree needs oneTBB instrumented with it, and AN_TSAN_ONETBB_DIR "
                            "(\"${AN_TSAN_ONETBB_DIR}\") holds no libtbb.so.12: build it with "
                            "build/scripts/tools/bootstrap.py --tsan-onetbb, which writes build/tsan-onetbb, the "
                            "directory the linux-tsan preset names")
    endif()
    file(STRINGS "${_an_tbb}" _an_hooks REGEX "__tsan_" LIMIT_COUNT 1)
    if(NOT _an_hooks)
        message(FATAL_ERROR "${_an_tbb} carries no ThreadSanitizer hooks, so it would leave the scheduler's "
                            "synchronisation invisible; build it with build/scripts/tools/bootstrap.py --tsan-onetbb")
    endif()
    unset(_an_tbb)
    unset(_an_hooks)
endif()

# The record beside the binaries: the instrumentation, and for the libFuzzer generation the fuzz targets' entry point
# after the libraries' counters (fuzzer+fuzzer), which the campaign runners and the deployment check read. An ordinary
# tree holds none, and loses one an earlier instrumented configure of it left.
set(_an_record "${AN_RUNNABLE_DIRECTORY}/.engine-instrumentation")
if(AN_INSTRUMENTATION STREQUAL "none")
    file(REMOVE "${_an_record}")
else()
    set(_an_value "${AN_INSTRUMENTATION}")
    if(AN_INSTRUMENTATION STREQUAL "fuzzer")
        set(_an_value "fuzzer+fuzzer")
    endif()
    file(WRITE "${_an_record}" "${_an_value}\n")
    unset(_an_value)
endif()
unset(_an_record)

# Leaves one first-party target uninstrumented in an instrumented tree. Called before the target is made, by the
# definition that makes it, which says why.
function(an_uninstrumented target)
    set_property(GLOBAL APPEND PROPERTY _AN_UNINSTRUMENTED_TARGETS ${target})
endfunction()

# Instruments one first-party target, as the compile contract does for every target made from a record, unless the tree
# is an ordinary one or the target's definition leaves it out (an_uninstrumented).
function(an_apply_instrumentation target)
    get_property(left_out GLOBAL PROPERTY _AN_UNINSTRUMENTED_TARGETS)
    if(AN_INSTRUMENTATION STREQUAL "none" OR target IN_LIST left_out)
        return()
    endif()
    target_link_libraries(${target} PRIVATE an_instrumentation)
endfunction()

# A library that links a static library built without the sanitizer, under the Microsoft compiler's: its containers are
# left unannotated, because that compiler's library records whether a unit annotates them and refuses to link the two
# kinds into one binary. Only an overflow inside a container's capacity goes unseen there; the heap and the stack are
# instrumented as ever. The library that asks for it says why.
function(an_unannotated_containers target)
    if(AN_INSTRUMENTATION STREQUAL "address" AND AN_TOOLCHAIN STREQUAL "msvc")
        target_compile_definitions(${target} PRIVATE _DISABLE_STL_ANNOTATION)
    endif()
endfunction()

# A fuzz target: in the libFuzzer generation it is linked with libFuzzer, which supplies its main and drives its one
# LLVMFuzzerTestOneInput, so the standalone driver it otherwise compiles is left out and there is one entry point;
# elsewhere it keeps the driver, which replays the seeds and mutates them deterministically.
function(an_libfuzzer_target target)
    if(NOT AN_INSTRUMENTATION STREQUAL "fuzzer")
        return()
    endif()
    get_target_property(sources ${target} SOURCES)
    if(NOT AN_FUZZ_DRIVER IN_LIST sources)
        message(FATAL_ERROR "${target} is made as a fuzz target and does not compile the standalone driver "
                            "${AN_FUZZ_DRIVER}, which the libFuzzer generation takes out of it")
    endif()
    list(REMOVE_ITEM sources "${AN_FUZZ_DRIVER}")
    set_property(TARGET ${target} PROPERTY SOURCES ${sources})
    target_compile_definitions(${target} PRIVATE AFTERNIGHT_FUZZ_LIBFUZZER)
    target_compile_options(${target} PRIVATE -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=fuzzer,address,undefined)
endfunction()
