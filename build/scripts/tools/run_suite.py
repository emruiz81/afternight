# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Runs one test executable the way the sweep runs every suite: the launcher CTest starts each suite through.

    python build/scripts/tools/run_suite.py [--suite <name>] <executable> [arguments...]
    python build/scripts/tools/run_suite.py --sweep [--directory <dir>] [--hours <n>] [--suite <name>]...

The CMake build registers every `Test_*` executable as one CTest test and names this script as its launcher
(cmake/AfterNightTesting.cmake), so CTest runs `run_suite.py <executable> [arguments]` in the executable's own
directory. Around that one run it does what a suite needs and what the test-isolation policy requires:

1. It refuses to run while AFTERNIGHT_WRITE_BASELINE_RECORDS is set: a sweep compares the recorded expectations, and
   with that variable every record case would write and compare nothing.
2. It makes the suite's storage root, a new folder `AfterNight-Tests-<suite>-<random>` directly under the scratch
   directory, and hands it over as AFTERNIGHT_TEST_STORAGE_ROOT, so nothing the suite writes reaches the production
   storage tree. The root is short on purpose: the stacking fixtures nest deep enough that a root much longer than
   about ninety characters takes their paths past MAX_PATH on Windows. The scratch directory is the temporary one, but
   on Linux, where that is memory and nobody named it (TMPDIR), it is /var/tmp: the extension suites write several
   gigabytes, a distribution bounds what one user may hold in a /tmp that is memory, and past the bound every suite
   that writes fails, whatever it tests.
3. On Linux it gives the suite a temporary directory of its own there, `ANtmp-<random>`, as TMPDIR, so that what a
   suite leaves is removed after it even when it crashed and cleaned nothing. On Windows, where each folder more is
   taken from MAX_PATH, the suite makes its own.
4. On Linux it puts the executable's directory and its `lib/` ahead of LD_LIBRARY_PATH, where the suites find the
   runtime the deployment put there, and gives the suite a UTF-8 character set if the locale names none. On Windows
   it starts the suite inside a job object that ends every process the suite leaves behind once the suite exits: a
   stranded extension host once kept a product DLL open and broke every link after it.
5. When AFTERNIGHT_TEST_RESULTS_DIR is set it asks the suite for its Google Test report there, as `<suite>.json`.
6. It runs the suite, then removes the root and the temporary directory it made. One that cannot be removed fails the
   test, whatever the suite said, because a scratch folder left behind is a policy breach the next run would not see.
7. It exits with the suite's own status.

`--sweep` removes the scratch earlier runs left in the temporary directory, and in the scratch directory where that is
another, when they were stopped: the folders and files the suites and these runs name, untouched for `--hours` (six by
default) so a run in progress is never swept from under itself. The build registers it as the test `stale-scratch`, the fixture every suite requires,
so it runs once before the suites and not at all when only checks are run.

Tests: build/scripts/tools/run_suite_test.py
"""

from __future__ import annotations

import argparse
import fnmatch
import os
import shutil
import stat
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import linux_measurement  # noqa: E402

# What a run, a suite or a fixture leaves directly in the temporary directory, by name; a suite's own QTemporaryDir
# roots are swept by `<suite>-*` for the suites named, and only those, because a bare `Test_*` would reach every other
# program's files in a directory they share.
SCRATCH_PATTERNS = (
    'AfterNight-Tests-*', 'AfterNight-Test_*', 'ANtmp-*', 'AfterNight_drizztmp', 'AfterNight_calibrated_stack_spill_*',
    'AfterNightStackInput-*.andump', 'afternight_test_executor', 'afternight_test_partial_success',
    'afternight_calibration_tests', 'afternight-mock-tests', 'afternight-process-framework-tests*',
    'afternight-extension-host', 'afternight-extension-manager-page-tests', 'an_extension_runtime_test_*',
    'an_shared_buffer_test_*', 'afternight_gaia_catalog_*', 'afternight_codec_test_*',
    'afternight_test_reconfigured.log', 'afternight_extension_host_manager_tests.log',
)

STALE_HOURS = 6

# Where Linux keeps temporary files on storage, whatever holds its temporary directory.
STORAGE_SCRATCH = '/var/tmp'

# The variables that name the temporary directory: one that is set is the person's choice.
TEMPORARY_VARIABLES = ('TMPDIR', 'TEMP', 'TMP')


class LaunchError(Exception):
    """A suite this launcher cannot start as the policy requires."""


def suite_name(executable):
    """A suite's name: its executable's, without the directory or the extension."""
    return os.path.splitext(os.path.basename(executable))[0]


def scratch_directory(environ=None, system=None, temporary=None, mounts=None, storage=STORAGE_SCRATCH):
    """The directory the suites' scratch is made in: the temporary one, unless that is memory, nobody named it and
    the system's directory for temporary files on storage can be written."""
    environ = os.environ if environ is None else environ
    system = system or ('windows' if sys.platform == 'win32' else 'linux')
    temporary = temporary or tempfile.gettempdir()
    if system == 'windows' or any(environ.get(name) for name in TEMPORARY_VARIABLES):
        return temporary
    mounts = linux_measurement.readMounts() if mounts is None else mounts

    def is_memory(directory):
        return (linux_measurement.filesystemOf(os.path.realpath(directory), mounts)
                in linux_measurement.MEMORY_FILESYSTEMS)

    if is_memory(temporary) and os.path.isdir(storage) and os.access(storage, os.W_OK | os.X_OK) \
            and not is_memory(storage):
        return storage
    return temporary


