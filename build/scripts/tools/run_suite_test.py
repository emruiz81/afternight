# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for run_suite.py, the launcher CTest runs every suite through.

Run with:
    python build/scripts/tools/run_suite_test.py

Each case runs the launcher as CTest does, as its own process, over a stand-in suite: a Python script that writes
what it was given - its storage root, its environment, its arguments, its working directory - into a report the case
names, and exits as the case asks.
"""

from __future__ import annotations

import json
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import textwrap
import time
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import run_suite  # noqa: E402

LAUNCHER = pathlib.Path(__file__).resolve().with_name('run_suite.py')

# The stand-in suite. It reports into AN_FAKE_REPORT, then does what AN_FAKE_ACTION asks: exit with a status, leave a
# child running, wait for a file before it exits, or crash.
FAKE_SUITE = textwrap.dedent('''\
    import json, os, signal, subprocess, sys, tempfile, time
    report = {
        'root': os.environ.get('AFTERNIGHT_TEST_STORAGE_ROOT'),
        'arguments': sys.argv[1:],
        'directory': os.getcwd(),
        'environment': dict(os.environ),
    }
    root = report['root']
    if root:
        with open(os.path.join(root, 'written-by-the-suite.txt'), 'w') as handle:
            handle.write('scratch')
    if sys.platform != 'win32':
        report['left'] = tempfile.mkdtemp()
        with open(os.path.join(report['left'], 'left-by-the-suite.txt'), 'w') as handle:
            handle.write('scratch')
    action = os.environ.get('AN_FAKE_ACTION', 'exit:0')
    if action == 'leave-a-child':
        child = subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(120)'])
        report['child'] = child.pid
    with open(os.environ['AN_FAKE_REPORT'], 'w') as handle:
        json.dump(report, handle)
    if action.startswith('wait-for:'):
        deadline = time.monotonic() + 60
        while not os.path.exists(action[len('wait-for:'):]) and time.monotonic() < deadline:
            time.sleep(0.05)
        sys.exit(0)
    if action == 'leave-a-child':
        sys.exit(0)
    if action == 'crash':
        os.kill(os.getpid(), signal.SIGKILL)
    sys.exit(int(action.split(':', 1)[1]))
''')


def _alive(pid):
    """Whether a process is still running."""
    if sys.platform == 'win32':
        import ctypes
        from ctypes import wintypes
        kernel32 = ctypes.WinDLL('kernel32', use_last_error=True)
        kernel32.OpenProcess.restype = wintypes.HANDLE
        handle = kernel32.OpenProcess(0x1000 | 0x00100000, False, pid)  # PROCESS_QUERY_LIMITED_INFORMATION, SYNCHRONIZE
        if not handle:
            return False
        try:
            # WAIT_TIMEOUT: the process has not ended.
            return kernel32.WaitForSingleObject(handle, 0) == 0x102
        finally:
            kernel32.CloseHandle(handle)
    try:
        os.kill(pid, 0)
    except OSError:
        return False
    return True


class LauncherCase(unittest.TestCase):
    def setUp(self):
        self.scratch = pathlib.Path(tempfile.mkdtemp(prefix='an-run-suite-'))
        self.addCleanup(shutil.rmtree, self.scratch, True)
        self.suite = self.scratch / 'fake_suite.py'
        self.suite.write_text(FAKE_SUITE, encoding='utf-8')
        self.report = self.scratch / 'report.json'

    def launch(self, action='exit:0', environment=None, arguments=(), directory=None):
        """Runs the launcher over the stand-in suite as Test_Fake; returns (exit status, the suite's report or None,
        the launcher's output)."""
        env = dict(os.environ)
        for name in ('AFTERNIGHT_WRITE_BASELINE_RECORDS', 'AFTERNIGHT_TEST_RESULTS_DIR', 'AFTERNIGHT_TEST_STORAGE_ROOT'):
            env.pop(name, None)
        env.update({'AN_FAKE_REPORT': str(self.report), 'AN_FAKE_ACTION': action})
        env.update(environment or {})
        command = [sys.executable, str(LAUNCHER), '--suite', 'Test_Fake', sys.executable, str(self.suite)]
        result = subprocess.run(command + list(arguments), env=env, cwd=directory or self.scratch,
                                capture_output=True, text=True, check=False)
        report = json.loads(self.report.read_text(encoding='utf-8')) if self.report.exists() else None
        return result.returncode, report, result.stdout + result.stderr


class StorageRootTests(LauncherCase):
    def test_the_root_is_short_under_the_temporary_directory_and_removed_after_a_pass(self):
        status, report, output = self.launch('exit:0')
        self.assertEqual(status, 0, output)
        root = pathlib.Path(report['root'])
        self.assertEqual(os.path.normcase(str(root.parent)), os.path.normcase(run_suite.scratch_directory()))
        self.assertTrue(root.name.startswith('AfterNight-Tests-Test_Fake-'), root.name)
        # A deep fixture path under a root longer than this overflows MAX_PATH.
        self.assertLess(len(str(root)), 90, root)
        self.assertFalse(root.exists(), 'the root was left behind')

    def test_the_root_is_removed_after_a_failure_and_the_status_is_the_suite_s(self):
        status, report, output = self.launch('exit:3')
        self.assertEqual(status, 3, output)
        self.assertFalse(pathlib.Path(report['root']).exists(), 'the root was left behind')

    def test_a_root_that_cannot_be_removed_fails_the_test(self):
        release = self.scratch / 'release'
        held = []
        env = dict(os.environ)
        env.pop('AFTERNIGHT_WRITE_BASELINE_RECORDS', None)
        env.update({'AN_FAKE_REPORT': str(self.report), 'AN_FAKE_ACTION': 'wait-for:%s' % release})
        launcher = subprocess.Popen([sys.executable, str(LAUNCHER), '--suite', 'Test_Fake', sys.executable,
                                     str(self.suite)], env=env, cwd=self.scratch, stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, text=True)
        try:
            deadline = time.monotonic() + 30
            while not self.report.exists() and time.monotonic() < deadline:
                time.sleep(0.05)
            root = pathlib.Path(json.loads(self.report.read_text(encoding='utf-8'))['root'])
            # Something outside the suite's own processes holds the root: on Windows an open file, which nothing can
            # delete while it is open; elsewhere a folder the launcher may not write into.
            pinned = root / 'pinned'
            pinned.mkdir()
            (pinned / 'held.txt').write_text('held', encoding='utf-8')
            if sys.platform == 'win32':
                held.append(open(pinned / 'held.txt', 'rb'))
            else:
                os.chmod(pinned, 0o500)
            release.write_text('go', encoding='utf-8')
            output, _ = launcher.communicate(timeout=60)
            self.assertEqual(launcher.returncode, 1, output)
            self.assertIn(str(root), output)
        finally:
            for handle in held:
                handle.close()
            if launcher.poll() is None:
                launcher.kill()
            if 'root' in locals():
                if sys.platform != 'win32' and (root / 'pinned').exists():
                    os.chmod(root / 'pinned', 0o700)
                shutil.rmtree(root, True)


class ScratchDirectoryTests(unittest.TestCase):
    """Where the suites' scratch goes: a suite may write gigabytes, which a temporary directory that is memory either
    refuses - a distribution bounds what one user may hold in it - or takes from the memory the suites run in.

    Both directories are real ones, whole, so that a mount names them on Windows too, where /tmp is a folder of the
    current drive and no mount would hold it."""

    def setUp(self):
        self.temporary, self.storage = (os.path.realpath(tempfile.mkdtemp(prefix=prefix))
                                        for prefix in ('an-temporary-', 'an-scratch-'))
        for directory in (self.temporary, self.storage):
            self.addCleanup(shutil.rmtree, directory, True)
        self.on_storage = [('/', 'ext4'), (self.temporary, 'ext4'), (self.storage, 'ext4')]
        self.in_memory = [('/', 'ext4'), (self.temporary, 'tmpfs'), (self.storage, 'ext4')]

    def directory(self, mounts, environ=None, system='linux', storage=None):
        return run_suite.scratch_directory(environ or {}, system=system, temporary=self.temporary, mounts=mounts,
                                           storage=storage or self.storage)

    def test_a_temporary_directory_on_storage_is_the_scratch(self):
        self.assertEqual(self.directory(self.on_storage), self.temporary)

    def test_a_temporary_directory_that_is_memory_gives_way_to_storage(self):
        self.assertEqual(self.directory(self.in_memory), self.storage)

    def test_a_directory_the_person_names_is_kept_whatever_it_is(self):
        for name in ('TMPDIR', 'TEMP', 'TMP'):
            self.assertEqual(self.directory(self.in_memory, {name: self.temporary}), self.temporary, name)

    def test_storage_that_is_missing_or_is_memory_too_is_not_taken(self):
        self.assertEqual(self.directory(self.in_memory, storage='/no/such/directory'), self.temporary)
        both = [('/', 'ext4'), (self.temporary, 'tmpfs'), (self.storage, 'tmpfs')]
        self.assertEqual(self.directory(both), self.temporary)

    def test_mounts_that_cannot_be_read_and_windows_keep_the_temporary_directory(self):
        self.assertEqual(self.directory([]), self.temporary)
        self.assertEqual(self.directory(self.in_memory, system='windows'), self.temporary)


@unittest.skipIf(sys.platform == 'win32', 'on Windows the suite makes its temporary directory itself, short of MAX_PATH')
class TemporaryDirectoryTests(LauncherCase):
    def test_what_a_suite_leaves_in_its_temporary_directory_goes_with_it_however_it_ends(self):
        # A suite that crashes runs none of its own cleaning, and what it leaves fills the scratch of the next ones.
        for action in ('exit:0', 'exit:3', 'crash'):
            with self.subTest(action=action):
                self.report.unlink(missing_ok=True)
                status, report, output = self.launch(action)
                self.assertEqual(status == 0, action == 'exit:0', output)
                temporary = pathlib.Path(report['environment']['TMPDIR'])
                self.assertEqual(str(temporary.parent), run_suite.scratch_directory())
                self.assertTrue(temporary.name.startswith('ANtmp-'), temporary.name)
                self.assertTrue(report['left'].startswith(str(temporary)), report['left'])
                self.assertFalse(temporary.exists(), 'the temporary directory was left behind')


class StartTests(LauncherCase):
    def test_a_suite_that_cannot_be_started_fails_and_leaves_no_root(self):
        directory = run_suite.scratch_directory()
        before = {entry for entry in os.listdir(directory) if entry.startswith('AfterNight-Tests-Test_Gone-')}
        result = subprocess.run([sys.executable, str(LAUNCHER), str(self.scratch / 'Test_Gone.exe')],
                                capture_output=True, text=True, check=False)
        after = {entry for entry in os.listdir(directory) if entry.startswith('AfterNight-Tests-Test_Gone-')}
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn('Test_Gone', result.stdout + result.stderr)
        self.assertNotIn('Traceback', result.stdout + result.stderr)
        self.assertEqual(after - before, set(), 'the root was left behind')


class EnvironmentTests(LauncherCase):
    def test_the_suite_is_given_its_root_and_the_environment_it_was_started_with(self):
        status, report, output = self.launch(environment={'AN_FAKE_PASSED': 'kept'})
        self.assertEqual(status, 0, output)
        self.assertEqual(report['environment']['AFTERNIGHT_TEST_STORAGE_ROOT'], report['root'])
        self.assertEqual(report['environment']['AN_FAKE_PASSED'], 'kept')

    def test_the_suite_runs_in_the_directory_it_was_started_in(self):
        directory = self.scratch / 'bin'
        directory.mkdir()
        status, report, output = self.launch(directory=directory)
        self.assertEqual(status, 0, output)
        self.assertEqual(os.path.normcase(report['directory']), os.path.normcase(str(directory)))

    def test_a_results_directory_asks_the_suite_for_its_report_there(self):
        results = self.scratch / 'results'
        results.mkdir()
        status, report, output = self.launch(environment={'AFTERNIGHT_TEST_RESULTS_DIR': str(results)},
                                             arguments=['--gtest_filter=A.*'])
        self.assertEqual(status, 0, output)
        self.assertEqual(report['arguments'],
                         ['--gtest_filter=A.*', '--gtest_output=json:%s' % (results / 'Test_Fake.json')])

    def test_no_results_directory_adds_no_argument(self):
        status, report, output = self.launch(arguments=['--gtest_filter=A.*'])
        self.assertEqual(status, 0, output)
        self.assertEqual(report['arguments'], ['--gtest_filter=A.*'])

    def test_a_run_is_refused_while_baseline_records_are_written(self):
        status, report, output = self.launch(environment={'AFTERNIGHT_WRITE_BASELINE_RECORDS': '1'})
        self.assertNotEqual(status, 0, output)
        self.assertIsNone(report, 'the suite ran')
        self.assertIn('AFTERNIGHT_WRITE_BASELINE_RECORDS', output)

    def test_the_linux_environment_finds_the_runnable_tree_s_libraries(self):
        env = run_suite.suite_environment('/repo/bin/clang/release/Test_X', '/tmp/AfterNight-Tests-Test_X-1',
                                          {'LD_LIBRARY_PATH': '/opt/lib', 'LANG': 'C.UTF-8', 'LC_ALL': 'C.UTF-8'},
                                          system='linux', locales=lambda: [])
        self.assertEqual(env['LD_LIBRARY_PATH'], '/repo/bin/clang/release:/repo/bin/clang/release/lib:/opt/lib')
        self.assertEqual(env['AFTERNIGHT_TEST_STORAGE_ROOT'], '/tmp/AfterNight-Tests-Test_X-1')
        self.assertEqual(env['LC_ALL'], 'C.UTF-8')

    def test_the_linux_environment_takes_a_utf8_character_set_when_the_locale_has_none(self):
        env = run_suite.suite_environment('/repo/bin/clang/release/Test_X', '/tmp/r', {'LC_ALL': 'C', 'LANG': 'C'},
                                          system='linux', locales=lambda: ['C', 'POSIX', 'en_US.utf8'])
        self.assertNotIn('LC_ALL', env)
        self.assertEqual(env['LC_CTYPE'], 'en_US.utf8')
        self.assertEqual(env['LD_LIBRARY_PATH'], '/repo/bin/clang/release:/repo/bin/clang/release/lib')

    def test_the_linux_environment_is_refused_without_any_utf8_locale(self):
        with self.assertRaises(run_suite.LaunchError):
            run_suite.suite_environment('/repo/bin/Test_X', '/tmp/r', {'LANG': 'C'}, system='linux',
                                        locales=lambda: ['C', 'POSIX'])

    def test_the_windows_environment_adds_only_the_root(self):
        env = run_suite.suite_environment('C:/repo/bin/clang-cl/release/Test_X.exe', 'C:/t/r', {'PATH': 'C:/w'},
                                          system='windows', locales=lambda: [])
        self.assertEqual(env, {'PATH': 'C:/w', 'AFTERNIGHT_TEST_STORAGE_ROOT': 'C:/t/r'})


@unittest.skipUnless(sys.platform == 'win32', 'the job object is the Windows launcher\'s')
class JobObjectTests(LauncherCase):
    def test_a_process_the_suite_leaves_behind_is_ended(self):
        status, report, output = self.launch('leave-a-child')
        self.assertEqual(status, 0, output)
        child = report['child']
        deadline = time.monotonic() + 10
        while _alive(child) and time.monotonic() < deadline:
            time.sleep(0.05)
        self.assertFalse(_alive(child), 'the suite\'s child outlived the suite')


class SweepTests(unittest.TestCase):
    def setUp(self):
        self.temp = pathlib.Path(tempfile.mkdtemp(prefix='an-sweep-'))
        self.addCleanup(shutil.rmtree, self.temp, True)

    def entry(self, name, folder=True):
        path = self.temp / name
        if folder:
            path.mkdir()
            (path / 'inside.txt').write_text('x', encoding='utf-8')
        else:
            path.write_text('x', encoding='utf-8')
        return path

    def test_stale_scratch_of_earlier_runs_is_removed_and_nothing_else(self):
        stale = [self.entry('AfterNight-Tests-Test_EngineCore-abc'), self.entry('ANtmp-12'),
                 self.entry('afternight_codec_test_9'), self.entry('Test_ImageIntegration-a1b2c3'),
                 self.entry('AfterNightStackInput-1.andump', folder=False)]
        kept = [self.entry('Test_Unknown-a1b2c3'), self.entry('SomeoneElse'), self.entry('Test_ImageIntegration')]
        removed = run_suite.sweep(self.temp, ['Test_ImageIntegration', 'Test_EngineCore'], hours=6,
                                  now=time.time() + 7 * 3600)
        self.assertEqual(removed, len(stale))
        for path in stale:
            self.assertFalse(path.exists(), path)
        for path in kept:
            self.assertTrue(path.exists(), path)

    def test_scratch_younger_than_the_limit_is_kept(self):
        fresh = self.entry('AfterNight-Tests-Test_EngineCore-abc')
        self.assertEqual(run_suite.sweep(self.temp, [], hours=6, now=time.time() + 5 * 3600), 0)
        self.assertTrue(fresh.exists())

    def test_the_sweep_runs_from_the_command_line(self):
        fresh = self.entry('AfterNight-Tests-Test_EngineCore-abc')
        result = subprocess.run([sys.executable, str(LAUNCHER), '--sweep', '--directory', str(self.temp),
                                 '--suite', 'Test_EngineCore', '--suite', 'Test_EngineImage'],
                                capture_output=True, text=True, check=False)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('scratch', result.stdout)
        self.assertTrue(fresh.exists())


if __name__ == '__main__':
    unittest.main()
