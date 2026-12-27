# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for cmake/AfterNightRegistry.cmake, the CMake build's reading of the target registry.

Run with:
    python build/scripts/tools/cmake_registry_test.py

The cases run the module under `cmake -P` over a scratch registry and source lists, and one case configures a scratch
project with no languages, so neither a compiler nor a dependency is needed - only CMake (`AFTERNIGHT_CMAKE`, else the
`cmake` on the path) and, for that one case, Ninja (`AFTERNIGHT_NINJA`, else the `ninja` on the path). The last cases
read the repository's own registry, and its presets.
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
CHECKS_MODULE = REPO_ROOT / 'cmake' / 'AfterNightChecks.cmake'
RUNTIME_MODULE = REPO_ROOT / 'cmake' / 'AfterNightRuntime.cmake'
SANITIZERS_MODULE = REPO_ROOT / 'cmake' / 'AfterNightSanitizers.cmake'
PACKAGING_MODULE = REPO_ROOT / 'cmake' / 'AfterNightPackaging.cmake'
CMAKE = os.environ.get('AFTERNIGHT_CMAKE') or shutil.which('cmake')
NINJA = os.environ.get('AFTERNIGHT_NINJA') or shutil.which('ninja')
CTEST = os.path.join(os.path.dirname(CMAKE), 'ctest') if CMAKE else None
# The common checks that are not run under CTest: the compile-time budgets measure a compiler for minutes.
HEAVY_CHECKS = ('check_budgets.py',)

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
        # The long form of the folder: a runner's temporary folder can be named by a short one (RUNNER~1), which CMake
        # spells long in the paths it makes and short in the source folder it was handed.
        self.root = pathlib.Path(os.path.realpath(tempfile.mkdtemp()))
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

target Test_ImageIntegration
    workspace    tests
    kind         console
    class        engine
    state        active
    depends      -
    sources      src/AfterNightTests
    runner       product

target Test_ProcessFramework
    workspace    tests
    kind         console
    class        engine
    state        active
    depends      -
    sources      src/AfterNightTests
    runner       product
"""


class PresetsTests(unittest.TestCase):
    """The repository's CMakePresets.json, as the tools that open the folder read it."""

    # The schema versions Visual Studio 2026 reads (its CMake package's MinimumSupportedVersion and
    # MaximumSupportedVersion). Given any other, it takes the file for invalid and configures a default of its own, with
    # no preset, which configure refuses.
    VISUAL_STUDIO_VERSIONS = range(2, 10)

    def test_visual_studio_reads_the_presets(self):
        presets = json.loads((REPO_ROOT / 'CMakePresets.json').read_text(encoding='utf-8'))
        self.assertIn(presets['version'], self.VISUAL_STUDIO_VERSIONS)

    def test_a_test_preset_runs_four_tests_at_once_and_the_native_look_one_one_at_a_time(self):
        """Every suite, check and tool test passes four at a time with the counts of a run of one at a time, in a third
        to a half of its time; the native-look cases show real windows and were measured one at a time alone."""
        document = json.loads((REPO_ROOT / 'CMakePresets.json').read_text(encoding='utf-8'))
        presets = {preset['name']: preset for preset in document['testPresets']}

        def jobs(name):
            preset = presets[name]
            if 'jobs' in preset.get('execution', {}):
                return preset['execution']['jobs']
            inherited = preset.get('inherits', [])
            for parent in [inherited] if isinstance(inherited, str) else inherited:
                found = jobs(parent)
                if found is not None:
                    return found
            return None

        visible = [name for name, preset in presets.items() if not preset.get('hidden')]
        self.assertTrue(visible)
        for name in visible:
            # A hosted runner has four processors and every suite a thread pool of its own: two suites at once there.
            expected = 1 if name.endswith('-native-look') else 2 if name in CiPresetsTests.SUITES else 4
            self.assertEqual(jobs(name), expected, name)

    def test_a_preset_runs_the_formatters_test_only_by_its_label(self):
        """The formatter's test reads the working tree against a base, not the tree the preset built, so a sweep, the
        checks and the tools' tests leave it out."""
        import re
        document = json.loads((REPO_ROOT / 'CMakePresets.json').read_text(encoding='utf-8'))
        presets = {preset['name']: preset for preset in document['testPresets']}

        def filters(name, kind, field):
            preset = presets[name]
            found = [preset.get('filter', {}).get(kind, {}).get(field)]
            inherited = preset.get('inherits', [])
            for parent in [inherited] if isinstance(inherited, str) else inherited:
                found += filters(parent, kind, field)
            return [pattern for pattern in found if pattern]

        def admits(name, field, value):
            included = filters(name, 'include', field)
            return (not included or any(re.search(pattern, value) for pattern in included)) and \
                not any(re.search(pattern, value) for pattern in filters(name, 'exclude', field))

        for name, preset in presets.items():
            if not preset.get('hidden'):
                self.assertFalse(admits(name, 'label', 'format') and admits(name, 'name', 'format.changed'), name)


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

    def test_a_suite_slower_on_the_hosted_runner_may_run_three_times_its_run_there(self):
        # Its run there has gone from 657 s to over 1,020 s with no change to the suite.
        self.assertIn('labels=[product;slow] timeout=2100', self.labels('Test_ImageIntegration'))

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


def configure(project, build, *defines):
    """Configures a scratch project with Ninja; returns (exit code, output)."""
    result = subprocess.run([CMAKE, '-S', str(project), '-B', str(build), '-G', 'Ninja',
                             '-DCMAKE_MAKE_PROGRAM=%s' % _quoted(NINJA)] + ['-D%s' % define for define in defines],
                            capture_output=True, text=True, check=False)
    return result.returncode, result.stdout + result.stderr


@unittest.skipIf(NINJA is None, 'no ninja found; set AFTERNIGHT_NINJA')
class FileApiTests(RegistryCase):
    def test_the_first_configure_of_an_empty_tree_writes_the_reply_the_checks_read(self):
        """A query file a configure writes is read only by the next configure; the checks read the reply of every tree,
        the one a preset has just configured from empty included."""
        project = self.root / 'project'
        project.mkdir()
        (project / 'CMakeLists.txt').write_text(
            'cmake_minimum_required(VERSION 3.27)\nproject(Scratch LANGUAGES NONE)\ninclude("%s")\n'
            % _quoted(CHECKS_MODULE), encoding='utf-8')
        build = self.root / 'build'
        code, output = configure(project, build)
        self.assertEqual(code, 0, output)
        index = json.loads(next((build / '.cmake' / 'api' / 'v1' / 'reply').glob('index-*.json')).read_text(
            encoding='utf-8'))
        self.assertEqual(sorted(kind for kind in index['reply'] if not kind.startswith('client-')),
                         ['cache-v2', 'cmakeFiles-v1', 'codemodel-v2', 'toolchains-v1'])
        self.assertGreaterEqual(index['reply']['codemodel-v2']['version']['minor'], 9)

    def test_the_records_still_pending_are_in_the_cache(self):
        project = self.root / 'project'
        project.mkdir()
        (project / 'CMakeLists.txt').write_text(
            'cmake_minimum_required(VERSION 3.27)\nproject(Scratch LANGUAGES NONE)\ninclude("%s")\n'
            'an_registry_admit(Lib shared)\nan_registry_verify(PENDING App Test_Isolated)\n' % _quoted(MODULE),
            encoding='utf-8')
        build = self.root / 'build'
        code, output = configure(project, build, 'AN_REGISTRY_FILE=%s' % _quoted(self.registry),
                                 'AN_ISOLATED_SOURCES_FILE=%s' % _quoted(self.sources))
        self.assertEqual(code, 0, output)
        cache = (build / 'CMakeCache.txt').read_text(encoding='utf-8')
        self.assertIn('AN_REGISTRY_PENDING:INTERNAL=App;Test_Isolated\n', cache)


