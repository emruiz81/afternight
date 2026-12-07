# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for windows_toolchain.

Run with:
    python build/scripts/tools/windows_toolchain_test.py

The module is the one answer the Windows tools give to "which tree": clang-cl's unless AFTERNIGHT_TOOLCHAIN asks
for the Microsoft compiler's, and nothing else. The last case reads the batch scripts' own choice, so the scripts
and the tools cannot come to disagree about the default.
"""

from __future__ import annotations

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
        self.assertEqual(windows_toolchain.project_tree({}), 'build/vs2026-clang')
        self.assertEqual(windows_toolchain.output_tree({}), 'clang-cl')

    def test_an_empty_value_is_the_default(self):
        self.assertEqual(windows_toolchain.output_tree({'AFTERNIGHT_TOOLCHAIN': '  '}), 'clang-cl')

    def test_the_microsoft_compiler_is_chosen_by_name(self):
        for spelled in ('msvc', 'MSVC', ' msvc '):
            environment = {'AFTERNIGHT_TOOLCHAIN': spelled}
            self.assertEqual(windows_toolchain.project_tree(environment), 'build/vs2026-msvc')
            self.assertEqual(windows_toolchain.output_tree(environment), 'msvc')

    def test_clang_is_chosen_by_name(self):
        self.assertEqual(windows_toolchain.output_tree({'AFTERNIGHT_TOOLCHAIN': 'clang'}), 'clang-cl')

    def test_an_unknown_name_is_refused(self):
        with self.assertRaises(windows_toolchain.ToolchainError):
            windows_toolchain.windows_toolchain({'AFTERNIGHT_TOOLCHAIN': 'gcc'})

    def test_the_batch_scripts_default_to_the_same_toolchain(self):
        script = (REPO_ROOT / 'build' / 'scripts' / 'msvc' / '_toolchain.bat').read_text(encoding='utf-8')
        self.assertIn('if not defined AFTERNIGHT_TOOLCHAIN set "AFTERNIGHT_TOOLCHAIN=%s"'
                      % windows_toolchain.DEFAULT, script)
        for name, (tree, output) in windows_toolchain.TOOLCHAINS.items():
            self.assertIn(tree, script, name)
            self.assertIn(output, script, name)


if __name__ == '__main__':
    unittest.main()
