# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for rawspeed/sanitize.py: the commands it runs, read from its dry run, on any host.

Run with:
    python build/scripts/tools/rawspeed/sanitize_test.py
"""

from __future__ import annotations

import io
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import sanitize  # noqa: E402

ROOT = os.path.join('repo')


class CommandTests(unittest.TestCase):
    def commands(self, *arguments):
        return sanitize.commands(ROOT, list(arguments))

    def test_each_private_package_is_built_from_its_installed_source_and_recipe_then_installed_beside_the_other(self):
        steps = self.commands()
        raw = os.path.join(ROOT, *sanitize.RAW_PREFIX.split('/'))
        installed = os.path.join(ROOT, 'build', 'raw-sanitizers', 'installed')
        configures = [step for step in steps if step.argv[:2] == ['cmake', '--fresh']]
        self.assertEqual([step.argv[3] for step in configures],
                         [os.path.join(raw, 'share', port, 'recipe') for port in sanitize.PORTS])
        for step, port in zip(configures, sanitize.PORTS):
            self.assertIn('-DRAW_SOURCE=' + os.path.join(raw, 'share', port, 'source'), step.argv)
            self.assertIn('-DCMAKE_BUILD_TYPE=Debug', step.argv)
            self.assertIn('-DCMAKE_CXX_FLAGS=' + sanitize.FLAGS, step.argv)
            self.assertIn('-DBUILD_SHARED_LIBS=OFF', step.argv)
            self.assertIn('-DVCPKG_INSTALLED_DIR=' + os.path.join(ROOT, *sanitize.RAW_TREE.split('/')), step.argv)
        installs = [step.argv for step in steps if step.argv[:2] == ['cmake', '--install']]
        self.assertEqual([argv[-1] for argv in installs], [installed, installed])

    def test_the_wrapper_is_built_against_the_instrumented_engine_package_not_the_ordinary_one(self):
        libraw = [step for step in self.commands() if step.argv[:2] == ['cmake', '--fresh']][1]
        self.assertIn('-DAfterNightRawSpeed_DIR=' + os.path.join(ROOT, 'build', 'raw-sanitizers', 'installed', 'share',
                                                                 'afternight-rawspeed'), libraw.argv)

    def test_the_boundary_is_built_by_its_preset_and_run_under_the_sanitizers_options(self):
        steps = self.commands('--root', 'corpus')
        argvs = [step.argv for step in steps]
        self.assertIn(['cmake', '--preset', 'linux-asan', '--fresh'], argvs)
        self.assertIn(['cmake', '--build', '--preset', 'linux-asan'], argvs)
        tests = [step for step in steps if step.argv[0].endswith('RawNativeTests')][0]
        self.assertIn('allocator_may_return_null=1', tests.environment['ASAN_OPTIONS'])
        self.assertIn('halt_on_error=1', tests.environment['UBSAN_OPTIONS'])
        boundary = steps[-1]
        self.assertEqual(boundary.argv[1], os.path.join(ROOT, 'build', 'scripts', 'tools', 'rawspeed', 'boundary.py'))
        self.assertEqual(boundary.argv[-2:], ['--root', 'corpus'])
        self.assertIn(os.path.join(ROOT, 'build', 'raw-qualification', 'linux-asan'), boundary.argv)

    def test_the_dry_run_prints_every_command_and_runs_none(self):
        stream = io.StringIO()
        code = sanitize.main(['--dry-run', '--root', 'corpus'], stream=stream, repo_root=ROOT)
        self.assertEqual(code, 0)
        self.assertEqual(len(stream.getvalue().strip().splitlines()), len(self.commands('--root', 'corpus')))

    def test_a_run_on_another_platform_is_refused(self):
        stream = io.StringIO()
        code = sanitize.main([], stream=stream, repo_root=ROOT, platform='win32')
        self.assertEqual(code, 2)
        self.assertIn('Linux', stream.getvalue())


if __name__ == '__main__':
    unittest.main(verbosity=2)