def _utf8(value):
    normalized = value.replace('-', '').replace('_', '').replace('.', '').upper()
    return 'UTF8' in normalized


def _installed_locales():
    try:
        result = subprocess.run(['locale', '-a'], capture_output=True, text=True, check=False)
    except OSError:
        return []
    return result.stdout.split()


def suite_environment(executable, root, environ, system=None, locales=_installed_locales, temporary=None):
    """The environment a suite runs with: the one the launcher was given, the storage root, the temporary directory made
    for it if one was, and on Linux the runnable tree's libraries and a UTF-8 character set."""
    system = system or ('windows' if sys.platform == 'win32' else 'linux')
    env = dict(environ)
    env['AFTERNIGHT_TEST_STORAGE_ROOT'] = root
    if temporary is not None:
        env['TMPDIR'] = temporary
    if system == 'windows':
        return env
    directory = os.path.dirname(executable)
    paths = [directory, directory + '/lib']
    if env.get('LD_LIBRARY_PATH'):
        paths.append(env['LD_LIBRARY_PATH'])
    env['LD_LIBRARY_PATH'] = ':'.join(paths)
    # The character set a process takes is the first of these that is set.
    current = next((env[name] for name in ('LC_ALL', 'LC_CTYPE', 'LANG') if env.get(name)), '')
    if not _utf8(current):
        chosen = next((name for name in locales() if _utf8(name)), None)
        if chosen is None:
            raise LaunchError('no UTF-8 locale is installed; the suites require a UTF-8 character set')
        env.pop('LC_ALL', None)
        env['LC_CTYPE'] = chosen
    return env


def results_arguments(name, environ):
    """The argument that asks a suite for its Google Test report, when the run gathers them."""
    directory = environ.get('AFTERNIGHT_TEST_RESULTS_DIR')
    if not directory:
        return []
    return ['--gtest_output=json:%s' % os.path.join(directory, name + '.json')]


def _long_path(path):
    """A Windows path the file system takes past MAX_PATH: whole, with backslashes, after the \\\\?\\ prefix."""
    if sys.platform != 'win32':
        return path
    path = os.path.abspath(path).replace('/', '\\')
    return path if path.startswith('\\\\?\\') else '\\\\?\\' + path


def _clear_read_only(function, path, _error):
    # A suite may leave a read-only file in its own scratch; it is removed like any other.
    os.chmod(path, stat.S_IWRITE | stat.S_IREAD)
    function(path)


def _remove_tree(path):
    if sys.version_info >= (3, 12):
        shutil.rmtree(_long_path(path), onexc=_clear_read_only)
    else:
        shutil.rmtree(_long_path(path), onerror=_clear_read_only)


def remove_root(root):
    """Removes a folder this launcher made for a suite; returns whether it is gone."""
    try:
        _remove_tree(root)
    except OSError:
        pass
    return not os.path.exists(root)


# --- the Windows job object --------------------------------------------------------------------------------------------


