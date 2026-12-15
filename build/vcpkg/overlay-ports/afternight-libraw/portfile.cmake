# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO LibRaw/LibRaw
    REF 0.22.3
    SHA512 a9453f8cff55302926c11c47ba7c8d04d81023bbbcad145551d2c0cc601de7eea8218d00a073e6b9ece845d3420897a2272a34fabf55f5b821183eaa7f66b3ef
    PATCHES "${CMAKE_CURRENT_LIST_DIR}/../libraw/upstream-86c4d21b-cr3-plane-output-bound.patch" "${CMAKE_CURRENT_LIST_DIR}/../libraw/upstream-42f89c16-cr3-plane-buffer-items.patch" "${CMAKE_CURRENT_LIST_DIR}/../libraw/upstream-491ad238-cr3-sample-table-check.patch" "${CMAKE_CURRENT_LIST_DIR}/../libraw/upstream-d270dbf5-sony-ycc-huffman-index.patch" "${CMAKE_CURRENT_LIST_DIR}/../libraw/upstream-b41cbbd6-tiff-newsubfiletype-type.patch"
            0001-private-bridge.patch 0002-zero-jpeg-difference.patch 0003-canon-sraw-scaling.patch
)
vcpkg_from_github(
    OUT_SOURCE_PATH CMAKE_SOURCE
    REPO LibRaw/LibRaw-cmake
    REF eb98e4325aef2ce85d2eb031c2ff18640ca616d3
    SHA512 63e68a4d30286ec3aa97168d46b7a1199268099ae27b61abcc92e93ec30e48d364086227983a1d724415e5f4da44d905422f30192453b95f31040e5f8469c3f9
    PATCHES dependencies.patch
)
file(COPY "${CMAKE_SOURCE}/CMakeLists.txt" "${CMAKE_SOURCE}/cmake" DESTINATION "${SOURCE_PATH}")
file(COPY "${CMAKE_CURRENT_LIST_DIR}/AnRawBackend.h" DESTINATION "${SOURCE_PATH}/libraw")
file(COPY "${CMAKE_CURRENT_LIST_DIR}/AnRawBackend.cpp" DESTINATION "${SOURCE_PATH}/src/utils")
vcpkg_cmake_configure(SOURCE_PATH "${CMAKE_CURRENT_LIST_DIR}" OPTIONS "-DRAW_SOURCE=${SOURCE_PATH}")
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(PACKAGE_NAME AfterNightLibRaw CONFIG_PATH share/afternight-libraw)
vcpkg_copy_pdbs()
if(VCPKG_LIBRARY_LINKAGE STREQUAL "static")
    vcpkg_replace_string("${CURRENT_PACKAGES_DIR}/include/afternight-libraw/libraw/libraw_types.h" "#ifdef LIBRAW_NODLL" "#if 1")
else()
    vcpkg_replace_string("${CURRENT_PACKAGES_DIR}/include/afternight-libraw/libraw/libraw_types.h" "#ifdef LIBRAW_NODLL" "#if 0")
endif()
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")
file(INSTALL "${SOURCE_PATH}/" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}/source")
foreach(RECIPE AnRawBackend.cpp AnRawBackend.h CMakeLists.txt README.md 0001-private-bridge.patch 0002-zero-jpeg-difference.patch 0003-canon-sraw-scaling.patch dependencies.patch)
    file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/${RECIPE}" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}/recipe")
endforeach()
foreach(RECIPE upstream-86c4d21b-cr3-plane-output-bound.patch upstream-42f89c16-cr3-plane-buffer-items.patch upstream-491ad238-cr3-sample-table-check.patch upstream-d270dbf5-sony-ycc-huffman-index.patch upstream-b41cbbd6-tiff-newsubfiletype-type.patch)
    file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/../libraw/${RECIPE}" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}/recipe")
endforeach()
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/COPYRIGHT" "${SOURCE_PATH}/LICENSE.LGPL" "${SOURCE_PATH}/LICENSE.CDDL")