@unittest.skipIf(NINJA is None, 'no ninja found; set AFTERNIGHT_NINJA')
class IncludeOnlyTests(RegistryCase):
    """A target that includes another's headers without linking it names it with INCLUDE_ONLY: it is given the other's
    published include directories and definitions, and nothing of its link."""

    def configure_with(self, body):
        project = self.root / 'project'
        project.mkdir()
        # The compile contract and the outputs are other modules' business; they are stood in for here.
        (project / 'CMakeLists.txt').write_text(
            'cmake_minimum_required(VERSION 3.27)\nproject(Scratch LANGUAGES NONE)\ninclude("%s")\n'
            'function(an_apply_contract target)\nendfunction()\nfunction(an_apply_outputs target)\nendfunction()\n%s\n'
            % (_quoted(MODULE), body), encoding='utf-8')
        return configure(project, self.root / 'build', 'AN_REGISTRY_FILE=%s' % _quoted(self.registry),
                         'AN_ISOLATED_SOURCES_FILE=%s' % _quoted(self.sources))

    def test_a_target_included_before_it_is_defined_is_refused(self):
        code, output = self.configure_with('an_library(Lib INCLUDE_ONLY Missing)')
        self.assertNotEqual(code, 0, output)
        self.assertIn('Lib includes the headers of Missing, which is not defined before it', ' '.join(output.split()))

    def test_the_headers_are_included_and_nothing_is_linked(self):
        _code, output = self.configure_with(
            'add_library(Other INTERFACE)\ntarget_include_directories(Other INTERFACE /other/include)\n'
            'an_library(Lib INCLUDE_ONLY Other)\nget_target_property(includes Lib INCLUDE_DIRECTORIES)\n'
            'get_target_property(definitions Lib COMPILE_DEFINITIONS)\nget_target_property(links Lib LINK_LIBRARIES)\n'
            'message(STATUS "includes [${includes}] definitions [${definitions}] links [${links}]")')
        self.assertIn('includes [$<TARGET_PROPERTY:Other,INTERFACE_INCLUDE_DIRECTORIES>]', output)
        self.assertIn('definitions [$<TARGET_PROPERTY:Other,INTERFACE_COMPILE_DEFINITIONS>]', output)
        self.assertNotIn('Other', output.split('links [', 1)[1].split(']', 1)[0])


ISOLATED_REGISTRY = """\
target AfterNightEngine
    workspace    main
    kind         shared
    class        engine
    state        active
    depends      -
    sources      src/AfterNightEngine

target Lib
    workspace    main
    kind         shared
    class        none
    state        active
    depends      -
    sources      src/Lib

target Test_Isolated
    workspace    tests
    kind         console
    class        engine
    state        active
    depends      AfterNightEngine, Lib
    sources      @Test_Isolated
"""

ISOLATED_SOURCES = """\
sources Test_Isolated
    unit     src/T/main.cpp
    unit     src/T/linux.cpp only=linux
    unit     src/T/windows.cpp only=windows
    unit     src/T/main.cpp
    header   src/T/T.h
    stub     src/AfterNightTests/T/Stub.cpp stands in for a heavy unit
    include  src/T
    include  src/Other
    define   A_DEFINE=1
    link     Lib
    external tbb
    external kddockwidgets
    qt       core gui testlib
"""


@unittest.skipIf(NINJA is None, 'no ninja found; set AFTERNIGHT_NINJA')
class IsolatedSuiteTests(RegistryCase):
    """an_isolated_suite: an isolated test executable made from its source list alone - its units and stubs, its include
    directories and the class's engine, its definitions, the libraries it names, and nothing a linked library would hand
    on - and built after the programs it runs."""

    def setUp(self):
        super().setUp()
        self.registry.write_text(ISOLATED_REGISTRY, encoding='utf-8')
        self.sources.write_text(ISOLATED_SOURCES, encoding='utf-8')

    def configure_with(self, body, *defines):
        project = self.root / 'project'
        project.mkdir(exist_ok=True)
        # The compile contract and the outputs are other modules' business, and the libraries other definitions'; they
        # are stood in for here.
        (project / 'CMakeLists.txt').write_text(
            'cmake_minimum_required(VERSION 3.27)\nproject(Scratch LANGUAGES NONE)\ninclude("%s")\n'
            'function(an_apply_contract target)\nendfunction()\n'
            'function(an_apply_outputs target)\n'
            '  cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "INSTALL_RPATH")\n'
            '  message(STATUS "run path [${ARG_INSTALL_RPATH}]")\nendfunction()\n'
            'add_library(AfterNightEngine INTERFACE)\nadd_library(Lib INTERFACE)\nadd_custom_target(Runner)\n'
            'foreach(stand_in an::gtest an::vcpkg_headers an::tbb an::kddockwidgets an::python Qt6::Core Qt6::Gui '
            'Qt6::Test)\n'
            '  add_library(${stand_in} INTERFACE IMPORTED)\nendforeach()\n%s\n' % (_quoted(MODULE), body),
            encoding='utf-8')
        shutil.rmtree(self.root / 'build', ignore_errors=True)
        return configure(project, self.root / 'build', 'AN_REGISTRY_FILE=%s' % _quoted(self.registry),
                         'AN_ISOLATED_SOURCES_FILE=%s' % _quoted(self.sources), *defines)

    def properties(self, *defines, runs='RUNS Runner'):
        """What an_isolated_suite gave Test_Isolated, each property with the project's directory left out."""
        _code, output = self.configure_with(
            'an_isolated_suite(Test_Isolated %s)\n'
            'foreach(property SOURCES INCLUDE_DIRECTORIES COMPILE_DEFINITIONS LINK_LIBRARIES '
            'MANUALLY_ADDED_DEPENDENCIES QT_SKIP_DEFAULT_TESTCASE_DIRS)\n'
            '  get_target_property(value Test_Isolated ${property})\n'
            '  list(TRANSFORM value REPLACE "^${CMAKE_SOURCE_DIR}/" "")\n'
            '  message(STATUS "${property} [${value}]")\nendforeach()\n' % runs, *defines)
        found = {}
        for line in output.splitlines():
            line = line.replace('-- ', '', 1)
            name, _, value = line.partition(' [')
            if value.endswith(']'):
                found[name.strip()] = value[:-1]
        return found, output

    def test_the_units_and_stubs_of_its_platform_are_compiled_once_each_and_its_headers_are_not(self):
        found, output = self.properties('CMAKE_SYSTEM_NAME=Windows')
        self.assertEqual(found.get('SOURCES', '').split(';'),
                         ['src/T/main.cpp', 'src/AfterNightTests/T/Stub.cpp', 'src/T/windows.cpp'], output)
        found, output = self.properties('CMAKE_SYSTEM_NAME=Linux')
        self.assertEqual(found.get('SOURCES', '').split(';'),
                         ['src/T/main.cpp', 'src/AfterNightTests/T/Stub.cpp', 'src/T/linux.cpp'], output)

    def test_it_includes_its_directories_and_links_what_it_names_without_what_a_library_hands_on(self):
        found, output = self.properties()
        self.assertEqual(found.get('INCLUDE_DIRECTORIES'), 'src/T;src/Other', output)
        # The class's engine is linked for its published headers as well; a library the list names, for its binary
        # alone.
        self.assertEqual(found.get('LINK_LIBRARIES', '').split(';'),
                         ['AfterNightEngine', '$<LINK_ONLY:Lib>', 'an::tbb', 'an::kddockwidgets', 'Qt6::Core',
                          'Qt6::Gui', 'Qt6::Test', 'an::gtest', 'an::vcpkg_headers'], output)

    def test_a_list_of_class_none_links_no_engine(self):
        self.registry.write_text(ISOLATED_REGISTRY.replace('    class        engine\n    state        active\n'
                                                           '    depends      AfterNightEngine, Lib',
                                                           '    class        none\n    state        active\n'
                                                           '    depends      Lib'), encoding='utf-8')
        found, output = self.properties()
        self.assertNotIn('AfterNightEngine', found.get('LINK_LIBRARIES', '').split(';'), output)
        self.assertIn('$<LINK_ONLY:Lib>', found.get('LINK_LIBRARIES', '').split(';'), output)

    def test_it_is_compiled_as_a_suite_with_the_list_s_definitions(self):
        found, output = self.properties()
        self.assertEqual(found.get('COMPILE_DEFINITIONS'), 'AFTERNIGHT_TESTS;A_DEFINE=1', output)

    def test_it_is_built_after_what_it_runs(self):
        found, output = self.properties()
        self.assertEqual(found.get('MANUALLY_ADDED_DEPENDENCIES'), 'Runner', output)

    def test_qt_test_writes_no_build_or_source_directory_into_it(self):
        found, output = self.properties()
        self.assertEqual(found.get('QT_SKIP_DEFAULT_TESTCASE_DIRS'), 'ON', output)

    def test_on_linux_a_suite_that_starts_the_interpreter_links_the_dynamic_loader_s_library(self):
        self.sources.write_text(ISOLATED_SOURCES.replace('    external kddockwidgets\n',
                                                         '    external kddockwidgets\n    external python\n'),
                                encoding='utf-8')
        found, output = self.properties('CMAKE_SYSTEM_NAME=Linux')
        links = found.get('LINK_LIBRARIES', '').split(';')
        self.assertIn('an::python', links, output)
        self.assertEqual(links[links.index('an::python') + 1], 'dl', output)
        found, output = self.properties('CMAKE_SYSTEM_NAME=Windows')
        self.assertNotIn('dl', found.get('LINK_LIBRARIES', '').split(';'), output)

    def test_on_linux_a_suite_of_qt_runs_with_the_libraries_beside_it_and_another_with_none(self):
        _found, output = self.properties('CMAKE_SYSTEM_NAME=Linux')
        self.assertIn('run path [$ORIGIN/lib]', output)
        self.sources.write_text(ISOLATED_SOURCES.replace('    qt       core gui testlib\n', ''), encoding='utf-8')
        _found, output = self.properties('CMAKE_SYSTEM_NAME=Linux')
        self.assertIn('run path []', output)

    def test_a_qt_module_the_build_does_not_know_is_refused(self):
        self.sources.write_text(ISOLATED_SOURCES.replace('core gui testlib', 'core opengl'), encoding='utf-8')
        code, output = self.configure_with('an_isolated_suite(Test_Isolated)')
        self.assertNotEqual(code, 0, output)
        self.assertIn('names the Qt module opengl, which the build does not know', ' '.join(output.split()))

    def test_a_target_compiling_roots_is_no_isolated_suite(self):
        self.registry.write_text(ISOLATED_REGISTRY.replace('@Test_Isolated', 'src/AfterNightTests'), encoding='utf-8')
        code, output = self.configure_with('an_isolated_suite(Test_Isolated)')
        self.assertNotEqual(code, 0, output)
        self.assertIn('Test_Isolated compiles source roots', ' '.join(output.split()))

    def test_every_repository_list_names_qt_modules_the_build_knows(self):
        body = '\n'.join(('an_registry_names(names)', 'set(modules "")', 'foreach(name IN LISTS names)',
                          '  an_registry_field(${name} sources sources)', '  if(sources MATCHES "^@")',
                          '    an_registry_isolated_list(${name} list)', '    foreach(module IN LISTS list_QT)',
                          '      an_qt_module(${module} target)', '      list(APPEND modules ${target})',
                          '    endforeach()', '  endif()', 'endforeach()', 'list(REMOVE_DUPLICATES modules)',
                          'list(SORT modules)', 'message(STATUS "modules=${modules}")'))
        code, output = self.run_script(body, registry=REPO_ROOT / 'build/scripts/tools/consumer_targets.txt',
                                       sources=REPO_ROOT / 'build/scripts/tools/isolated_sources.txt')
        self.assertEqual(code, 0, output)
        self.assertIn('modules=Qt6::Core;Qt6::Gui;Qt6::Network;Qt6::Sql;Qt6::Svg;Qt6::Test;Qt6::Widgets', output)


