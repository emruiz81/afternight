# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for run_fuzz_campaign.

Run with:
    python build/scripts/tools/run_fuzz_campaign_test.py

Most cases write a throwaway registry and a throwaway configured tree, so the suite needs nothing from
the real repository. The last few read the repository's own registry, because a runner that only ever
agrees with a synthetic registry proves nothing about the campaign that is actually run.

The target-running half is covered with a stand-in executable rather than a real fuzz target: what
this module decides is which targets run, with which budget, in which storage, and what a nonzero
exit means - none of which needs a real fuzzer, and all of which would be untestable behind one.
"""

from __future__ import annotations

import io
import os
import pathlib
import shutil
import stat
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import windows_toolchain  # noqa: E402
import cmake_tree_fixture as fixture  # noqa: E402
import run_fuzz_campaign as campaign  # noqa: E402


REGISTRY = ('# a comment\n'
            '\n'
            'Fuzz_EngineDescriptor   iterations=100  seconds=5\n'
            'Fuzz_EngineCodec        iterations=10   seconds=9\n')


class RegistryTests(unittest.TestCase):
    def setUp(self):
        self.root = pathlib.Path(tempfile.mkdtemp(prefix='an-fuzz-test-'))
        self.addCleanup(shutil.rmtree, self.root, True)

    def write(self, text):
        path = self.root / 'fuzz_targets.txt'
        path.write_text(text, encoding='utf-8')
        return path

    def test_a_consumer_target_is_a_fuzz_target(self):
        targets = campaign.read_registry(self.write(REGISTRY + 'Fuzz_ConsumerProtocol iterations=10 seconds=5\n'))
        self.assertEqual(targets[-1].name, 'Fuzz_ConsumerProtocol')

    def test_a_name_of_neither_family_is_refused(self):
        with self.assertRaises(campaign.RegistryError):
            campaign.read_registry(self.write('Fuzz_Other iterations=10 seconds=5\n'))

    def test_reads_names_and_budgets_in_order(self):
        targets = campaign.read_registry(self.write(REGISTRY))
        self.assertEqual([target.name for target in targets], ['Fuzz_EngineDescriptor', 'Fuzz_EngineCodec'])
        self.assertEqual(targets[0].iterations, 100)
        self.assertEqual(targets[1].seconds, 9)

    def test_an_empty_registry_is_refused(self):
        """A campaign that runs nothing must not be able to report a pass."""
        with self.assertRaises(campaign.RegistryError):
            campaign.read_registry(self.write('# nothing here\n'))

    def test_a_name_that_is_not_a_fuzz_target_is_refused(self):
        with self.assertRaises(campaign.RegistryError):
            campaign.read_registry(self.write('Test_EngineCore iterations=1 seconds=1\n'))

    def test_a_duplicate_name_is_refused(self):
        with self.assertRaises(campaign.RegistryError):
            campaign.read_registry(self.write(REGISTRY + 'Fuzz_EngineCodec iterations=1 seconds=1\n'))

    def test_a_missing_budget_is_refused(self):
        with self.assertRaises(campaign.RegistryError):
            campaign.read_registry(self.write('Fuzz_EngineCodec iterations=10\n'))

    def test_a_budget_of_nothing_is_refused(self):
        with self.assertRaises(campaign.RegistryError):
            campaign.read_registry(self.write('Fuzz_EngineCodec iterations=0 seconds=1\n'))

    def test_an_unknown_field_is_refused(self):
        with self.assertRaises(campaign.RegistryError):
            campaign.read_registry(self.write('Fuzz_EngineCodec iterations=1 seconds=1 rounds=4\n'))

    def test_a_budget_that_is_not_a_number_is_refused(self):
        with self.assertRaises(campaign.RegistryError):
            campaign.read_registry(self.write('Fuzz_EngineCodec iterations=many seconds=1\n'))

    def test_scaling_never_empties_a_budget(self):
        target = campaign.Target('Fuzz_EngineCodec', 10, 10).scaled(0.0001)
        self.assertEqual((target.iterations, target.seconds), (1, 1))


class CheckTests(unittest.TestCase):
    """The check over configured trees, stood in for: one tree, build/cmake/fixture, making what `self.made` names, as
    its File API reply would list it, or none at all."""

    def setUp(self):
        self.root = pathlib.Path(tempfile.mkdtemp(prefix='an-fuzz-check-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        self.registry = self.root / 'fuzz_targets.txt'
        self.registry.write_text(REGISTRY, encoding='utf-8')
        self.made = set()
        self.configured = True
        patcher = mock.patch.object(
            campaign.build_graph, 'cmake_tree_targets',
            lambda repo_root: [('build/cmake/fixture', set(self.made))] if self.configured else [])
        patcher.start()
        self.addCleanup(patcher.stop)

    def make(self, *names):
        self.made.update(names)

    def run_check(self):
        stream = io.StringIO()
        code = campaign.check(self.root, self.registry, stream)
        return code, stream.getvalue()

    def test_a_tree_that_defines_exactly_the_registered_targets_passes(self):
        self.make('Fuzz_EngineDescriptor', 'Fuzz_EngineCodec')
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def test_a_registered_target_no_tree_makes_fails(self):
        self.make('Fuzz_EngineDescriptor')
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('Fuzz_EngineCodec is registered', output)

    def test_a_target_a_tree_makes_that_the_registry_does_not_run_fails(self):
        """A target nobody runs looks like coverage, which is worse than a target that is missing."""
        self.make('Fuzz_EngineDescriptor', 'Fuzz_EngineCodec', 'Fuzz_EngineMetadata')
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('Fuzz_EngineMetadata is made but the registry does not run it', output)

    def test_other_targets_of_the_tree_are_not_fuzz_targets(self):
        self.make('Fuzz_EngineDescriptor', 'Fuzz_EngineCodec', 'Test_EngineCore')
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def test_an_unconfigured_checkout_checks_the_registry_alone(self):
        self.configured = False
        code, output = self.run_check()
        self.assertEqual(code, 0, output)
        self.assertIn('no configured tree was found', output)

    def test_a_tree_with_no_fuzz_target_at_all_fails(self):
        """The opposite of an unconfigured checkout, and it must not be mistaken for one."""
        self.make('Test_EngineCore')
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('is registered but no configured tree makes it', output)

    def test_an_unusable_registry_fails(self):
        self.registry.write_text('Fuzz_EngineCodec\n', encoding='utf-8')
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('not usable', output)


STAND_IN_SUFFIX = '.bat' if os.name == 'nt' else ''


def write_stand_in(path, exit_code):
    """A program that prints its arguments and exits with a stated code.

    @param path where to write it.
    @param exit_code what it exits with.
    """
    if os.name == 'nt':
        path.write_text('@echo off\r\necho stand-in %*\r\nexit /b {}\r\n'.format(exit_code), encoding='utf-8')
    else:
        path.write_text('#!/bin/sh\necho "stand-in $@"\nexit {}\n'.format(exit_code), encoding='utf-8')
        path.chmod(path.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)


class RunTests(unittest.TestCase):
    """What running a campaign does, with stand-ins in place of the real targets."""

    def setUp(self):
        self.root = pathlib.Path(tempfile.mkdtemp(prefix='an-fuzz-run-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        self.registry = self.root / 'fuzz_targets.txt'
        self.registry.write_text(REGISTRY, encoding='utf-8')
        self.binaries = campaign.binary_directory(self.root, 'release')
        self.binaries.mkdir(parents=True)
        # Windows will not execute a file named `.exe` that is not one, and a test cannot produce a
        # real executable. What these cases are about is which targets run, with which budget and
        # what a nonzero exit means, so the spelling of the path is stood aside here and checked on
        # its own in BinaryPathTests.
        original = campaign.binary_path
        campaign.binary_path = lambda directory, name, config: directory / (name + STAND_IN_SUFFIX)
        self.addCleanup(setattr, campaign, 'binary_path', original)

    def stand_in(self, name, exit_code=0):
        write_stand_in(self.binaries / (name + STAND_IN_SUFFIX), exit_code)

    def run_campaign(self, *extra):
        stream = io.StringIO()
        code = campaign.main(['--repo-root', str(self.root), '--registry', str(self.registry),
                              '--storage-root', str(self.root / 'storage'),
                              '--artifacts', str(self.root / 'artifacts')] + list(extra), stream)
        return code, stream.getvalue()

    def test_a_campaign_keeps_its_own_files_under_the_build_directory(self):
        """With neither directory named, the storage and the artifacts are the campaigns' own, beside the trees."""
        self.stand_in('Fuzz_EngineDescriptor')
        self.stand_in('Fuzz_EngineCodec')
        stream = io.StringIO()
        code = campaign.main(['--repo-root', str(self.root), '--registry', str(self.registry)], stream)
        self.assertEqual(code, 0, stream.getvalue())
        self.assertTrue((self.root / 'build' / 'campaigns' / 'fuzz-storage').is_dir())
        self.assertTrue((self.root / 'build' / 'campaigns' / 'fuzz-artifacts').is_dir())
        self.assertEqual(sorted(entry.name for entry in self.root.iterdir()),
                         ['bin', 'build', self.registry.name])

    def test_every_target_running_passes(self):
        self.stand_in('Fuzz_EngineDescriptor')
        self.stand_in('Fuzz_EngineCodec')
        code, output = self.run_campaign()
        self.assertEqual(code, 0, output)
        self.assertIn('evaluated its whole budget', output)

    def test_a_target_that_did_not_come_back_fails_the_campaign(self):
        self.stand_in('Fuzz_EngineDescriptor')
        self.stand_in('Fuzz_EngineCodec', exit_code=3)
        code, output = self.run_campaign()
        self.assertEqual(code, 1)
        self.assertIn('Fuzz_EngineCodec did not come back: exit 3', output)

    def test_the_budget_reaches_the_target(self):
        self.stand_in('Fuzz_EngineDescriptor')
        self.stand_in('Fuzz_EngineCodec')
        code, output = self.run_campaign('--seed', '7')
        self.assertEqual(code, 0, output)
        self.assertIn('--iterations 100', output)
        self.assertIn('--max-seconds 5', output)
        self.assertIn('--seed 7', output)

    def test_a_scaled_run_says_it_is_not_the_campaign(self):
        self.stand_in('Fuzz_EngineDescriptor')
        self.stand_in('Fuzz_EngineCodec')
        code, output = self.run_campaign('--scale', '0.01')
        self.assertEqual(code, 0, output)
        self.assertIn('is not the campaign', output)
        self.assertIn('--iterations 1', output)

    def test_a_missing_binary_fails_the_campaign(self):
        code, output = self.run_campaign()
        self.assertEqual(code, 1)
        self.assertIn('MISSING', output)

    def test_an_unregistered_target_is_refused(self):
        code, output = self.run_campaign('--target', 'Fuzz_EngineNothing')
        self.assertEqual(code, 2)
        self.assertIn('not registered', output)


