# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""The Windows toolchain whose runnable tree the tools read.

clang-cl builds the product on Windows: the preset clang-cl-release builds it into the runnable tree
`bin/clang-cl/<configuration>`. `AFTERNIGHT_TOOLCHAIN=msvc` makes a tool read the Microsoft compiler's tree instead,
`bin/msvc/<configuration>`, which the msvc-release preset builds. The address sanitizer's tree on Windows is the
Microsoft compiler's too, built by the msvc-asan preset into `bin/msvc-asan/<configuration>`: a tool reads it while
`AFTERNIGHT_SANITIZE` names a sanitizer, whatever toolchain is named beside it, and the sanitizer campaign reads it by
default. A tool handed a configured tree (`--cmake`) reads that tree's runnable directory and asks nothing of this
module.
"""

from __future__ import annotations

import os
from typing import Mapping, Optional

DEFAULT = 'clang'

# The toolchain's name, as AFTERNIGHT_TOOLCHAIN states it, to its runnable tree's name under `bin`: the AN_RUNNABLE_TAG
# of its release preset in CMakePresets.json.
TOOLCHAINS = {
    'clang': 'clang-cl',
    'msvc': 'msvc',
}

# The release preset of each toolchain, whose runnable tree TOOLCHAINS names.
RELEASE_PRESETS = {
    'clang': 'clang-cl-release',
    'msvc': 'msvc-release',
}

# The instrumented tree of Windows: the address sanitizer is the Microsoft compiler's, whose runtime that compiler's
# toolset carries, and its preset builds into a runnable tree of its own.
SANITIZER_TREE = 'msvc-asan'
SANITIZER_PRESET = 'msvc-asan'


class ToolchainError(ValueError):
    """AFTERNIGHT_TOOLCHAIN names no Windows toolchain."""


def windows_toolchain(environ: Optional[Mapping[str, str]] = None) -> str:
    """The toolchain AFTERNIGHT_TOOLCHAIN names, or clang-cl's when it names none."""
    environment = os.environ if environ is None else environ
    value = environment.get('AFTERNIGHT_TOOLCHAIN', '').strip().lower() or DEFAULT
    if value not in TOOLCHAINS:
        raise ToolchainError(f'AFTERNIGHT_TOOLCHAIN={value} names no Windows toolchain; use '
                             + ' or '.join(sorted(TOOLCHAINS)))
    return value


def output_tree(environ: Optional[Mapping[str, str]] = None) -> str:
    """The name of the runnable tree under `bin` a tool reads: `clang-cl` by default, the Microsoft compiler's under
    AFTERNIGHT_TOOLCHAIN=msvc, and the sanitizer's while AFTERNIGHT_SANITIZE names one."""
    environment = os.environ if environ is None else environ
    toolchain = windows_toolchain(environment)
    if environment.get('AFTERNIGHT_SANITIZE', '').strip():
        return sanitizer_output_tree()
    return TOOLCHAINS[toolchain]


def sanitizer_output_tree() -> str:
    """The name of the runnable tree under `bin` the address sanitizer's preset builds into: `msvc-asan`."""
    return SANITIZER_TREE