@unittest.skipIf(NINJA is None, 'no ninja found; set AFTERNIGHT_NINJA')
class SourceOrderTests(RegistryCase):
    """an_order_sources: every target the registry's functions made has its sources in one order of its own - on
    Windows by their paths, byte by byte, a resource script first; on Linux by their objects' names - whatever order
    they were named and added in, the units a generator writes into the tree among them. The order of the objects on
    a link line is the order of the cases a suite registers and runs."""

    def order(self, *defines, resources=True):
        project = self.root / 'project'
        shutil.rmtree(project, ignore_errors=True)
        (project / 'sub').mkdir(parents=True)
        names = ['main.cpp', 'Zeta.cpp', 'sub/inner.cpp', 'b_unit.cpp'] + (['zz.rc'] if resources else [])
        for name in names:
            (project / name).write_text('', encoding='utf-8')
        listed = 'main.cpp Zeta.cpp sub/inner.cpp' + (' zz.rc' if resources else '')
        (project / 'CMakeLists.txt').write_text(
            'cmake_minimum_required(VERSION 3.27)\nproject(Scratch LANGUAGES NONE)\ninclude("%s")\n'
            'function(an_apply_contract target)\nendfunction()\nfunction(an_apply_outputs target)\nendfunction()\n'
            'an_executable(App SOURCES %s)\n'
            'target_sources(App PRIVATE "${CMAKE_BINARY_DIR}/generated/qrc_unit.cpp" b_unit.cpp)\n'
            'an_order_sources()\n'
            'get_target_property(sources App SOURCES)\n'
            'list(TRANSFORM sources REPLACE "^${CMAKE_BINARY_DIR}/" "<build>/")\n'
            'list(TRANSFORM sources REPLACE "^${CMAKE_SOURCE_DIR}/" "")\n'
            'message(STATUS "sources [${sources}]")\n' % (_quoted(MODULE), listed), encoding='utf-8')
        _code, output = configure(project, project / 'build', 'AN_REGISTRY_FILE=%s' % _quoted(self.registry),
                                  'AN_ISOLATED_SOURCES_FILE=%s' % _quoted(self.sources), *defines)
        return output

    def test_on_windows_a_target_s_sources_are_ordered_by_path_with_its_resources_first(self):
        # The build tree is ordered by its path too: here it sorts among the project's files.
        output = self.order('CMAKE_SYSTEM_NAME=Windows')
        self.assertIn('sources [zz.rc;Zeta.cpp;b_unit.cpp;<build>/generated/qrc_unit.cpp;main.cpp;sub/inner.cpp]',
                      output)

    def test_on_linux_a_target_s_sources_are_ordered_by_their_objects_names(self):
        output = self.order('CMAKE_SYSTEM_NAME=Linux', resources=False)
        self.assertIn('sources [Zeta.cpp;b_unit.cpp;sub/inner.cpp;main.cpp;<build>/generated/qrc_unit.cpp]', output)


