# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

# OpenXISF from its published release, the tag v1.1.0 at the commit it resolves to, built by its own CMake project as a
# shared library on every platform - the engine links it as one - against the triplet's pugixml, LZ4, Zstandard and
# zlib, without its optional oneTBB and OpenSSL: the engine runs parallel work only through its own scheduler, under
# each operation's grant. Adapted from the port the library keeps in packaging/vcpkg, which builds the checkout it lives
# in. On Linux those four are static archives, carried inside the library, and none of their symbols may reach the
# library's dynamic symbol table, where they would bind another copy of one in the process to these.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO astroformats/openxisf
    REF ceca3adcfc06b66face78dd22a1422cc3ccd85cd
    SHA512 219d61695715f829a25e9565a6a8bd929ee3d875aa3c0e1ff836502c0e2b7b58ddbe52bad070985301bfcc543c770368e5cf8eca54150f331d2d5fdb23d6ad0f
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
        -DOPENXISF_BUILD_TESTS=OFF
        -DOPENXISF_BUILD_SAMPLES=OFF
        -DOPENXISF_BUILD_BENCHMARKS=OFF
        -DOPENXISF_BUILD_FUZZERS=OFF
        -DOPENXISF_BUILD_DOCS=OFF
        -DOPENXISF_WITH_TBB=OFF
        -DOPENXISF_WITH_OPENSSL=OFF
        -DOPENXISF_INSTALL=ON
        ${options})
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(PACKAGE_NAME openxisf CONFIG_PATH lib/cmake/openxisf)
vcpkg_copy_pdbs()

if(VCPKG_TARGET_IS_LINUX)
    foreach(library IN ITEMS "${CURRENT_PACKAGES_DIR}/lib/libopenxisf.so.1.1" "${CURRENT_PACKAGES_DIR}/debug/lib/libopenxisfd.so.1.1")
        if(NOT EXISTS "${library}")
            continue()
        endif()
        execute_process(COMMAND nm -DC --defined-only "${library}" OUTPUT_VARIABLE exported COMMAND_ERROR_IS_FATAL ANY)
        string(REGEX MATCHALL " (pugi::|ZSTD_|ZDICT_|LZ4|deflate|inflate|crc32|adler32)[^\n]*" carried "${exported}")
        if(carried)
            message(FATAL_ERROR "${library} exports symbols of the libraries it carries: ${carried}")
        endif()
    endforeach()
endif()

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE" "${SOURCE_PATH}/NOTICE")
