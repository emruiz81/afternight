# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for cmake/AfterNightRegistry.cmake, the CMake build's reading of the target registry.

Run with:
    python build/scripts/tools/cmake_registry_test.py

The cases run the module under `cmake -P` over a scratch registry and source lists, and one case configures a scratch
project with no languages, so neither a compiler nor a dependency is needed - only CMake (`AFTERNIGHT_CMAKE`, else the
`cmake` on the path) and, for that one case, Ninja (`AFTERNIGHT_NINJA`, else the `ninja` on the path). The last cases
read the repository's own registry.
"""

from __future__ import annotations

import json
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[3]
MODULE = REPO_ROOT / 'cmake' / 'AfterNightRegistry.cmake'
TESTING_MODULE = REPO_ROOT / 'cmake' / 'AfterNightTesting.cmake'
CMAKE = os.environ.get('AFTERNIGHT_CMAKE') or shutil.which('cmake')
NINJA = os.environ.get('AFTERNIGHT_NINJA') or shutil.which('ninja')

REGISTRY = """\
# A scratch registry; a line naming a list; with a semicolon must not split it.

target Lib
    workspace    main
    kind         shared
    class        none
    state        active
    depends      -
    sources      src/Lib

target App
    workspace    main
    kind         console
    output       Application
    debug        ApplicationDebug
    class        none
    state        active
    depends      Lib
    sources      src/App
    note         A note; with [a bracket and a continuation
                 that runs onto a second line.

target Backend
    workspace    main
    kind         shared
    class        engine
    state        opt-in
    depends      Lib
    sources      src/Backend

target Test_Isolated
    workspace    tests
    kind         console
    class        none
    state        active
    depends      -
    sources      @Test_Isolated
"""

SOURCES = """\
# A scratch source list.

sources Test_Isolated
    unit     src/T/main.cpp
    unit     src/T/linux.cpp only=linux
    stub     src/T/Stub.cpp stands in for a unit; because it is heavy
    include  src/T
    define   A_DEFINE=1
    link     Lib
    external tbb
    qt       core gui
"""


def _quoted(path):
    return str(path).replace('\\', '/')


@unittest.skipIf(CMAKE is None, 'no cmake found; set AFTERNIGHT_CMAKE')
class RegistryCase(unittest.TestCase):
    def setUp(self):
        self.root = pathlib.Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.root, True)
        self.registry = self.root / 'consumer_targets.txt'
        self.sources = self.root / 'isolated_sources.txt'
        self.registry.write_text(REGISTRY, encoding='utf-8')
        self.sources.write_text(SOURCES, encoding='utf-8')

    def run_script(self, body, defines=None, environment=None, registry=None, sources=None, module=MODULE):
        """Runs `body` after including the module, under `cmake -P`; returns (exit code, output)."""
        script = self.root / 'case.cmake'
        script.write_text('include("%s")\n%s\n' % (_quoted(module), body), encoding='utf-8')
        arguments = [CMAKE,
                     '-DAN_REGISTRY_FILE=%s' % _quoted(registry or self.registry),
                     '-DAN_ISOLATED_SOURCES_FILE=%s' % _quoted(sources or self.sources)]
        for name, value in (defines or {}).items():
            arguments.append('-D%s=%s' % (name, value))
        arguments += ['-P', str(script)]
        env = dict(os.environ)
        env.pop('AFTERNIGHT_PRODUCT_ENGINE', None)
        env.update(environment or {})
        result = subprocess.run(arguments, capture_output=True, text=True, env=env, check=False)
        return result.returncode, result.stdout + result.stderr

    def assertRefused(self, body, words, **options):
        code, output = self.run_script(body, **options)
        self.assertNotEqual(code, 0, output)
        flat = ' '.join(output.split())
        self.assertIn(words, flat)

    def assertPrints(self, body, words, **options):
        code, output = self.run_script(body, **options)
        self.assertEqual(code, 0, output)
        self.assertIn(words, output)


class AdmissionTests(RegistryCase):
    def test_a_declared_target_of_its_kind_is_admitted(self):
        self.assertPrints('an_registry_admit(Lib shared)\nmessage(STATUS "admitted Lib")', 'admitted Lib')

    def test_an_undeclared_target_is_refused(self):
        self.assertRefused('an_registry_admit(Nope shared)', 'Nope is not declared in')

    def test_a_record_whose_kind_differs_is_refused(self):
        self.assertRefused('an_registry_admit(App shared)', 'App is declared console')

    def test_a_target_admitted_twice_is_refused(self):
        self.assertRefused('an_registry_admit(Lib shared)\nan_registry_admit(Lib shared)', 'Lib is made twice')

    def test_an_opt_in_record_made_without_its_option_is_refused(self):
        self.assertRefused('an_registry_admit(Backend shared)', 'Backend is opt-in')
        self.assertRefused('an_registry_admit(Backend shared OPTION AN_TEST_OPTION)', 'AN_TEST_OPTION is not on',
                           defines={'AN_TEST_OPTION': 'OFF'})
        self.assertPrints('an_registry_admit(Backend shared OPTION AN_TEST_OPTION)\nmessage(STATUS "made Backend")',
                          'made Backend', defines={'AN_TEST_OPTION': 'ON'})

    def test_an_active_record_made_under_an_option_is_refused(self):
        self.assertRefused('an_registry_admit(Lib shared OPTION AN_TEST_OPTION)', 'Lib is active',
                           defines={'AN_TEST_OPTION': 'ON'})


class OptionTests(RegistryCase):
    def test_the_product_engine_variable_is_refused(self):
        self.assertRefused('an_registry_check_options()', 'AFTERNIGHT_PRODUCT_ENGINE is set',
                           environment={'AFTERNIGHT_PRODUCT_ENGINE': '1'})

    def test_the_libfuzzer_generation_beside_a_sanitizer_is_refused(self):
        self.assertRefused('an_registry_check_options()', 'name two generations',
                           defines={'AFTERNIGHT_FUZZ': 'ON', 'AFTERNIGHT_SANITIZE': 'address',
                                    'CMAKE_SYSTEM_NAME': 'Linux'})

    def test_a_thread_sanitizer_on_windows_is_refused(self):
        self.assertRefused('an_registry_check_options()', 'no Microsoft toolchain',
                           defines={'AFTERNIGHT_SANITIZE': 'thread', 'CMAKE_SYSTEM_NAME': 'Windows'})
        self.assertPrints('an_registry_check_options()\nmessage(STATUS "accepted")', 'accepted',
                          defines={'AFTERNIGHT_SANITIZE': 'thread', 'CMAKE_SYSTEM_NAME': 'Linux'})

    def test_the_libfuzzer_generation_on_windows_is_refused(self):
        self.assertRefused('an_registry_check_options()', 'no libFuzzer',
                           defines={'AFTERNIGHT_FUZZ': 'ON', 'CMAKE_SYSTEM_NAME': 'Windows'})

    def test_a_sanitizer_this_tree_cannot_be_made_for_is_refused(self):
        self.assertRefused('an_registry_check_options()', 'AFTERNIGHT_SANITIZE=memory names no sanitizer',
                           defines={'AFTERNIGHT_SANITIZE': 'memory', 'CMAKE_SYSTEM_NAME': 'Linux'})

    def test_no_option_is_accepted(self):
        self.assertPrints('an_registry_check_options()\nmessage(STATUS "accepted")', 'accepted',
                          defines={'CMAKE_SYSTEM_NAME': 'Windows'})


class RecordTests(RegistryCase):
    def test_the_fields_of_a_record_are_read(self):
        body = '\n'.join(('an_registry_field(App kind kind)', 'an_registry_field(App depends depends)',
                          'an_registry_field(Lib output output)',
                          'message(STATUS "kind=${kind} depends=${depends} output=[${output}]")'))
        self.assertPrints(body, 'kind=console depends=Lib output=[-]')

    def test_a_continued_field_is_one_value(self):
        self.assertPrints('an_registry_field(App note note)\nmessage(STATUS "note=${note}")',
                          'note=A note; with [a bracket and a continuation that runs onto a second line.')

    def test_names_come_from_output_and_debug(self):
        body = '\n'.join(('an_registry_binary_name(App Release r)', 'an_registry_binary_name(App Debug d)',
                          'an_registry_binary_name(Lib Release lr)', 'an_registry_binary_name(Lib Debug ld)',
                          'message(STATUS "${r} ${d} ${lr} ${ld}")'))
        self.assertPrints(body, 'Application ApplicationDebug Lib Lib_d')

    def test_a_malformed_record_line_is_refused_with_its_line(self):
        self.registry.write_text(REGISTRY + '\ntarget Two Words\n', encoding='utf-8')
        self.assertRefused('an_registry_admit(Lib shared)', 'consumer_targets.txt:')

    def test_a_record_declared_twice_is_refused(self):
        self.registry.write_text(REGISTRY + REGISTRY.split('\n\n', 1)[1], encoding='utf-8')
        self.assertRefused('an_registry_admit(Lib shared)', 'is declared twice')


class IsolatedListTests(RegistryCase):
    def test_a_list_is_read_by_entry(self):
        body = '\n'.join(('an_registry_isolated_list(Test_Isolated list)',
                          'message(STATUS "units=${list_UNITS}")', 'message(STATUS "linux=${list_LINUX_UNITS}")',
                          'message(STATUS "stubs=${list_STUBS}")', 'message(STATUS "links=${list_LINKS}")',
                          'message(STATUS "externals=${list_EXTERNALS} qt=${list_QT}")',
                          'message(STATUS "defines=${list_DEFINES} includes=${list_INCLUDES}")'))
        code, output = self.run_script(body)
        self.assertEqual(code, 0, output)
        self.assertIn('units=src/T/main.cpp\n', output)
        self.assertIn('linux=src/T/linux.cpp', output)
        self.assertIn('stubs=src/T/Stub.cpp\n', output)
        self.assertIn('links=Lib', output)
        self.assertIn('externals=tbb qt=core;gui', output)
        self.assertIn('defines=A_DEFINE=1 includes=src/T', output)

    def test_an_unknown_link_is_refused(self):
        self.sources.write_text(SOURCES.replace('link     Lib', 'link     Nope'), encoding='utf-8')
        self.assertRefused('an_registry_isolated_list(Test_Isolated list)', 'links Nope, which')

    def test_a_link_to_a_program_is_refused(self):
        self.sources.write_text(SOURCES.replace('link     Lib', 'link     App'), encoding='utf-8')
        self.assertRefused('an_registry_isolated_list(Test_Isolated list)', 'links App, which')

    def test_an_unknown_external_is_refused(self):
        self.sources.write_text(SOURCES.replace('external tbb', 'external opencv'), encoding='utf-8')
        self.assertRefused('an_registry_isolated_list(Test_Isolated list)', 'opencv')

    def test_a_target_that_compiles_roots_has_no_list(self):
        self.assertRefused('an_registry_isolated_list(Lib list)', 'Lib compiles source roots')


class VerificationTests(RegistryCase):
    def test_an_active_record_that_was_not_made_is_refused(self):
        self.assertRefused('an_registry_admit(Lib shared)\nan_registry_verify()', 'App is declared active')

    def test_every_active_record_made_or_pending_passes(self):
        body = 'an_registry_admit(Lib shared)\nan_registry_verify(PENDING App Test_Isolated)\nmessage(STATUS "held")'
        self.assertPrints(body, 'held')

    def test_a_pending_record_that_was_made_is_refused(self):
        self.assertRefused('an_registry_admit(Lib shared)\nan_registry_verify(PENDING Lib App Test_Isolated)',
                           'Lib is made')

    def test_a_pending_name_with_no_record_is_refused(self):
        self.assertRefused('an_registry_admit(Lib shared)\nan_registry_verify(PENDING App Test_Isolated Nope)',
                           'Nope is not declared in')


class RepositoryTests(RegistryCase):
    """The repository's own registry and source lists, read by the module."""

    def test_the_repository_registry_is_read_whole(self):
        body = '\n'.join(('an_registry_names(names)', 'list(LENGTH names count)',
                          'an_registry_field(AfterNightPlatform kind kind)',
                          'message(STATUS "records=${count} platform=${kind}")'))
        code, output = self.run_script(body, registry=REPO_ROOT / 'build/scripts/tools/consumer_targets.txt',
                                       sources=REPO_ROOT / 'build/scripts/tools/isolated_sources.txt')
        self.assertEqual(code, 0, output)
        expected = sum(1 for line in (REPO_ROOT / 'build/scripts/tools/consumer_targets.txt')
                       .read_text(encoding='utf-8').splitlines() if line.startswith('target '))
        self.assertIn('records=%d platform=shared' % expected, output)

    def test_every_repository_list_names_known_links_and_externals(self):
        body = '\n'.join(('an_registry_names(names)', 'set(read 0)', 'foreach(name IN LISTS names)',
                          '  an_registry_field(${name} sources sources)', '  if(sources MATCHES "^@")',
                          '    an_registry_isolated_list(${name} list)', '    math(EXPR read "${read} + 1")',
                          '  endif()', 'endforeach()', 'message(STATUS "lists=${read}")'))
        code, output = self.run_script(body, registry=REPO_ROOT / 'build/scripts/tools/consumer_targets.txt',
                                       sources=REPO_ROOT / 'build/scripts/tools/isolated_sources.txt')
        self.assertEqual(code, 0, output)
        self.assertRegex(output, r'lists=[1-9][0-9]*')


SUITES = """\
target Test_ProductSuite
    workspace    tests
    kind         console
    class        engine
    state        active
    depends      -
    sources      src/AfterNightTests
    runner       product

target Test_EngineSide
    workspace    tests
    kind         console
    class        engine
    state        active
    depends      -
    sources      src/AfterNightTests

target Test_ProcessFramework
    workspace    tests
    kind         console
    class        engine
    state        active
    depends      -
    sources      src/AfterNightTests
    runner       product
"""


class SuiteRegistrationTests(RegistryCase):
    """cmake/AfterNightTesting.cmake: what a suite is labelled and how long it may run, from its record."""

    def labels(self, name):
        self.registry.write_text(SUITES, encoding='utf-8')
        code, output = self.run_script('an_suite_labels(%s labels)\nan_suite_timeout(%s timeout)\n'
                                       'message(STATUS "labels=[${labels}] timeout=${timeout}")' % (name, name),
                                       module=TESTING_MODULE)
        self.assertEqual(code, 0, output)
        return output

    def test_a_suite_the_product_runner_runs_is_labelled_product(self):
        self.assertIn('labels=[product] timeout=600', self.labels('Test_ProductSuite'))

    def test_every_other_suite_is_labelled_engine(self):
        self.assertIn('labels=[engine] timeout=600', self.labels('Test_EngineSide'))

    def test_a_slow_suite_is_labelled_slow_and_may_run_three_times_its_measured_run(self):
        self.assertIn('labels=[product;slow] timeout=2760', self.labels('Test_ProcessFramework'))

    def test_a_suite_with_no_record_is_refused(self):
        self.registry.write_text(SUITES, encoding='utf-8')
        self.assertRefused('an_suite_labels(Test_Nope labels)', 'Test_Nope is not declared in', module=TESTING_MODULE)

    def test_the_repository_s_suites_are_labelled_as_the_runners_ran_them(self):
        body = '\n'.join(('an_registry_names(names)', 'set(product 0)', 'set(engine 0)', 'foreach(name IN LISTS names)',
                          '  an_registry_field(${name} state state)',
                          '  if(name MATCHES "^Test_" AND state STREQUAL "active")',
                          '    an_suite_labels(${name} labels)',
                          '    if("product" IN_LIST labels)', '      math(EXPR product "${product} + 1")',
                          '    else()', '      math(EXPR engine "${engine} + 1")', '    endif()', '  endif()',
                          'endforeach()', 'message(STATUS "product=${product} engine=${engine}")'))
        code, output = self.run_script(body, registry=REPO_ROOT / 'build/scripts/tools/consumer_targets.txt',
                                       sources=REPO_ROOT / 'build/scripts/tools/isolated_sources.txt',
                                       module=TESTING_MODULE)
        self.assertEqual(code, 0, output)
        # The 50 suites both runners list by name, and the 19 on the engine's side they ran by their glob alone.
        self.assertIn('product=50 engine=19', output)


@unittest.skipIf(CMAKE is None or NINJA is None, 'no cmake or ninja found; set AFTERNIGHT_CMAKE and AFTERNIGHT_NINJA')
class ConfigureTests(RegistryCase):
    def test_the_registry_and_the_lists_are_configure_dependencies(self):
        project = self.root / 'project'
        project.mkdir()
        (project / 'CMakeLists.txt').write_text(
            'cmake_minimum_required(VERSION 3.25)\nproject(Scratch LANGUAGES NONE)\n'
            'include("%s")\nan_registry_admit(Lib shared)\n' % _quoted(MODULE), encoding='utf-8')
        build = self.root / 'build'
        query = build / '.cmake' / 'api' / 'v1' / 'query'
        query.mkdir(parents=True)
        (query / 'cmakeFiles-v1').write_text('', encoding='utf-8')
        result = subprocess.run([CMAKE, '-S', str(project), '-B', str(build), '-G', 'Ninja',
                                 '-DCMAKE_MAKE_PROGRAM=%s' % _quoted(NINJA),
                                 '-DAN_REGISTRY_FILE=%s' % _quoted(self.registry),
                                 '-DAN_ISOLATED_SOURCES_FILE=%s' % _quoted(self.sources)],
                                capture_output=True, text=True, check=False)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        reply = build / '.cmake' / 'api' / 'v1' / 'reply'
        index = json.loads(next(reply.glob('index-*.json')).read_text(encoding='utf-8'))
        files = next(entry for entry in index['objects'] if entry['kind'] == 'cmakeFiles')
        inputs = json.loads((reply / files['jsonFile']).read_text(encoding='utf-8'))['inputs']
        paths = {os.path.normcase(os.path.abspath(os.path.join(str(project), entry['path']))) for entry in inputs}
        self.assertIn(os.path.normcase(str(self.registry)), paths)
        self.assertIn(os.path.normcase(str(self.sources)), paths)


if __name__ == '__main__':
    unittest.main()