@unittest.skipIf(NINJA is None, 'no ninja found; set AFTERNIGHT_NINJA')
class ChecksRegistrationTests(RegistryCase):
    """cmake/AfterNightChecks.cmake: the tools' tests and the light common checks, each one CTest test."""

    def setUp(self):
        super().setUp()
        self.tools = self.root / 'tools'
        (self.tools / 'nested').mkdir(parents=True)
        for name in ('first_test.py', 'second_test.py', 'nested/third_test.py', 'helper.py'):
            (self.tools / name).write_text('', encoding='utf-8')
        self.runnable = self.root / 'bin' / 'tag' / 'release'

    def listing(self, tools=None, python=sys.executable, bundled=None):
        project = self.root / 'project'
        project.mkdir(exist_ok=True)
        (project / 'CMakeLists.txt').write_text(
            'cmake_minimum_required(VERSION 3.27)\nproject(Scratch LANGUAGES NONE)\ninclude("%s")\n'
            'enable_testing()\nan_register_checks()\n' % _quoted(CHECKS_MODULE), encoding='utf-8')
        build = self.root / 'build'
        defines = ['AN_PYTHON=%s' % _quoted(python), 'AN_RUNNABLE_DIRECTORY=%s' % _quoted(self.runnable)]
        if bundled is not None:
            defines.append('AN_BUNDLED_PYTHON=%s' % _quoted(bundled))
        if tools is not False:
            defines.append('AN_TOOLS_DIRECTORY=%s' % _quoted(tools or self.tools))
        code, output = configure(project, build, *defines)
        self.assertEqual(code, 0, output)
        result = subprocess.run([CTEST, '--test-dir', str(build), '--show-only=json-v1'], capture_output=True,
                                text=True, check=False)
        self.assertEqual(result.returncode, 0, result.stderr)
        tests = {}
        for test in json.loads(result.stdout)['tests']:
            properties = {entry['name']: entry['value'] for entry in test.get('properties', [])}
            tests[test['name']] = (test['command'], properties)
        return tests

    def test_every_tool_test_is_one_test_labelled_tools_and_nothing_else_of_the_tools_is(self):
        tests = self.listing()
        tools = {name: value for name, value in tests.items() if name.startswith('tools.')}
        self.assertEqual(sorted(tools), ['tools.first_test', 'tools.nested.third_test', 'tools.second_test'])
        command, properties = tools['tools.first_test']
        self.assertEqual(command, [_quoted(sys.executable), _quoted(self.tools / 'first_test.py')])
        self.assertEqual(properties['LABELS'], ['tools'])
        self.assertIn('TIMEOUT', properties)
        self.assertTrue(any(entry.startswith('AFTERNIGHT_CMAKE=') for entry in properties['ENVIRONMENT']))

    def test_a_tool_test_that_imports_numpy_runs_under_an_interpreter_that_has_it(self):
        """The interpreter on the path may lack NumPy, which the bundled one always holds: a tool's test that imports
        it runs under the bundled one then, and under the build's own where that has it. Every other tool test stays
        with the build's own, which holds what the bundled one does not."""
        (self.tools / 'array_test.py').write_text('import numpy as np\n', encoding='utf-8')
        (self.tools / 'late_test.py').write_text('def f():\n    from numpy import array\n', encoding='utf-8')
        (self.tools / 'named_test.py').write_text('# import numpy is what others do\n', encoding='utf-8')
        bare, full = self.interpreter('bare', False), self.interpreter('full', True)

        def interpreters(python, bundled):
            tests = self.listing(python=python, bundled=bundled)
            return {name[len('tools.'):]: command[0] for name, (command, _properties) in tests.items()
                    if name.startswith('tools.')}

        lacking = interpreters(bare, full)
        self.assertEqual(lacking['array_test'], _quoted(full))
        self.assertEqual(lacking['late_test'], _quoted(full))
        self.assertEqual(lacking['named_test'], _quoted(bare))
        self.assertEqual(lacking['first_test'], _quoted(bare))
        self.assertEqual(set(interpreters(full, bare).values()), {_quoted(full)})
        # Neither has it: the test runs and says so, rather than going missing.
        self.assertEqual(set(interpreters(bare, self.root / 'absent').values()), {_quoted(bare)})

    def interpreter(self, name, has_numpy):
        """A stand-in interpreter that answers `-c "import numpy"` as one with NumPy or without it does."""
        if sys.platform == 'win32':
            path = self.root / (name + '.cmd')
            path.write_text('@exit /b %d\r\n' % (0 if has_numpy else 1), encoding='utf-8')
        else:
            path = self.root / name
            path.write_text('#!/bin/sh\nexit %d\n' % (0 if has_numpy else 1), encoding='utf-8')
            path.chmod(0o755)
        return path

    def test_the_checks_are_labelled_checks_and_read_this_trees_runnable_directory(self):
        tests = self.listing()
        checks = {name: value for name, value in tests.items() if name.startswith('checks.')}
        self.assertIn('checks.check_build_graph', checks)
        self.assertTrue(all(properties['LABELS'] == ['checks'] for _command, properties in checks.values()))
        command, properties = checks['checks.check_deployed_runtimes']
        self.assertEqual(command[-2:], ['--binaries', _quoted(self.runnable)])
        self.assertNotIn('checks.check_budgets', checks)
        # A tree's deployment carries all its binaries load, the Visual C++ runtime among them, so no check is held off.
        self.assertEqual([name for name, (_command, properties) in checks.items() if properties.get('DISABLED')], [])

    def test_the_formatter_is_one_test_labelled_format_that_checks_the_change_against_its_default_base(self):
        """The change's C and C++ files, whole, as continuous integration checks them; no check or tool test carries
        its label, so it runs alone or not at all."""
        tests = self.listing()
        formatter = {name: value for name, value in tests.items() if name.startswith('format.')}
        self.assertEqual(sorted(formatter), ['format.changed'])
        command, properties = formatter['format.changed']
        self.assertEqual(command[1:], [_quoted(self.tools / 'format_changed.py'), '--check'])
        self.assertEqual(properties['LABELS'], ['format'])
        self.assertEqual([name for name, (_command, properties) in tests.items()
                          if 'format' in properties['LABELS'] and not name.startswith('format.')], [])

    def test_the_checks_are_the_light_ones_of_the_common_list_with_its_arguments(self):
        """docs/dev/LOCAL_VALIDATION.md's common list is the checks: each line one test with the arguments the line
        gives, a runnable tree the line names this tree's. The compile-time budgets are measured by hand."""
        text = (REPO_ROOT / 'docs' / 'dev' / 'LOCAL_VALIDATION.md').read_text(encoding='utf-8')
        block = text.split('## Checks common to both platforms', 1)[1].split('```text', 1)[1].split('```', 1)[0]
        expected = set()
        for line in block.splitlines():
            words = line.split()
            if not words:
                continue
            self.assertEqual(words[:1], ['python'], line)
            script = words[1].rsplit('/', 1)[-1]
            arguments = tuple(_quoted(self.runnable) if word == 'bin/<toolchain>/<configuration>' else word
                              for word in words[2:])
            if script not in HEAVY_CHECKS:
                expected.add((script,) + arguments)
        registered = set()
        for name, (command, _properties) in self.listing(tools=False).items():
            if not name.startswith('checks.'):
                continue
            arguments = list(command[2:])
            if '--binary-tool' in arguments:
                at = arguments.index('--binary-tool')
                del arguments[at:at + 2]
            registered.add((command[1].rsplit('/', 1)[-1],) + tuple(arguments))
        self.assertEqual(registered, expected)