def write_libfuzzer_stand_in(path, lines, exit_code=0, variable=None):
    """A program that says it was linked with libFuzzer, prints what a libFuzzer run prints and exits.

    @param path where to write it.
    @param lines what it prints, one line each.
    @param exit_code what it exits with.
    @param variable an environment variable it prints first as `<name>=<value>`, so a case can read what it was given.
    """
    marker = campaign.LIBFUZZER_ENTRY.decode('ascii')
    if os.name == 'nt':
        body = ''.join('echo {}\r\n'.format(line) for line in lines)
        if variable:
            body = 'echo {0}=%{0}%\r\n'.format(variable) + body
        path.write_text('@echo off\r\nrem {}\r\necho stand-in %*\r\n{}exit /b {}\r\n'.format(marker, body, exit_code),
                        encoding='utf-8')
    else:
        body = ''.join("echo '{}'\n".format(line) for line in lines)
        if variable:
            body = 'echo "{0}=${0}"\n'.format(variable) + body
        path.write_text('#!/bin/sh\n# {}\necho "stand-in $@"\n{}exit {}\n'.format(marker, body, exit_code),
                        encoding='utf-8')
        path.chmod(path.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)


SEEING_RUN = ('INFO: Loaded 3 modules   (5123 inline 8-bit counters): 5123 [0x1, 0x2), ',
              'stat::number_of_executed_units: 81234',
              'stat::new_units_added: 214')
