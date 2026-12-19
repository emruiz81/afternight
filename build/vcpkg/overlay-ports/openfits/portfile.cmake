# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

# OpenFITS from its published release, the tag v1.0.0 at the commit it resolves to, built by its own CMake project as a
# shared library on every platform - the engine links it as one - and without its optional oneTBB: the engine runs
# parallel work only through its own scheduler, under each operation's grant, so the library decompresses and
# compresses tiles on the thread that calls it. Adapted from the port the library keeps in packaging/vcpkg, which builds
# the checkout it lives in. On Linux the triplet's zlib is a static archive, carried inside the library, and none of its
# symbols may reach the library's dynamic symbol table, where it would bind another copy of zlib in the process to this
# one.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO astroformats/openfits
    REF 8f22a0befbd4ccac5369cc1f2ed875ff8670b90a
    SHA512 c1afbba8e234dd5075b906365a3f76f0f19c892f7a3f3b02ab941eafbfca3a11b726f14746ce78c8cbbb4c5b134f1cd629d2848d41f980aa709f870c9d155de7
    HEAD_REF main)

vcpkg_check_linkage(ONLY_DYNAMIC_LIBRARY)
set(options "")
# On Linux the library is compiled by Clang, the compiler of the product's own build: the triplet leaves the compiler to
# CMake, which would take the system's GCC, and a library compiled by another compiler exports other weak definitions,
# which every binary linking it exports in turn. It loads no library but the system's, so it is given no run path:
# vcpkg's default, $ORIGIN, would be written in after the link, moving the dynamic section into a segment of its own.
if(VCPKG_TARGET_IS_LINUX)
    list(APPEND options -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
         "-DCMAKE_SHARED_LINKER_FLAGS=-Wl,--exclude-libs,ALL")
    set(VCPKG_FIXUP_ELF_RPATH OFF)
endif()
vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DOPENFITS_BUILD_TESTS=OFF
        -DOPENFITS_BUILD_SAMPLES=OFF
        -DOPENFITS_BUILD_BENCHMARKS=OFF
        -DOPENFITS_BUILD_FUZZERS=OFF
        -DOPENFITS_BUILD_DOCS=OFF
        -DOPENFITS_WITH_TBB=OFF
        -DOPENFITS_INSTALL=ON
        ${options})
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(PACKAGE_NAME openfits CONFIG_PATH lib/cmake/openfits)
vcpkg_copy_pdbs()

if(VCPKG_TARGET_IS_LINUX)
    foreach(library IN ITEMS "${CURRENT_PACKAGES_DIR}/lib/libopenfits.so.1.0" "${CURRENT_PACKAGES_DIR}/debug/lib/libopenfitsd.so.1.0")
        if(NOT EXISTS "${library}")
            continue()
        endif()
        execute_process(COMMAND nm -DC --defined-only "${library}" OUTPUT_VARIABLE exported COMMAND_ERROR_IS_FATAL ANY)
        string(REGEX MATCHALL " (deflate|inflate|crc32|adler32|compress|uncompress|gz|zlib|zError|get_crc_table)[^\n]*"
               carried "${exported}")
        if(carried)
            message(FATAL_ERROR "${library} exports symbols of the zlib it carries: ${carried}")
        endif()
    endforeach()
endif()

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE" "${SOURCE_PATH}/NOTICE")