@unittest.skipIf(NINJA is None, 'no ninja found; set AFTERNIGHT_NINJA')
class RuntimeManifestTests(RegistryCase):
    """cmake/AfterNightRuntime.cmake: the manifest a deployment target hands build/scripts/tools/deploy_runtime.py."""

    def configure_manifest(self, declarations, system=None, configuration='Release', product=False, defines=()):
        """Configures a scratch project whose one target, Tool, makes the declarations; returns (exit code, output,
        the manifest of its deployment or None). `system` configures it as another system's (no language is enabled,
        so no compiler is looked for). Configured as Linux's, Tool is a program built elsewhere, whose file a
        declaration can name; otherwise it builds nothing (Windows' run-time libraries of an imported program are not
        asked of a project with no language)."""
        project = self.root / 'project'
        project.mkdir(exist_ok=True)
        tool = 'add_custom_target(Tool)\n'
        if system == 'Linux':
            tool = ('add_executable(Tool IMPORTED GLOBAL)\nset_target_properties(Tool PROPERTIES IMPORTED_LOCATION '
                    '"/built/Tool")\n')
        (project / 'CMakeLists.txt').write_text(
            'cmake_minimum_required(VERSION 3.27)\nproject(Scratch LANGUAGES NONE)\ninclude("%s")\n%s%s\n'
            'an_runtime_target(deployment %sTARGETS Tool)\n'
            % (_quoted(RUNTIME_MODULE), tool, declarations, 'PRODUCT ' if product else ''), encoding='utf-8')
        build = self.root / 'build'
        shutil.rmtree(build, True)
        arguments = ['AN_PYTHON=%s' % _quoted(sys.executable), 'AN_RUNNABLE_DIRECTORY=/runnable',
                     'CMAKE_BUILD_TYPE=%s' % configuration, 'AN_VCPKG_TRIPLET=x64-scratch'] + list(defines)
        if system:
            arguments.append('CMAKE_SYSTEM_NAME=%s' % system)
        code, output = configure(project, build, *arguments)
        manifest = build / 'runtime' / 'deployment.json'
        return code, output, json.loads(manifest.read_text(encoding='utf-8')) if code == 0 else None

    def manifest(self, declarations, **options):
        code, output, manifest = self.configure_manifest(declarations, **options)
        self.assertEqual(code, 0, output)
        return manifest

    def test_a_library_a_run_provides_is_named_and_left_to_the_run(self):
        manifest = self.manifest('set_property(GLOBAL APPEND PROPERTY AN_RUNTIME_PROVIDED sanitizer_runtime.dll)')
        self.assertEqual(manifest['provided'], ['sanitizer_runtime.dll'])
        self.assertEqual(self.manifest('')['provided'], [])

    def test_a_program_is_declared_as_one_and_a_file_is_not(self):
        """A program a binary starts is deployed executable, which an installed copy need not be (Crashpad's handler
        is not, on Linux)."""
        manifest = self.manifest('an_runtime_files(Tool FILES /deps/data.zip PROGRAMS /deps/tools/handler)')
        self.assertEqual(manifest['files'], [{'source': '/deps/data.zip', 'destination': 'data.zip'},
                                             {'source': '/deps/tools/handler', 'destination': 'handler',
                                              'program': True}])

    def test_a_file_is_deployed_by_the_name_as_gives_it_and_as_names_one_file(self):
        """The application's desktop entry is deployed by the program's name, AfterNight_d's in Debug."""
        manifest = self.manifest('an_runtime_files(Tool FILES /deps/entry.desktop AS "$<TARGET_FILE_NAME:Tool>.desktop")',
                                 system='Linux')
        self.assertEqual(manifest['files'], [{'source': '/deps/entry.desktop', 'destination': 'Tool.desktop'}])
        code, output, _manifest = self.configure_manifest('an_runtime_files(Tool FILES /deps/a /deps/b AS one)')
        self.assertNotEqual(code, 0)
        self.assertIn('AS names one file', output)

    def test_owned_made_and_required_folders_reach_the_manifest_once(self):
        manifest = self.manifest(
            'an_runtime_files(Tool TREE /deps/packages PythonLib/Lib/site-packages /deps/sdk PythonLib/Lib/site-packages '
            'OWN PythonLib FOLDER accessiblebridge REQUIRE /deps/packages/PySide6)\n'
            'an_runtime_files(Tool OWN PythonLib)')
        self.assertEqual(manifest['trees'], [{'source': '/deps/packages', 'destination': 'PythonLib/Lib/site-packages'},
                                             {'source': '/deps/sdk', 'destination': 'PythonLib/Lib/site-packages'}])
        self.assertEqual(manifest['owned'], ['PythonLib'])
        self.assertEqual(manifest['folders'], ['accessiblebridge'])
        self.assertEqual(manifest['required'], ['/deps/packages/PySide6'])

    def test_a_declaration_two_targets_make_is_written_once(self):
        """Every target that embeds the bundled Python declares its runtime; the deployment walks each folder once."""
        manifest = self.manifest('an_runtime_files(Tool FILES /deps/data.zip TREE /deps/lib PythonLib/lib)\n'
                                 'an_runtime_files(Tool FILES /deps/data.zip TREE /deps/lib PythonLib/lib)')
        self.assertEqual(manifest['files'], [{'source': '/deps/data.zip', 'destination': 'data.zip'}])
        self.assertEqual(manifest['trees'], [{'source': '/deps/lib', 'destination': 'PythonLib/lib'}])

    def test_the_closure_and_the_launcher_are_linux_ones(self):
        declarations = ('an_runtime_files(Tool PROGRAMS /deps/tools/handler CLOSURE CLOSURE_COPY)\n'
                        'an_runtime_launcher(Tool TEMPLATE /templates/run.sh.in DESTINATION "run_$<TARGET_FILE_NAME:Tool>.sh")')
        manifest = self.manifest(declarations, system='Linux')
        self.assertEqual(manifest['closure']['roots'], ['/runnable/handler', '/built/Tool'])
        self.assertEqual(manifest['closure']['copies'], ['/built/Tool'])
        self.assertEqual((manifest['closure']['into'], manifest['closure']['plugins']), ('lib', 'plugins'))
        self.assertEqual(manifest['launcher'], {'template': '/templates/run.sh.in', 'destination': 'run_Tool.sh',
                                                'program': 'Tool'})
        manifest = self.manifest(declarations, system='Windows')
        self.assertIsNone(manifest['closure'])
        self.assertIsNone(manifest['launcher'])

    def test_the_product_carries_the_visual_cpp_runtime_of_its_configuration_and_its_empty_folder(self):
        redistributable = self.root / 'redist'
        (redistributable / 'x64' / 'Microsoft.VC145.CRT').mkdir(parents=True)
        define = 'AN_VISUAL_CPP_REDIST=%s' % _quoted(redistributable)
        release = self.manifest('', system='Windows', product=True, defines=[define])
        self.assertEqual([entry['destination'] for entry in release['files']],
                         ['vcruntime140.dll', 'vcruntime140_1.dll', 'msvcp140.dll', 'msvcp140_1.dll', 'msvcp140_2.dll',
                          'msvcp140_atomic_wait.dll'])
        self.assertTrue(all(entry['source'].startswith(_quoted(redistributable / 'x64' / 'Microsoft.VC145.CRT'))
                            for entry in release['files']))
        self.assertEqual(release['folders'], ['accessiblebridge'])
        debug = self.manifest('', system='Windows', product=True, configuration='Debug', defines=[define])
        self.assertEqual([entry['destination'] for entry in debug['files']],
                         ['vcruntime140.dll', 'vcruntime140_1.dll', 'msvcp140.dll'])
        self.assertEqual(self.manifest('', system='Windows', defines=[define])['files'], [])

    def test_a_product_without_the_redistributable_runtime_is_refused(self):
        code, output, _manifest = self.configure_manifest('', system='Windows', product=True,
                                                          defines=['AN_VISUAL_CPP_REDIST=%s' % _quoted(self.root)])
        self.assertNotEqual(code, 0)
        self.assertIn('Visual C++ runtime', output)

    def test_on_linux_a_third_party_library_the_tree_builds_is_deployed_into_lib_with_its_links(self):
        """Its folder of the build tree, which holds it and its links alone, is deployed whole into lib/, where the
        deployment puts the libraries it loads: no folder a link reads its libraries from is one the deployment
        fills."""
        declarations = ('add_library(Docking SHARED IMPORTED GLOBAL)\n'
                        'set_target_properties(Docking PROPERTIES IMPORTED_LOCATION '
                        '/built/third_party/lib/libdocking.so.4 IMPORTED_SONAME libdocking.so.4)\n'
                        'an_runtime_third_party(Docking)')
        manifest = self.manifest(declarations, system='Linux', product=True)
        self.assertIn({'source': '/built/third_party/lib', 'destination': 'lib'}, manifest['trees'])
        self.assertEqual([binary for binary in manifest['binaries'] if 'docking' in binary], [])
        self.assertEqual(self.manifest(declarations, system='Linux')['trees'], [])

    def test_on_windows_a_third_party_library_the_tree_builds_is_a_binary_of_the_product(self):
        redistributable = self.root / 'redist'
        (redistributable / 'x64' / 'Microsoft.VC145.CRT').mkdir(parents=True)
        define = 'AN_VISUAL_CPP_REDIST=%s' % _quoted(redistributable)
        declarations = ('add_library(Docking SHARED IMPORTED GLOBAL)\n'
                        'set_target_properties(Docking PROPERTIES IMPORTED_LOCATION /runnable/docking.dll '
                        'IMPORTED_IMPLIB /built/lib/docking.lib)\nan_runtime_third_party(Docking)')
        manifest = self.manifest(declarations, system='Windows', product=True, defines=[define])
        self.assertIn('/runnable/docking.dll', manifest['binaries'])
        self.assertEqual(manifest['trees'], [])


