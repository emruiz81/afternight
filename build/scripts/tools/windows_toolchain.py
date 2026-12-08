# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""The Windows toolchain the build scripts and tools build with and read from.

clang-cl builds the product on Windows: the generated tree `build/vs2026-clang`, the binaries in
`bin/clang-cl/<configuration>` and the import libraries in `lib/clang-cl`. `AFTERNIGHT_TOOLCHAIN=msvc` selects
the Microsoft compiler's tree instead - `build/vs2026-msvc`, `bin/msvc`, `lib/msvc` - which is generated beside
it by every run of 01-create_project_files and stays buildable. The batch scripts under `build/scripts/msvc`
read the same variable through `_toolchain.bat`, so a script and a tool started from one environment agree.

A sanitizer generation is the Microsoft compiler's tree whatever AFTERNIGHT_TOOLCHAIN names: while
`AFTERNIGHT_SANITIZE` asks for one, the scripts build and the tools read `build/vs2026-msvc` and `bin/msvc`.
"""

from __future__ import annotations

import os
from typing import Mapping, Optional

DEFAULT = 'clang'

# The toolchain's name, as AFTERNIGHT_TOOLCHAIN states it, to its generated tree and its output directory name.
TOOLCHAINS = {
    'clang': ('vs2026-clang', 'clang-cl'),
    'msvc': ('vs2026-msvc', 'msvc'),
}

# The toolchain a sanitizer generation is built with. The address sanitizer on Windows is the Microsoft compiler's:
# the instrumented build the sanitizer matrix's Windows rows were proved with, whose runtime that compiler's toolset
# carries. clang-cl's would be a second Windows runtime to keep, for source Linux's Clang already reads with its own
# sanitizers, so the generation instruments this tree alone (build/premake/afternight-common.lua) and clang-cl's is
# generated as it always is.
SANITIZER_TOOLCHAIN = 'msvc'


class ToolchainError(ValueError):
    """AFTERNIGHT_TOOLCHAIN names no Windows toolchain."""


def windows_toolchain(environ: Optional[Mapping[str, str]] = None) -> str:
    """The toolchain AFTERNIGHT_TOOLCHAIN names, or clang-cl's when it names none; the Microsoft compiler's while
    AFTERNIGHT_SANITIZE asks for a sanitizer generation, whichever of the two it names.
    """
    environment = os.environ if environ is None else environ
    value = environment.get('AFTERNIGHT_TOOLCHAIN', '').strip().lower() or DEFAULT
    if value not in TOOLCHAINS:
        raise ToolchainError(f'AFTERNIGHT_TOOLCHAIN={value} names no Windows toolchain; use '
                             + ' or '.join(sorted(TOOLCHAINS)))
    if environment.get('AFTERNIGHT_SANITIZE', '').strip():
        return SANITIZER_TOOLCHAIN
    return value


def project_tree(environ: Optional[Mapping[str, str]] = None) -> str:
    """The generated tree of the toolchain, relative to the repository: `build/vs2026-clang` by default."""
    return 'build/' + TOOLCHAINS[windows_toolchain(environ)][0]


def output_tree(environ: Optional[Mapping[str, str]] = None) -> str:
    """The name of the toolchain's directory under `bin` and `lib`: `clang-cl` by default."""
    return TOOLCHAINS[windows_toolchain(environ)][1]


def sanitizer_output_tree() -> str:
    """The name of the directory under `bin` and `lib` a sanitizer generation is built into: `msvc`."""
    return TOOLCHAINS[SANITIZER_TOOLCHAIN][1]