def _windows_run(command, env):
    """Runs a command in a job object that ends whatever it leaves running once it exits; returns its status."""
    import ctypes
    from ctypes import wintypes

    kernel32 = ctypes.WinDLL('kernel32', use_last_error=True)
    kernel32.CreateJobObjectW.restype = wintypes.HANDLE
    kernel32.CreateJobObjectW.argtypes = (wintypes.LPVOID, wintypes.LPCWSTR)
    kernel32.SetInformationJobObject.argtypes = (wintypes.HANDLE, ctypes.c_int, wintypes.LPVOID, wintypes.DWORD)
    kernel32.AssignProcessToJobObject.argtypes = (wintypes.HANDLE, wintypes.HANDLE)
    kernel32.TerminateJobObject.argtypes = (wintypes.HANDLE, wintypes.UINT)
    kernel32.CloseHandle.argtypes = (wintypes.HANDLE,)
    kernel32.CreateToolhelp32Snapshot.restype = wintypes.HANDLE
    kernel32.CreateToolhelp32Snapshot.argtypes = (wintypes.DWORD, wintypes.DWORD)
    kernel32.OpenThread.restype = wintypes.HANDLE
    kernel32.OpenThread.argtypes = (wintypes.DWORD, wintypes.BOOL, wintypes.DWORD)
    kernel32.ResumeThread.argtypes = (wintypes.HANDLE,)

    class IoCounters(ctypes.Structure):
        _fields_ = [(name, ctypes.c_ulonglong) for name in ('read_operations', 'write_operations', 'other_operations',
                                                            'read_bytes', 'write_bytes', 'other_bytes')]

    class BasicLimits(ctypes.Structure):
        _fields_ = [('per_process_user_time', ctypes.c_longlong), ('per_job_user_time', ctypes.c_longlong),
                    ('limit_flags', wintypes.DWORD), ('minimum_working_set', ctypes.c_size_t),
                    ('maximum_working_set', ctypes.c_size_t), ('active_process_limit', wintypes.DWORD),
                    ('affinity', ctypes.c_size_t), ('priority_class', wintypes.DWORD),
                    ('scheduling_class', wintypes.DWORD)]

    class ExtendedLimits(ctypes.Structure):
        _fields_ = [('basic', BasicLimits), ('io', IoCounters), ('process_memory_limit', ctypes.c_size_t),
                    ('job_memory_limit', ctypes.c_size_t), ('peak_process_memory_used', ctypes.c_size_t),
                    ('peak_job_memory_used', ctypes.c_size_t)]

    class ThreadEntry(ctypes.Structure):
        _fields_ = [('size', wintypes.DWORD), ('usage', wintypes.DWORD), ('thread', wintypes.DWORD),
                    ('owner', wintypes.DWORD), ('base_priority', wintypes.LONG), ('delta_priority', wintypes.LONG),
                    ('flags', wintypes.DWORD)]

    job_object_extended_limit_information = 9
    kill_on_job_close = 0x2000
    create_suspended = 0x4
    snapshot_threads = 0x4
    thread_suspend_resume = 0x2

    job = kernel32.CreateJobObjectW(None, None)
    if not job:
        raise LaunchError('a job object cannot be made for the suite (error %d)' % ctypes.get_last_error())
    try:
        limits = ExtendedLimits()
        limits.basic.limit_flags = kill_on_job_close
        if not kernel32.SetInformationJobObject(job, job_object_extended_limit_information, ctypes.byref(limits),
                                                ctypes.sizeof(limits)):
            raise LaunchError('the suite\'s job object cannot be set to end its processes (error %d)'
                              % ctypes.get_last_error())
        # Started suspended and placed in the job before its first instruction, so nothing it starts escapes the job.
        process = subprocess.Popen(command, env=env, creationflags=create_suspended)
        if not kernel32.AssignProcessToJobObject(job, int(process._handle)):
            error = ctypes.get_last_error()
            process.kill()
            process.wait()
            raise LaunchError('the suite cannot be placed in its job object (error %d)' % error)
        snapshot = kernel32.CreateToolhelp32Snapshot(snapshot_threads, 0)
        resumed = False
        try:
            entry = ThreadEntry()
            entry.size = ctypes.sizeof(entry)
            more = kernel32.Thread32First(snapshot, ctypes.byref(entry))
            while more:
                if entry.owner == process.pid:
                    thread = kernel32.OpenThread(thread_suspend_resume, False, entry.thread)
                    if thread:
                        resumed = kernel32.ResumeThread(thread) != 0xFFFFFFFF or resumed
                        kernel32.CloseHandle(thread)
                more = kernel32.Thread32Next(snapshot, ctypes.byref(entry))
        finally:
            kernel32.CloseHandle(snapshot)
        if not resumed:
            process.kill()
            process.wait()
            raise LaunchError('the suite was started and could not be resumed')
        status = process.wait()
        kernel32.TerminateJobObject(job, 1)
        return status
    finally:
        kernel32.CloseHandle(job)