@unittest.skipIf(CMAKE is None or NINJA is None, 'no cmake or ninja found; set AFTERNIGHT_CMAKE and AFTERNIGHT_NINJA')
class InstrumentationTests(RegistryCase):
    """cmake/AfterNightSanitizers.cmake: an instrumented tree - a sanitizer's or the libFuzzer generation's -
    instruments every first-party target it makes, records its instrumentation beside the binaries, and refuses a tree
    it cannot make."""

    def configure_tree(self, toolchain, *defines, body=''):
        """Configures a scratch project that includes the module, as a tree of `toolchain` (`msvc`, `clang-cl` or
        `clang`, Linux's), and makes a suite, a backend its definition leaves uninstrumented, the platform library and a
        fuzz target that compiles the standalone driver; returns (exit code, output, the properties printed, the
        runnable directory). No language is enabled, so the configure prints what it made and then fails to generate
        it; what is read is what it printed."""
        project = self.root / 'project'
        project.mkdir(exist_ok=True)
        for source in ('main.cpp', 'harness.cpp'):
            (project / source).write_text('', encoding='utf-8')
        driver = _quoted(REPO_ROOT / 'src' / 'AfterNightTests' / 'FuzzEngine' / 'FuzzDriver.cpp')
        printed = ('foreach(target Test_Suite DeviceBackend AfterNightPlatform Fuzz_Thing)\n'
                   '  foreach(property LINK_LIBRARIES COMPILE_OPTIONS LINK_OPTIONS COMPILE_DEFINITIONS SOURCES)\n'
                   '    get_target_property(value ${target} ${property})\n'
                   '    list(TRANSFORM value REPLACE "^.*/" "")\n'
                   '    message(STATUS "${target} ${property} [${value}]")\n'
                   '  endforeach()\nendforeach()\n'
                   'foreach(property INTERFACE_COMPILE_OPTIONS INTERFACE_LINK_OPTIONS)\n'
                   '  get_target_property(value an_instrumentation ${property})\n'
                   '  message(STATUS "an_instrumentation ${property} [${value}]")\nendforeach()\n'
                   'message(STATUS "instrumentation [${AN_INSTRUMENTATION}]")\n'
                   'get_property(provided GLOBAL PROPERTY AN_RUNTIME_PROVIDED)\n'
                   'message(STATUS "provided [${provided}]")\n'
                   'message(STATUS "debug information [${CMAKE_MSVC_DEBUG_INFORMATION_FORMAT}]")\n')
        (project / 'CMakeLists.txt').write_text(
            'cmake_minimum_required(VERSION 3.27)\nproject(Scratch LANGUAGES NONE)\n'
            'set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<CONFIG:Debug>,EditAndContinue,Embedded>")\n'
            'include("%s")\n'
            'an_uninstrumented(DeviceBackend)\n'
            'foreach(target Test_Suite DeviceBackend AfterNightPlatform)\n'
            '  add_executable(${target} main.cpp)\n  an_apply_instrumentation(${target})\nendforeach()\n'
            'an_unannotated_containers(AfterNightPlatform)\n'
            'add_executable(Fuzz_Thing harness.cpp "%s")\nan_apply_instrumentation(Fuzz_Thing)\n'
            'an_libfuzzer_target(Fuzz_Thing)\n%s\n%s' % (_quoted(SANITIZERS_MODULE), driver, body, printed),
            encoding='utf-8')
        build = self.root / 'build'
        shutil.rmtree(build, True)
        runnable = self.root / 'bin' / 'scratch' / 'release'
        arguments = ['AN_TOOLCHAIN=%s' % toolchain, 'AN_RUNNABLE_DIRECTORY=%s' % _quoted(runnable)]
        if toolchain == 'clang':
            arguments.append('CMAKE_SYSTEM_NAME=Linux')
        else:
            arguments.append('CMAKE_SYSTEM_NAME=Windows')
        code, output = configure(project, build, *(arguments + list(defines)))
        found = {}
        for line in output.splitlines():
            line = line.replace('-- ', '', 1)
            name, _, value = line.partition(' [')
            if value.endswith(']'):
                found[name.strip()] = value[:-1]
        return code, output, found, runnable

    def tree(self, toolchain, *defines):
        code, output, found, runnable = self.configure_tree(toolchain, *defines)
        self.assertNotIn('AfterNightSanitizers.cmake', ' '.join(
            line for line in output.splitlines() if 'CMake Error' in line), output)
        self.assertIn('instrumentation', found, output)
        return found, runnable

    def record(self, runnable):
        path = runnable / '.engine-instrumentation'
        return path.read_text(encoding='utf-8').strip() if path.is_file() else None

    def tsan_onetbb(self, content):
        directory = self.root / 'tsan-onetbb'
        directory.mkdir(exist_ok=True)
        (directory / 'libtbb.so.12').write_bytes(content)
        return 'AN_TSAN_ONETBB_DIR=%s' % _quoted(directory)

    def test_an_ordinary_tree_instruments_nothing_and_leaves_no_record(self):
        """A record an earlier instrumented configure of the tree left is taken away, so the directory says what it
        holds."""
        runnable = self.root / 'bin' / 'scratch' / 'release'
        runnable.mkdir(parents=True)
        (runnable / '.engine-instrumentation').write_text('address\n', encoding='utf-8')
        found, runnable = self.tree('msvc')
        self.assertEqual(found['instrumentation'], 'none')
        self.assertEqual(found['provided'], '')
        self.assertNotIn('an_instrumentation', found['Test_Suite LINK_LIBRARIES'])
        self.assertIsNone(self.record(runnable))

    def test_the_microsoft_compilers_address_tree_instruments_every_target_but_one_its_definition_leaves_out(self):
        found, runnable = self.tree('msvc', 'AFTERNIGHT_SANITIZE=address')
        self.assertEqual(found['instrumentation'], 'address')
        self.assertIn('an_instrumentation', found['Test_Suite LINK_LIBRARIES'])
        self.assertIn('an_instrumentation', found['AfterNightPlatform LINK_LIBRARIES'])
        self.assertNotIn('an_instrumentation', found['DeviceBackend LINK_LIBRARIES'])
        # The instrumentation adds sections to every object, and a unit of the process framework's suite passes the
        # number the default object format holds.
        self.assertEqual(found['an_instrumentation INTERFACE_COMPILE_OPTIONS'], '/fsanitize=address;/bigobj')
        self.assertEqual(found['an_instrumentation INTERFACE_LINK_OPTIONS'], '/INCREMENTAL:NO')
        # Edit and Continue is incompatible with the sanitizer.
        self.assertEqual(found['debug information'], 'Embedded')
        # The campaign runner puts the sanitizer's runtime on the binaries' path from the toolset that built them.
        self.assertEqual(found['provided'], 'clang_rt.asan_dynamic-x86_64.dll')
        self.assertEqual(self.record(runnable), 'address')

    def test_the_platform_library_alone_leaves_the_containers_unannotated_in_an_address_tree(self):
        """It links Crashpad's static libraries, built without the sanitizer, and the Microsoft library refuses to link
        annotated and unannotated containers into one binary."""
        found, _ = self.tree('msvc', 'AFTERNIGHT_SANITIZE=address')
        self.assertIn('_DISABLE_STL_ANNOTATION', found['AfterNightPlatform COMPILE_DEFINITIONS'])
        self.assertNotIn('_DISABLE_STL_ANNOTATION', found['Test_Suite COMPILE_DEFINITIONS'])
        found, _ = self.tree('msvc')
        self.assertNotIn('_DISABLE_STL_ANNOTATION', found['AfterNightPlatform COMPILE_DEFINITIONS'])
        found, _ = self.tree('clang', 'AFTERNIGHT_SANITIZE=address')
        self.assertNotIn('_DISABLE_STL_ANNOTATION', found['AfterNightPlatform COMPILE_DEFINITIONS'])

    def test_a_clang_cl_tree_refuses_the_address_sanitizer(self):
        """The Windows sanitizer is the Microsoft compiler's; a clang-cl tree would bring a second runtime the campaign
        runner does not look for."""
        code, output, _, _ = self.configure_tree('clang-cl', 'AFTERNIGHT_SANITIZE=address')
        self.assertNotEqual(code, 0)
        self.assertIn("the Microsoft compiler's", ' '.join(output.split()))

    def test_the_linux_address_tree_adds_the_undefined_behaviour_sanitizer(self):
        found, runnable = self.tree('clang', 'AFTERNIGHT_SANITIZE=address')
        self.assertEqual(found['an_instrumentation INTERFACE_COMPILE_OPTIONS'],
                         '-fsanitize=address,undefined;-fno-omit-frame-pointer;-fno-sanitize=vptr;-Wno-pass-failed')
        self.assertEqual(found['an_instrumentation INTERFACE_LINK_OPTIONS'], '-fsanitize=address,undefined')
        self.assertEqual(self.record(runnable), 'address')

    def test_a_thread_tree_finds_its_instrumented_onetbb(self):
        found, runnable = self.tree('clang', 'AFTERNIGHT_SANITIZE=thread', self.tsan_onetbb(b'\x7fELF\0__tsan_init\0'))
        self.assertEqual(found['an_instrumentation INTERFACE_COMPILE_OPTIONS'],
                         '-fsanitize=thread;-fno-omit-frame-pointer;-Wno-pass-failed')
        self.assertEqual(found['an_instrumentation INTERFACE_LINK_OPTIONS'], '-fsanitize=thread')
        self.assertEqual(self.record(runnable), 'thread')

    def test_a_thread_tree_without_an_instrumented_onetbb_is_refused(self):
        """Without it every happens-before edge oneTBB's scheduler makes is invisible, and the rows report the library's
        synchronisation rather than the engine's."""
        code, output, _, _ = self.configure_tree('clang', 'AFTERNIGHT_SANITIZE=thread')
        self.assertNotEqual(code, 0)
        self.assertIn('bootstrap.py --tsan-onetbb', output)
        code, output, _, _ = self.configure_tree('clang', 'AFTERNIGHT_SANITIZE=thread',
                                                 self.tsan_onetbb(b'\x7fELF\0tbb_ordinary\0'))
        self.assertNotEqual(code, 0)
        self.assertIn('carries no ThreadSanitizer', ' '.join(output.split()))

    def test_the_libfuzzer_tree_counts_coverage_everywhere_and_gives_each_fuzz_target_libfuzzers_main(self):
        found, runnable = self.tree('clang', 'AFTERNIGHT_FUZZ=ON')
        self.assertEqual(found['instrumentation'], 'fuzzer')
        self.assertEqual(found['an_instrumentation INTERFACE_COMPILE_OPTIONS'],
                         '-fsanitize=fuzzer-no-link,address,undefined;-fno-omit-frame-pointer;-fno-sanitize=vptr;'
                         '-Wno-pass-failed')
        self.assertEqual(found['an_instrumentation INTERFACE_LINK_OPTIONS'], '-fsanitize=address,undefined')
        self.assertEqual(found['Fuzz_Thing SOURCES'], 'harness.cpp')
        self.assertIn('AFTERNIGHT_FUZZ_LIBFUZZER', found['Fuzz_Thing COMPILE_DEFINITIONS'])
        self.assertEqual(found['Fuzz_Thing COMPILE_OPTIONS'],
                         '-fsanitize=fuzzer,address,undefined;-fno-omit-frame-pointer')
        self.assertEqual(found['Fuzz_Thing LINK_OPTIONS'], '-fsanitize=fuzzer,address,undefined')
        self.assertEqual(self.record(runnable), 'fuzzer+fuzzer')

    def test_a_fuzz_target_outside_the_libfuzzer_tree_keeps_its_standalone_driver(self):
        found, _ = self.tree('clang', 'AFTERNIGHT_SANITIZE=address')
        self.assertEqual(found['Fuzz_Thing SOURCES'], 'harness.cpp;FuzzDriver.cpp')
        self.assertNotIn('AFTERNIGHT_FUZZ_LIBFUZZER', found['Fuzz_Thing COMPILE_DEFINITIONS'])


