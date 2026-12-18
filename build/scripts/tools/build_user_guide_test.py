# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for build_user_guide.

Run with:
    python build/scripts/tools/build_user_guide_test.py

Each case lays a scratch guide - its requirements and its MkDocs configuration - in a temporary folder and reads the
steps the tool would run there, dry or through a runner that records them; nothing is installed or built.
"""

from __future__ import annotations

import io
import os
import pathlib
import shutil
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import build_user_guide as guide  # noqa: E402


class ScratchGuide(unittest.TestCase):
    def setUp(self):
        self.root = pathlib.Path(tempfile.mkdtemp(prefix='an-guide-test-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        self.guide = self.root / 'docs' / 'user-guide'
        self.guide.mkdir(parents=True)
        (self.guide / 'requirements.txt').write_text('mkdocs==1.0 --hash=sha256:00\n', encoding='utf-8')
        (self.guide / 'mkdocs.yml').write_text('site_name: Scratch\n', encoding='utf-8')

    def make_environment(self):
        interpreter = pathlib.Path(guide.environment_python(str(self.guide / '.venv')))
        interpreter.parent.mkdir(parents=True)
        interpreter.write_bytes(b'')

    def run_tool(self, *arguments, runner=None):
        stream = io.StringIO()
        code = guide.main(list(arguments), repo_root=self.root, runner=runner or self.fail_if_run, stream=stream)
        return code, stream.getvalue()

    def fail_if_run(self, step, repo_root):
        self.fail('a dry run ran %s' % step.argv)


class StepTests(ScratchGuide):
    def test_a_missing_environment_is_made_with_the_running_python(self):
        steps = guide.plan(self.root, python='/usr/bin/python3')
        self.assertEqual(steps[0].argv, ['/usr/bin/python3', '-m', 'venv', str(self.guide / '.venv')])

    def test_an_existing_environment_is_kept(self):
        self.make_environment()
        steps = guide.plan(self.root)
        self.assertNotIn('venv', [word for step in steps for word in step.argv])

    def test_pip_is_bootstrapped_only_when_the_environment_has_none(self):
        self.make_environment()
        step = guide.plan(self.root)[0]
        interpreter = guide.environment_python(str(self.guide / '.venv'))
        self.assertEqual(step.argv, [interpreter, '-m', 'ensurepip', '--upgrade'])
        self.assertEqual(step.when, [interpreter, '-m', 'pip', '--version'])

    def test_the_requirements_are_installed_by_their_hashes_into_the_environment_alone(self):
        self.make_environment()
        install = guide.plan(self.root)[1]
        self.assertEqual(install.argv[1:], ['-m', 'pip', 'install', '--require-hashes', '-r',
                                            'docs/user-guide/requirements.txt'])
        self.assertEqual(install.argv[0], guide.environment_python(str(self.guide / '.venv')))
        self.assertEqual(install.environment, {'PIP_REQUIRE_VIRTUALENV': 'true'})

    def test_the_guide_is_built_strictly_from_its_configuration_last(self):
        build = guide.plan(self.root)[-1]
        self.assertEqual(build.argv[1:], ['-m', 'mkdocs', 'build', '-f', 'docs/user-guide/mkdocs.yml', '--strict'])

    def test_the_environment_s_interpreter_is_where_venv_puts_it_on_each_platform(self):
        self.assertEqual(guide.environment_python('/e', windows=True), os.path.join('/e', 'Scripts', 'python.exe'))
        self.assertEqual(guide.environment_python('/e', windows=False), os.path.join('/e', 'bin', 'python'))


class RunTests(ScratchGuide):
    def test_a_dry_run_prints_every_step_and_runs_none(self):
        code, output = self.run_tool('--dry-run')
        self.assertEqual(code, 0, output)
        self.assertIn('-m venv', output)
        self.assertIn('PIP_REQUIRE_VIRTUALENV=true', output)
        self.assertIn('--require-hashes -r docs/user-guide/requirements.txt', output)
        self.assertIn('mkdocs build -f docs/user-guide/mkdocs.yml --strict', output)

    def test_the_steps_run_in_order_from_the_repository_root_until_one_fails(self):
        ran = []

        def runner(step, repo_root):
            ran.append((step.argv[1:3], repo_root))
            return 1 if step.argv[1:3] == ['-m', 'pip'] else 0
        code, output = self.run_tool(runner=runner)
        self.assertEqual(code, 1, output)
        self.assertEqual([argv for argv, _root in ran], [['-m', 'venv'], ['-m', 'ensurepip'], ['-m', 'pip']])
        self.assertTrue(all(root == self.root for _argv, root in ran))
        self.assertIn('failed (exit code 1): install the guide', output)

    def test_a_guide_without_its_configuration_is_refused(self):
        (self.guide / 'mkdocs.yml').unlink()
        code, output = self.run_tool('--dry-run')
        self.assertEqual(code, 1)
        self.assertIn('refused: docs/user-guide/mkdocs.yml does not exist', output)


class RepositoryTests(unittest.TestCase):
    def test_the_repository_s_guide_has_what_the_build_reads(self):
        steps = guide.plan(guide.REPO_ROOT)
        self.assertEqual(steps[-1].argv[-3:], ['-f', 'docs/user-guide/mkdocs.yml', '--strict'])


if __name__ == '__main__':
    unittest.main()