BLIND_RUN = ('INFO: Loaded 1 modules   (39 inline 8-bit counters): 39 [0x1, 0x2), ',
             'WARNING: no interesting inputs were found so far. Is the code instrumented for coverage?',
             'stat::number_of_executed_units: 21107782',
             'stat::new_units_added: 0')


class LibFuzzerRunTests(unittest.TestCase):
    """The instrumented half: what the runner refuses before running and what it reads off each run.

    The defect these hold is a campaign that ran blind: the targets were linked with libFuzzer and the libraries they
    hand an input to carried no coverage counter, so every target kept a corpus of one byte and the run read clean.
    """

    def setUp(self):
        self.root = pathlib.Path(tempfile.mkdtemp(prefix='an-libfuzzer-run-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        self.registry = self.root / 'fuzz_targets.txt'
        self.registry.write_text(REGISTRY, encoding='utf-8')
        self.build = pathlib.Path(fixture.materialize(str(self.root)))
        fixture.set_cache(str(self.build), 'AFTERNIGHT_FUZZ', 'ON')
        self.binaries = self.root / 'bin' / 'fixture' / 'release'
        self.binaries.mkdir(parents=True, exist_ok=True)
        self.corpus = self.root / 'corpus'
        for name in ('Fuzz_EngineDescriptor', 'Fuzz_EngineCodec'):
            (self.corpus / name).mkdir(parents=True)
            (self.corpus / name / 'seed-0').write_bytes(b'seed')
        original = campaign.binary_path
        campaign.binary_path = lambda directory, name, config: directory / (name + STAND_IN_SUFFIX)
        self.addCleanup(setattr, campaign, 'binary_path', original)

    def library(self, name, instrumented=True):
        """One shared library of the product beside the targets, with or without the generation's markers."""
        spelled = (name + '.dll') if os.name == 'nt' else ('lib' + name + '.so')
        markers = b''.join(campaign.COVERAGE_MARKERS) if instrumented else b'__asan_init'
        (self.binaries / spelled).write_bytes(b'\x7fELF' + markers + b'\0')

    def target(self, name, lines=SEEING_RUN, exit_code=0, variable=None):
        write_libfuzzer_stand_in(self.binaries / (name + STAND_IN_SUFFIX), lines, exit_code, variable)

    def run_campaign(self, *extra):
        stream = io.StringIO()
        code = campaign.main(['--repo-root', str(self.root), '--registry', str(self.registry),
                              '--storage-root', str(self.root / 'storage'),
                              '--artifacts', str(self.root / 'artifacts'),
                              '--libfuzzer', '--corpus', str(self.corpus), '--cmake', str(self.build)] + list(extra),
                             stream)
        return code, stream.getvalue()

    def test_targets_that_see_their_libraries_pass_and_report_what_they_found(self):
        self.library('AfterNightEngine')
        self.target('Fuzz_EngineDescriptor')
        self.target('Fuzz_EngineCodec')
        code, output = self.run_campaign()
        self.assertEqual(code, 0, output)
        self.assertIn('3 modules', output)
        self.assertIn('214 new', output)

    def test_a_library_without_coverage_counters_is_refused_before_anything_runs(self):
        self.library('AfterNightEngine', instrumented=False)
        self.target('Fuzz_EngineDescriptor')
        self.target('Fuzz_EngineCodec')
        code, output = self.run_campaign()
        self.assertEqual(code, 2, output)
        self.assertIn('carries no coverage instrumentation', output)
        self.assertNotIn('stand-in', output)

    def test_no_library_beside_the_targets_is_refused(self):
        self.target('Fuzz_EngineDescriptor')
        self.target('Fuzz_EngineCodec')
        code, output = self.run_campaign()
        self.assertEqual(code, 2, output)
        self.assertIn('no library of this product', output)

    def test_a_target_the_standalone_driver_was_built_into_is_refused(self):
        self.library('AfterNightEngine')
        self.target('Fuzz_EngineDescriptor')
        write_stand_in(self.binaries / ('Fuzz_EngineCodec' + STAND_IN_SUFFIX), 0)
        code, output = self.run_campaign()
        self.assertEqual(code, 2, output)
        self.assertIn('Fuzz_EngineCodec is not linked with libFuzzer', output)

    def test_a_run_that_says_it_is_blind_fails(self):
        self.library('AfterNightEngine')
        self.target('Fuzz_EngineDescriptor')
        self.target('Fuzz_EngineCodec', lines=BLIND_RUN)
        code, output = self.run_campaign()
        self.assertEqual(code, 1, output)
        self.assertIn('Fuzz_EngineCodec ran blind', output)

    def test_a_run_whose_libraries_reported_no_counters_fails(self):
        self.library('AfterNightEngine')
        self.target('Fuzz_EngineDescriptor')
        self.target('Fuzz_EngineCodec', lines=('INFO: Loaded 1 modules   (39 inline 8-bit counters): 39 [0x1, 0x2), ',
                                               'stat::new_units_added: 3'))
        code, output = self.run_campaign()
        self.assertEqual(code, 1, output)
        self.assertIn('Fuzz_EngineCodec ran blind', output)

    def test_a_crash_fails_the_campaign_and_names_where_its_input_is(self):
        self.library('AfterNightEngine')
        self.target('Fuzz_EngineDescriptor')
        self.target('Fuzz_EngineCodec', exit_code=77)
        code, output = self.run_campaign()
        self.assertEqual(code, 1, output)
        self.assertIn('Fuzz_EngineCodec did not come back: exit 77', output)

    def test_a_targets_own_output_goes_to_its_log_and_not_into_the_report(self):
        """A library that warns on every input fills gigabytes in a target's fifteen minutes. A runner that held a
        target's whole output to read its figures from would pass that peak to the next target it started, and
        libFuzzer's resident limit would stop that one before its first input."""
        self.library('AfterNightEngine')
        self.target('Fuzz_EngineDescriptor')
        chatter = 'Warning: Directory Thumbnail, entry 0x0103 has unknown Exif (TIFF) type 99; setting type size 1.'
        self.target('Fuzz_EngineCodec', lines=(chatter,) * 3 + SEEING_RUN)
        code, output = self.run_campaign()
        self.assertEqual(code, 0, output)
        self.assertNotIn(chatter, output)
        self.assertIn('214 new', output)
        log = self.root / 'artifacts' / 'Fuzz_EngineCodec' / 'libfuzzer.log'
        self.assertEqual(log.read_text(encoding='utf-8').count(chatter), 3)
        self.assertIn(str(log), output)

    def test_a_crash_reports_the_end_of_what_the_target_printed(self):
        self.library('AfterNightEngine')
        self.target('Fuzz_EngineDescriptor')
        self.target('Fuzz_EngineCodec', lines=('==7==ERROR: AddressSanitizer: heap-use-after-free on address 0x1',
                                               'SUMMARY: AddressSanitizer: heap-use-after-free'), exit_code=1)
        code, output = self.run_campaign()
        self.assertEqual(code, 1, output)
        self.assertIn('heap-use-after-free on address 0x1', output)

    def test_undefined_behaviour_stops_a_target_as_a_crash_does(self):
        """The generation's flags let the undefined-behaviour sanitizer print a report and go on, so a target that
        overflowed came back clean and its input was not kept; halted, the report is a crash with its input."""
        self.library('AfterNightEngine')
        self.target('Fuzz_EngineDescriptor')
        self.target('Fuzz_EngineCodec', variable='UBSAN_OPTIONS')
        original = os.environ.pop('UBSAN_OPTIONS', None)
        if original is not None:
            self.addCleanup(os.environ.__setitem__, 'UBSAN_OPTIONS', original)
        code, output = self.run_campaign()
        self.assertEqual(code, 0, output)
        log = self.root / 'artifacts' / 'Fuzz_EngineCodec' / 'libfuzzer.log'
        self.assertIn('UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1', log.read_text(encoding='utf-8'))

    def test_the_callers_own_undefined_behaviour_options_are_kept(self):
        self.library('AfterNightEngine')
        self.target('Fuzz_EngineDescriptor')
        self.target('Fuzz_EngineCodec', variable='UBSAN_OPTIONS')
        original = os.environ.get('UBSAN_OPTIONS')
        os.environ['UBSAN_OPTIONS'] = 'halt_on_error=1:report_error_type=1'
        if original is None:
            self.addCleanup(os.environ.pop, 'UBSAN_OPTIONS', None)
        else:
            self.addCleanup(os.environ.__setitem__, 'UBSAN_OPTIONS', original)
        code, output = self.run_campaign()
        self.assertEqual(code, 0, output)
        log = self.root / 'artifacts' / 'Fuzz_EngineCodec' / 'libfuzzer.log'
        self.assertIn('UBSAN_OPTIONS=halt_on_error=1:report_error_type=1', log.read_text(encoding='utf-8'))

    def test_the_budget_and_the_seeds_reach_libfuzzer(self):
        self.library('AfterNightEngine')
        self.target('Fuzz_EngineDescriptor')
        self.target('Fuzz_EngineCodec')
        code, output = self.run_campaign('--libfuzzer-seconds', '300', '--seed', '7')
        self.assertEqual(code, 0, output)
        self.assertIn('-max_total_time=300', output)
        self.assertIn('-seed=7', output)
        self.assertIn(str(self.corpus / 'Fuzz_EngineCodec'), output)

    def test_a_target_with_no_seeds_is_refused(self):
        self.library('AfterNightEngine')
        self.target('Fuzz_EngineDescriptor')
        self.target('Fuzz_EngineCodec')
        shutil.rmtree(self.corpus / 'Fuzz_EngineCodec')
        code, output = self.run_campaign()
        self.assertEqual(code, 2, output)
        self.assertIn('no seeds for Fuzz_EngineCodec', output)

    def test_seeds_are_required(self):
        stream = io.StringIO()
        code = campaign.main(['--repo-root', str(self.root), '--registry', str(self.registry), '--libfuzzer',
                              '--cmake', str(self.build)], stream)
        self.assertEqual(code, 2)
        self.assertIn('--corpus', stream.getvalue())

    def test_the_libfuzzer_generations_tree_is_required(self):
        """Without one the runner would read the ordinary tree, whose targets carry the standalone driver."""
        stream = io.StringIO()
        code = campaign.main(['--repo-root', str(self.root), '--registry', str(self.registry), '--libfuzzer',
                              '--corpus', str(self.corpus)], stream)
        self.assertEqual(code, 2)
        self.assertIn('--cmake build/cmake/linux-fuzz', stream.getvalue())


class BinaryPathTests(unittest.TestCase):
    """How a target's executable is spelled, which the run cases stand aside to use a stand-in."""

    def test_a_release_target_has_no_suffix(self):
        path = campaign.binary_path(pathlib.Path('bin'), 'Fuzz_EngineCodec', 'release')
        self.assertEqual(path.stem, 'Fuzz_EngineCodec')
        self.assertEqual(path.suffix, '.exe' if os.name == 'nt' else '')

    def test_a_debug_target_carries_the_debug_suffix(self):
        path = campaign.binary_path(pathlib.Path('bin'), 'Fuzz_EngineCodec', 'debug')
        self.assertEqual(path.stem, 'Fuzz_EngineCodec_d')

    def test_the_directory_follows_the_toolchain(self):
        directory = campaign.binary_directory(pathlib.Path('repo'), 'release')
        expected = windows_toolchain.output_tree() if os.name == 'nt' else 'clang'
        self.assertEqual(directory.parts[-2:], (expected, 'release'))


class TargetEnvironmentTests(unittest.TestCase):
    """What a target is started with: its own storage and, on Linux, the deployment on the library path, as the suites'
    runner puts it - a library a target loads from lib/ finds what it needs beside it only through that path."""

    def test_the_target_writes_in_its_own_storage(self):
        environment = campaign.target_environment(pathlib.Path('bin') / 'Fuzz_ConsumerProtocol',
                                                  pathlib.Path('storage'), {}, 'posix')
        self.assertEqual(environment['AFTERNIGHT_TEST_STORAGE_ROOT'], 'storage')

    def test_on_linux_the_deployment_comes_first_on_the_library_path(self):
        directory = pathlib.Path('bin') / 'clang' / 'release'
        environment = campaign.target_environment(directory / 'Fuzz_ConsumerProtocol', pathlib.Path('storage'),
                                                  {'LD_LIBRARY_PATH': '/elsewhere'}, 'posix')
        self.assertEqual(environment['LD_LIBRARY_PATH'].split(':'),
                         [str(directory), str(directory / 'lib'), '/elsewhere'])

    def test_on_linux_an_empty_library_path_gains_nothing_but_the_deployment(self):
        directory = pathlib.Path('bin') / 'clang' / 'release'
        environment = campaign.target_environment(directory / 'Fuzz_ConsumerPanel', pathlib.Path('storage'), {},
                                                  'posix')
        self.assertEqual(environment['LD_LIBRARY_PATH'].split(':'), [str(directory), str(directory / 'lib')])

    def test_on_windows_the_library_path_is_left_alone(self):
        environment = campaign.target_environment(pathlib.Path('bin') / 'Fuzz_ConsumerPanel.exe',
                                                  pathlib.Path('storage'), {'PATH': 'C:\\tools'}, 'nt')
        self.assertNotIn('LD_LIBRARY_PATH', environment)
        self.assertEqual(environment['PATH'], 'C:\\tools')


class RepositoryTests(unittest.TestCase):
    """The repository's own registry, because a runner that only passes on synthetic input proves nothing."""

    def test_the_registry_reads(self):
        targets = campaign.read_registry()
        self.assertEqual(len(targets), 9)
        self.assertEqual({target.name for target in targets},
                         {'Fuzz_EngineDescriptor', 'Fuzz_EngineConversion', 'Fuzz_EnginePixelMath', 'Fuzz_EngineMetadata',
                          'Fuzz_EngineCodec', 'Fuzz_EngineSequence', 'Fuzz_ConsumerDocuments', 'Fuzz_ConsumerProtocol',
                          'Fuzz_ConsumerPanel'})

    def test_every_registered_target_has_a_source_directory(self):
        for target in campaign.read_registry():
            directory = campaign.REPO_ROOT / 'src' / 'AfterNightTests' / target.name
            self.assertTrue(directory.is_dir(), target.name)
            self.assertTrue(any(directory.glob('*.cpp')), target.name)

    def test_the_registry_covers_the_six_subjects_the_campaign_is_scoped_to(self):
        """Descriptors, conversion, the expression front end, metadata, codecs and sequences."""
        names = {target.name for target in campaign.read_registry()}
        for subject in ('Descriptor', 'Conversion', 'PixelMath', 'Metadata', 'Codec', 'Sequence'):
            self.assertIn('Fuzz_Engine' + subject, names)


class CMakeTreeTests(unittest.TestCase):
    """The fuzz targets a configured tree makes are read through its File API reply."""

    def setUp(self):
        self.root = tempfile.mkdtemp(prefix='an-fuzz-cmake-')
        self.addCleanup(shutil.rmtree, self.root, True)
        fixture.materialize(self.root)

    def test_a_configured_tree_is_read_through_its_reply(self):
        found, trees = campaign.configured_targets(self.root)
        self.assertEqual(found, {'Fuzz_EngineCodec': ['build/cmake/fixture']})
        self.assertEqual(trees, ['build/cmake/fixture'])


class CMakeTreeRunTests(unittest.TestCase):
    """A campaign over a configured CMake tree, `--cmake <tree>`: the targets of its runnable directory, the standalone
    half only in a tree that kept the driver and the instrumented half only in the libFuzzer generation's."""

    def setUp(self):
        self.root = pathlib.Path(tempfile.mkdtemp(prefix='an-fuzz-tree-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        self.build = pathlib.Path(fixture.materialize(str(self.root)))
        self.registry = self.root / 'fuzz_targets.txt'
        self.registry.write_text('Fuzz_EngineCodec iterations=10 seconds=9\n', encoding='utf-8')
        self.binaries = self.root / 'bin' / 'fixture' / 'release'
        self.binaries.mkdir(parents=True)
        self.corpus = self.root / 'corpus'
        (self.corpus / 'Fuzz_EngineCodec').mkdir(parents=True)
        (self.corpus / 'Fuzz_EngineCodec' / 'seed-0').write_bytes(b'seed')
        original = campaign.binary_path
        campaign.binary_path = lambda directory, name, config: directory / (name + STAND_IN_SUFFIX)
        self.addCleanup(setattr, campaign, 'binary_path', original)

    def run_campaign(self, *extra):
        stream = io.StringIO()
        code = campaign.main(['--repo-root', str(self.root), '--registry', str(self.registry),
                              '--cmake', str(self.build), '--storage-root', str(self.root / 'storage'),
                              '--artifacts', str(self.root / 'artifacts')] + list(extra), stream)
        return code, stream.getvalue()

    def test_the_standalone_half_runs_the_trees_targets(self):
        write_stand_in(self.binaries / ('Fuzz_EngineCodec' + STAND_IN_SUFFIX), 0)
        code, output = self.run_campaign()
        self.assertEqual(code, 0, output)
        self.assertIn('every registered target evaluated its whole budget', output)

    def test_the_standalone_half_refuses_the_libfuzzer_generations_tree(self):
        """Its targets have libFuzzer's main, which would read the driver's options as a corpus."""
        fixture.set_cache(str(self.build), 'AFTERNIGHT_FUZZ', 'ON')
        write_stand_in(self.binaries / ('Fuzz_EngineCodec' + STAND_IN_SUFFIX), 0)
        code, output = self.run_campaign()
        self.assertEqual(code, 2, output)
        self.assertIn('--libfuzzer', output)

    def test_the_instrumented_half_refuses_a_tree_of_another_generation(self):
        code, output = self.run_campaign('--libfuzzer', '--corpus', str(self.corpus))
        self.assertEqual(code, 2, output)
        self.assertIn('AFTERNIGHT_FUZZ', output)

    def test_the_instrumented_half_reads_the_libraries_of_the_trees_runnable_directory(self):
        fixture.set_cache(str(self.build), 'AFTERNIGHT_FUZZ', 'ON')
        spelled = 'AfterNightEngine.dll' if os.name == 'nt' else 'libAfterNightEngine.so'
        (self.binaries / spelled).write_bytes(b'\x7fELF__asan_init\0')
        write_libfuzzer_stand_in(self.binaries / ('Fuzz_EngineCodec' + STAND_IN_SUFFIX), SEEING_RUN)
        code, output = self.run_campaign('--libfuzzer', '--corpus', str(self.corpus))
        self.assertEqual(code, 2, output)
        self.assertIn('%s carries no coverage instrumentation' % spelled, output)


if __name__ == '__main__':
    unittest.main(verbosity=2)
