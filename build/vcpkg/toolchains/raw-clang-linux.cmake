# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

include("${CMAKE_CURRENT_LIST_DIR}/../../../vcpkg/scripts/toolchains/linux.cmake")
set(CMAKE_C_COMPILER /usr/bin/clang-21 CACHE FILEPATH "Nominated RAW C compiler")
set(CMAKE_CXX_COMPILER /usr/bin/clang++-21 CACHE FILEPATH "Nominated RAW C++ compiler")
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
