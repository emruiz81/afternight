# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for windows_toolchain.

Run with:
    python build/scripts/tools/windows_toolchain_test.py

The module is the one answer the Windows tools give to "which tree": clang-cl's unless AFTERNIGHT_TOOLCHAIN asks
for the Microsoft compiler's, or AFTERNIGHT_SANITIZE for a sanitizer generation, which instruments that compiler's
tree alone - and nothing else. The last cases read the batch scripts' own choice, its text and on Windows what it
sets, so the scripts and the tools cannot come to disagree.
"""

from __future__ import annotations

import os
import pathlib
import subprocess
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

    def test_a_sanitizer_generation_is_the_microsoft_compilers_tree(self):
        """The generation instruments that tree alone, so it is read whatever toolchain is named beside it - a shell
        that ran a script before keeps the default the script set."""
        for named in ('', 'clang', 'msvc'):
            environment = {'AFTERNIGHT_SANITIZE': 'address', 'AFTERNIGHT_TOOLCHAIN': named}
            self.assertEqual(windows_toolchain.windows_toolchain(environment), 'msvc', named)
            self.assertEqual(windows_toolchain.project_tree(environment), 'build/vs2026-msvc', named)
            self.assertEqual(windows_toolchain.output_tree(environment), 'msvc', named)
        self.assertEqual(windows_toolchain.sanitizer_output_tree(), 'msvc')

    def test_an_empty_sanitizer_asks_for_no_generation(self):
        self.assertEqual(windows_toolchain.output_tree({'AFTERNIGHT_SANITIZE': ' '}), 'clang-cl')

    def test_an_unknown_name_is_refused_beside_a_sanitizer_generation(self):
        with self.assertRaises(windows_toolchain.ToolchainError):
            windows_toolchain.windows_toolchain({'AFTERNIGHT_SANITIZE': 'address', 'AFTERNIGHT_TOOLCHAIN': 'gcc'})

    def test_the_batch_scripts_default_to_the_same_toolchain(self):
        script = (REPO_ROOT / 'build' / 'scripts' / 'msvc' / '_toolchain.bat').read_text(encoding='utf-8')
        self.assertIn('if not defined AFTERNIGHT_TOOLCHAIN set "AFTERNIGHT_TOOLCHAIN=%s"'
                      % windows_toolchain.DEFAULT, script)
        for name, (tree, output) in windows_toolchain.TOOLCHAINS.items():
            self.assertIn(tree, script, name)
            self.assertIn(output, script, name)

    @unittest.skipUnless(os.name == 'nt', 'the batch scripts run on Windows')
    def test_the_batch_scripts_choose_the_tree_the_tools_read(self):
        script = REPO_ROOT / 'build' / 'scripts' / 'msvc' / '_toolchain.bat'
        inherited = {name: value for name, value in os.environ.items() if not name.upper().startswith('AFTERNIGHT_')}
        for named in (None, 'clang', 'msvc', 'gcc'):
            for sanitize in (None, 'address'):
                environment = dict(inherited)
                if named is not None:
                    environment['AFTERNIGHT_TOOLCHAIN'] = named
                if sanitize is not None:
                    environment['AFTERNIGHT_SANITIZE'] = sanitize
                case = 'AFTERNIGHT_TOOLCHAIN=%s AFTERNIGHT_SANITIZE=%s' % (named, sanitize)
                completed = subprocess.run(['cmd', '/d', '/c', 'call', str(script), '&&', 'set', 'AFTERNIGHT_'],
                                           env=environment, capture_output=True, text=True, check=False)
                try:
                    expected = (windows_toolchain.project_tree(environment), windows_toolchain.output_tree(environment))
                except windows_toolchain.ToolchainError:
                    self.assertNotEqual(completed.returncode, 0, case)
                    continue
                self.assertEqual(completed.returncode, 0, case + '\n' + completed.stdout + completed.stderr)
                chosen = dict(line.split('=', 1) for line in completed.stdout.splitlines() if '=' in line)
                self.assertEqual(('build/' + chosen.get('AFTERNIGHT_PROJECT_TREE', ''), chosen.get('AFTERNIGHT_BIN_TREE')),
                                 expected, case)


if __name__ == '__main__':
    unittest.main()