class InstrumentedPresetsTests(unittest.TestCase):
    """The instrumented trees' presets: each a Release tree of its own, built whole or as the engine loop, whose checks
    have a preset and whose suites do not - the campaign runners run them, under the sanitizer matrix's options."""

    INSTRUMENTED = {'msvc-asan': ('AFTERNIGHT_SANITIZE', 'address', 'msvc-asan'),
                    'linux-asan': ('AFTERNIGHT_SANITIZE', 'address', 'clang-asan'),
                    'linux-tsan': ('AFTERNIGHT_SANITIZE', 'thread', 'clang-tsan'),
                    'linux-fuzz': ('AFTERNIGHT_FUZZ', 'ON', 'clang-fuzz')}

    def setUp(self):
        document = json.loads((REPO_ROOT / 'CMakePresets.json').read_text(encoding='utf-8'))
        self.configure = {preset['name']: preset for preset in document['configurePresets']}
        self.build = {preset['name']: preset for preset in document['buildPresets']}
        self.test = {preset['name']: preset for preset in document['testPresets']}

    def variables(self, name):
        """A configure preset's cache variables, its parents' first."""
        preset = self.configure[name]
        inherited = preset.get('inherits', [])
        found = {}
        for parent in [inherited] if isinstance(inherited, str) else inherited:
            for key, value in self.variables(parent).items():
                found.setdefault(key, value)
        found.update(preset.get('cacheVariables', {}))
        return found

    def test_each_instrumented_tree_is_a_release_tree_of_its_own(self):
        for name, (option, value, tag) in self.INSTRUMENTED.items():
            variables = self.variables(name)
            self.assertEqual(variables.get(option), value, name)
            self.assertEqual(variables.get('AN_RUNNABLE_TAG'), tag, name)
            self.assertEqual(variables.get('CMAKE_BUILD_TYPE'), 'Release', name)
        self.assertEqual(self.variables('msvc-asan').get('CMAKE_CXX_COMPILER'), 'cl')
        self.assertIn('AN_TSAN_ONETBB_DIR', self.variables('linux-tsan'))

    def test_each_is_built_whole_or_as_the_engine_loop_and_only_its_checks_have_a_test_preset(self):
        for name in self.INSTRUMENTED:
            self.assertEqual(self.build[name]['configurePreset'], name)
            self.assertEqual(self.build[name + '-engine']['targets'], ['runtime-engine'])
            self.assertEqual(self.test[name + '-checks']['configurePreset'], name)
            self.assertEqual([test for test, preset in self.test.items()
                              if preset.get('configurePreset') == name], [name + '-checks'], name)