def run(command, env):
    """Runs the suite; returns its exit status."""
    if sys.platform == 'win32':
        return _windows_run(command, env)
    return subprocess.run(command, env=env, check=False).returncode


def launch(command, name=None, environ=None, stream=None):
    """Everything the launcher does around one suite; returns the exit status."""
    environ = dict(os.environ if environ is None else environ)
    stream = stream or sys.stdout
    if environ.get('AFTERNIGHT_WRITE_BASELINE_RECORDS'):
        print('AFTERNIGHT_WRITE_BASELINE_RECORDS is set: a sweep compares the records and writes none. Unset it and '
              'run again.', file=stream)
        return 2
    name = name or suite_name(command[0])
    directory = scratch_directory(environ)
    root = tempfile.mkdtemp(prefix='AfterNight-Tests-%s-' % name, dir=directory)
    temporary = None if sys.platform == 'win32' else tempfile.mkdtemp(prefix='ANtmp-', dir=directory)
    try:
        env = suite_environment(command[0], root, environ, temporary=temporary)
        status = run(list(command) + results_arguments(name, environ), env)
    except (LaunchError, OSError) as error:
        print('%s cannot be run: %s' % (name, error), file=stream)
        status = 1
    if not remove_root(root):
        print('Failed to remove test storage root: %s' % root, file=stream)
        status = status or 1
    if temporary is not None and not remove_root(temporary):
        print('Failed to remove the suite\'s temporary directory: %s' % temporary, file=stream)
        status = status or 1
    return status


# --- the stale-scratch sweep -------------------------------------------------------------------------------------------


def sweep(directory, suites, hours=STALE_HOURS, now=None):
    """Removes what earlier runs left in `directory` and nobody has touched for `hours`; returns how many entries."""
    cutoff = (time.time() if now is None else now) - hours * 3600
    patterns = list(SCRATCH_PATTERNS) + ['%s-*' % suite for suite in suites]
    removed = 0
    for entry in os.scandir(directory):
        if not any(fnmatch.fnmatchcase(entry.name, pattern) for pattern in patterns):
            continue
        try:
            details = entry.stat(follow_symlinks=False)
        except OSError:
            continue
        if details.st_mtime > cutoff or details.st_ctime > cutoff:
            continue
        path = entry.path
        try:
            if entry.is_dir(follow_symlinks=False):
                _remove_tree(path)
            else:
                os.chmod(path, stat.S_IWRITE | stat.S_IREAD)
                os.remove(path)
        except OSError:
            pass
        if not os.path.lexists(path):
            removed += 1
    return removed


def main(argv=None, stream=None):
    stream = stream or sys.stdout
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n', 1)[0])
    parser.add_argument('--suite', action='append', default=[],
                        help='the suite\'s name, when it is not its executable\'s; with --sweep, a suite whose own '
                             'scratch folders are swept (repeatable)')
    parser.add_argument('--sweep', action='store_true', help='remove the stale scratch of earlier runs and exit')
    parser.add_argument('--directory', default=None, help='with --sweep, the one directory swept (the temporary and the scratch one)')
    parser.add_argument('--hours', type=float, default=STALE_HOURS, help='with --sweep, the age of what is stale')
    parser.add_argument('command', nargs=argparse.REMAINDER, help='the suite executable and its arguments')
    options = parser.parse_args(argv)
    if options.sweep:
        directories = [options.directory] if options.directory else [tempfile.gettempdir(), scratch_directory()]
        for directory in dict.fromkeys(directories):
            removed = sweep(directory, options.suite, options.hours)
            if removed:
                print('Reclaimed %d stale AfterNight test scratch entries from %s' % (removed, directory), file=stream)
            else:
                print('No AfterNight test scratch older than %gh to reclaim in %s' % (options.hours, directory),
                      file=stream)
        return 0
    if not options.command:
        parser.error('name the suite executable to run')
    if len(options.suite) > 1:
        parser.error('a suite has one name')
    return launch(options.command, options.suite[0] if options.suite else None, stream=stream)


if __name__ == '__main__':
    sys.exit(main())
