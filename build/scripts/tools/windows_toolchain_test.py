# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for windows_toolchain.

Run with:
    python build/scripts/tools/windows_toolchain_test.py

The module is the one answer the Windows tools give to "which runnable tree": clang-cl's unless AFTERNIGHT_TOOLCHAIN
asks for the Microsoft compiler's, or AFTERNIGHT_SANITIZE for the sanitizer's - and nothing else. The last case reads
the presets, so the tree a tool reads and the tree a preset builds into cannot come to disagree.
"""

from __future__ import annotations

import json
import os
import pathlib
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import windows_toolchain  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[3]


class WindowsToolchainTest(unittest.TestCase):
    def test_clang_cl_is_the_default(self):
        self.assertEqual(windows_toolchain.windows_toolchain({}), 'clang')
        self.assertEqual(windows_toolchain.output_tree({}), 'clang-cl')

    def test_an_empty_value_is_the_default(self):
        self.assertEqual(windows_toolchain.output_tree({'AFTERNIGHT_TOOLCHAIN': '  '}), 'clang-cl')

    def test_the_microsoft_compiler_is_chosen_by_name(self):
        for spelled in ('msvc', 'MSVC', ' msvc '):
            self.assertEqual(windows_toolchain.output_tree({'AFTERNIGHT_TOOLCHAIN': spelled}), 'msvc')

    def test_clang_is_chosen_by_name(self):
        self.assertEqual(windows_toolchain.output_tree({'AFTERNIGHT_TOOLCHAIN': 'clang'}), 'clang-cl')

    def test_an_unknown_name_is_refused(self):
        with self.assertRaises(windows_toolchain.ToolchainError):
            windows_toolchain.windows_toolchain({'AFTERNIGHT_TOOLCHAIN': 'gcc'})

    def test_a_named_sanitizer_is_the_sanitizers_tree_whatever_toolchain_is_named(self):
        for named in ('', 'clang', 'msvc'):
            environment = {'AFTERNIGHT_SANITIZE': 'address', 'AFTERNIGHT_TOOLCHAIN': named}
            self.assertEqual(windows_toolchain.output_tree(environment), 'msvc-asan', named)
        self.assertEqual(windows_toolchain.sanitizer_output_tree(), 'msvc-asan')

    def test_an_empty_sanitizer_names_none(self):
        self.assertEqual(windows_toolchain.output_tree({'AFTERNIGHT_SANITIZE': ' '}), 'clang-cl')

    def test_an_unknown_name_is_refused_beside_a_sanitizer(self):
        with self.assertRaises(windows_toolchain.ToolchainError):
            windows_toolchain.output_tree({'AFTERNIGHT_SANITIZE': 'address', 'AFTERNIGHT_TOOLCHAIN': 'gcc'})

    def test_each_toolchains_release_preset_builds_into_the_tree_the_tools_read(self):
        presets = json.loads((REPO_ROOT / 'CMakePresets.json').read_text(encoding='utf-8'))['configurePresets']
        by_name = {preset['name']: preset for preset in presets}

        def tag(name):
            # A preset states its tag or inherits it from the first preset it names that does.
            preset = by_name[name]
            value = preset.get('cacheVariables', {}).get('AN_RUNNABLE_TAG')
            if value is not None:
                return value
            inherits = preset.get('inherits', [])
            for parent in [inherits] if isinstance(inherits, str) else inherits:
                value = tag(parent)
                if value is not None:
                    return value
            return None

        self.assertEqual(set(windows_toolchain.RELEASE_PRESETS), set(windows_toolchain.TOOLCHAINS))
        for name, preset in windows_toolchain.RELEASE_PRESETS.items():
            self.assertEqual(tag(preset), windows_toolchain.TOOLCHAINS[name], preset)
        self.assertEqual(tag(windows_toolchain.SANITIZER_PRESET), windows_toolchain.sanitizer_output_tree())


if __name__ == '__main__':
    unittest.main()
