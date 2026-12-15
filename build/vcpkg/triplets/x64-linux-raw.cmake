# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CMAKE_SYSTEM_NAME Linux)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE "${CMAKE_CURRENT_LIST_DIR}/../toolchains/raw-clang-linux.cmake")
set(VCPKG_HASH_ADDITIONAL_FILES "${VCPKG_CHAINLOAD_TOOLCHAIN_FILE}" "/usr/bin/clang-21" "/usr/bin/clang++-21")