@unittest.skipIf(NINJA is None, 'no ninja found; set AFTERNIGHT_NINJA')
class PackagingTests(RegistryCase):
    """cmake/AfterNightPackaging.cmake: the `installers` target, which checks the payload and the wizard's pictures and
    then hands both packagers the project's version and the tree's runnable directory."""

    INSTALLER = _quoted(REPO_ROOT / 'installer')

    def commands(self, system='Windows', configuration='Release', defines=()):
        """Configures a scratch project of version 1.2.3 with the module and a stand-in `runtime` target; returns the
        commands Ninja runs for `installers`, one a line, and what Ninja says the target needs."""
        project = self.root / 'project'
        project.mkdir(exist_ok=True)
        (project / 'CMakeLists.txt').write_text(
            'cmake_minimum_required(VERSION 3.27)\nproject(Scratch VERSION 1.2.3 LANGUAGES NONE)\ninclude("%s")\n'
            'add_custom_target(runtime)\nan_packaging_targets()\n' % _quoted(PACKAGING_MODULE), encoding='utf-8')
        build = self.root / 'build'
        shutil.rmtree(build, True)
        arguments = ['AN_PYTHON=%s' % _quoted(sys.executable), 'AN_RUNNABLE_TAG=tag',
                     'CMAKE_BUILD_TYPE=%s' % configuration, 'AN_ISCC=C:/Inno Setup 6/ISCC.exe',
                     'CMAKE_SYSTEM_NAME=%s' % system] + list(defines)
        code, output = configure(project, build, *arguments)
        self.assertEqual(code, 0, output)
        listed = subprocess.run([NINJA, '-C', str(build), '-t', 'commands', 'installers'], capture_output=True,
                                text=True, check=False)
        self.assertEqual(listed.returncode, 0, listed.stderr)
        query = subprocess.run([NINJA, '-C', str(build), '-t', 'query', 'installers'], capture_output=True, text=True,
                               check=False)
        return listed.stdout.replace('\\', '/'), query.stdout

    def packagers(self, commands, word):
        """The commands naming `word`: Ninja writes a target's commands a line each on Linux, and joins them with && in
        one shell line on Windows."""
        return [command for line in commands.splitlines() for command in line.split(' && ') if word in command]

    def test_the_payload_and_the_pictures_are_checked_before_either_installer_is_made(self):
        commands, _needs = self.commands()
        payload = commands.find('check_installer_payload.py')
        artwork = commands.find('render_installer_artwork.py --check')
        compiler = commands.find('ISCC.exe')
        self.assertTrue(0 <= payload < compiler and 0 <= artwork < compiler, commands)

    def test_both_windows_installers_are_handed_the_projects_version_and_the_trees_runnable_directory(self):
        """The version is the project's, which the root definition reads from the application, so the installer states
        no copy of its own; its payload is the preset's runnable tree, bin/<tag>/release."""
        commands, _needs = self.commands()
        installers = self.packagers(commands, 'ISCC.exe')
        self.assertEqual(len(installers), 2, commands)
        for line in installers:
            self.assertIn('/DMyAppVersion=1.2.3', line)
            self.assertIn('/DBinTree=tag', line)
            self.assertIn('%s/win_installer.iss' % self.INSTALLER, line)
            self.assertNotIn('/DREQUIRE_DOCS', line)
        self.assertNotIn('/DADMIN', installers[0])
        self.assertIn('/DADMIN', installers[1])

    def test_a_release_build_of_the_installers_requires_the_user_guide(self):
        commands, _needs = self.commands(defines=['AFTERNIGHT_REQUIRE_DOCS=ON'])
        self.assertTrue(all('/DREQUIRE_DOCS' in line for line in self.packagers(commands, 'ISCC.exe')), commands)
        commands, _needs = self.commands(system='Linux', defines=['AFTERNIGHT_REQUIRE_DOCS=ON'])
        self.assertIn('REQUIRE_DOCS_SITE=1', self.packagers(commands, 'linux_packager.sh')[0])

    def test_the_appimage_is_handed_the_version_the_tree_and_the_appimagetool_and_runtime_the_bootstrap_pinned(self):
        commands, _needs = self.commands(system='Linux')
        packager = self.packagers(commands, 'linux_packager.sh')
        self.assertEqual(len(packager), 1, commands)
        for word in ('APP_VERSION=1.2.3', 'BIN_TREE=tag',
                     'APPIMAGE_TOOL=%s/appimagetool-x86_64.AppImage' % self.INSTALLER,
                     'APPIMAGE_RUNTIME=%s/appimage-runtime-x86_64' % self.INSTALLER,
                     '%s/linux_packager.sh' % self.INSTALLER):
            self.assertIn(word, packager[0])
        self.assertNotIn('REQUIRE_DOCS_SITE', packager[0])
        self.assertEqual(self.packagers(commands, 'ISCC'), [])

    def test_the_installers_are_made_after_the_runtime_is_deployed(self):
        _commands, needs = self.commands()
        self.assertIn('runtime', needs.split('outputs:', 1)[0])

    def test_a_tree_that_does_not_ship_makes_no_installer_and_says_why(self):
        for configuration, defines in (('Debug', ()), ('Release', ('AN_INSTRUMENTATION=address',))):
            for system in ('Windows', 'Linux'):
                commands, _needs = self.commands(system=system, configuration=configuration, defines=defines)
                self.assertEqual(self.packagers(commands, 'ISCC') + self.packagers(commands, 'linux_packager.sh'), [],
                                 commands)
                self.assertIn('Release tree', commands)

    def test_the_user_guide_is_a_target_its_tool_builds(self):
        self.commands()
        listed = subprocess.run([NINJA, '-C', str(self.root / 'build'), '-t', 'commands', 'user-guide'],
                                capture_output=True, text=True, check=False)
        self.assertEqual(listed.returncode, 0, listed.stderr)
        self.assertIn('%s/build_user_guide.py' % _quoted(REPO_ROOT / 'build' / 'scripts' / 'tools'),
                      listed.stdout.replace('\\', '/'))

    def test_without_inno_setup_the_target_names_the_minimum_and_the_bootstrap(self):
        commands, _needs = self.commands(defines=['AN_ISCC=AN_ISCC-NOTFOUND'])
        self.assertEqual(self.packagers(commands, 'win_installer.iss'), [], commands)
        self.assertIn('Inno Setup', commands)
        self.assertIn('bootstrap.py --tools', commands)


class CiPresetsTests(unittest.TestCase):
    """What continuous integration runs: a tree of each toolchain as its Release preset, with the release-only triplet
    and, in front of the shipping trees' compilers, a compiler cache; its suites, checks and tools' tests; and a
    workflow of them."""

    TREES = {'ci-windows': ('clang-cl-release', 'x64-windows-release', 'sccache'),
             # Built once a week, when a cache would be older than most of what changed since: it keeps none.
             'ci-msvc': ('msvc-release', 'x64-windows-release', None),
             'ci-linux': ('linux-release', 'x64-linux-release', 'ccache')}
    # The suites each tree's preset runs: every one of the shipping trees', and the engine's alone of the Microsoft
    # compiler's, the optional toolchain CI keeps buildable.
    SUITES = {'ci-windows': '^(product|engine)$', 'ci-msvc-engine': '^engine$', 'ci-linux': '^(product|engine)$'}

    def setUp(self):
        document = json.loads((REPO_ROOT / 'CMakePresets.json').read_text(encoding='utf-8'))
        self.configure = {preset['name']: preset for preset in document['configurePresets']}
        self.build = {preset['name']: preset for preset in document['buildPresets']}
        self.test = {preset['name']: preset for preset in document['testPresets']}
        self.workflow = {preset['name']: preset for preset in document['workflowPresets']}

    def test_each_tree_is_its_release_preset_with_the_release_only_triplet_and_its_compiler_cache(self):
        for name, (base, triplet, launcher) in self.TREES.items():
            preset = self.configure[name]
            self.assertEqual(preset['inherits'], base, name)
            variables = preset['cacheVariables']
            self.assertEqual(variables['AN_VCPKG_TRIPLET'], triplet, name)
            self.assertEqual(variables.get('CMAKE_C_COMPILER_LAUNCHER'), launcher, name)
            self.assertEqual(variables.get('CMAKE_CXX_COMPILER_LAUNCHER'), launcher, name)

    def test_a_tree_s_compiler_cache_is_optional_elsewhere_through_the_environment(self):
        variables = self.configure['base']['cacheVariables']
        for language in ('C', 'CXX'):
            self.assertEqual(variables['CMAKE_%s_COMPILER_LAUNCHER' % language], '$env{AFTERNIGHT_COMPILER_LAUNCHER}')

    def test_the_suites_write_a_junit_report_and_the_checks_and_tools_have_presets(self):
        def output(name):
            preset = self.test[name]
            found = {}
            inherited = preset.get('inherits', [])
            for parent in [inherited] if isinstance(inherited, str) else inherited:
                found.update(output(parent))
            found.update(preset.get('output', {}))
            return found

        for name, label in self.SUITES.items():
            self.assertEqual(self.test[name]['filter']['include']['label'], label, name)
            self.assertIn('outputJUnitFile', output(name), name)
        for tree in ('ci-windows', 'ci-linux'):
            for label in ('checks', 'tools'):
                preset = self.test['%s-%s' % (tree, label)]
                self.assertEqual(preset['configurePreset'], tree)
                self.assertEqual(preset['filter']['include']['label'], '^%s$' % label)

    def test_each_workflow_builds_then_runs_its_suites_and_the_shipping_trees_their_checks_and_tools(self):
        expected = {'ci-windows': ['ci-windows', 'ci-windows-checks', 'ci-windows-tools'],
                    'ci-msvc': ['ci-msvc-engine'],
                    'ci-linux': ['ci-linux', 'ci-linux-checks', 'ci-linux-tools']}
        for name, tests in expected.items():
            steps = [(step['type'], step['name']) for step in self.workflow[name]['steps']]
            self.assertEqual(steps, [('configure', name), ('build', name)] + [('test', test) for test in tests], name)
        self.assertEqual(self.build['ci-windows-installers']['targets'], ['installers'])
        self.assertEqual(self.build['ci-linux-installers']['targets'], ['installers'])


class InstallerPresetsTests(unittest.TestCase):
    """The shipping trees' installers: a build preset of the `installers` target each, and a workflow that configures,
    builds, tests and then makes them."""

    SHIPPING = ('clang-cl-release', 'linux-release')

    def setUp(self):
        document = json.loads((REPO_ROOT / 'CMakePresets.json').read_text(encoding='utf-8'))
        self.build = {preset['name']: preset for preset in document['buildPresets']}
        self.workflow = {preset['name']: preset for preset in document['workflowPresets']}

    def test_each_shipping_tree_has_a_build_preset_of_its_installers(self):
        for name in self.SHIPPING:
            preset = self.build[name + '-installers']
            self.assertEqual(preset['configurePreset'], name)
            self.assertEqual(preset['targets'], ['installers'])

    def test_each_shipping_tree_has_a_workflow_that_tests_before_it_packages(self):
        for name in self.SHIPPING:
            steps = [(step['type'], step['name']) for step in self.workflow[name + '-installers']['steps']]
            self.assertEqual(steps, [('configure', name), ('build', name), ('test', name),
                                     ('build', name + '-installers')])


if __name__ == '__main__':
    unittest.main()
