# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for build_graph: the model of a configured build tree and the reader that fills it.

Run with:
    python build/scripts/tools/build_graph_test.py

Every case writes its tree under a temporary directory of its own, so the suite needs nothing from the real repository
and configures nothing: a CMake tree is the fixture project's, put back by cmake_tree_fixture.py.
"""

from __future__ import annotations

import glob
import os
import shutil
import sys
import tempfile
import time
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import build_graph as graph  # noqa: E402
import cmake_tree_fixture as fixture  # noqa: E402


class ScratchCase(unittest.TestCase):
    """A temporary directory, and a way to write one file into it."""

    def setUp(self):
        self.root = tempfile.mkdtemp(prefix='an-build-graph-test-')
        self.addCleanup(shutil.rmtree, self.root, True)

    def write(self, relative, text):
        path = os.path.join(self.root, relative)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w', encoding='utf-8') as handle:
            handle.write(text)
        return path


class SplitCommandTests(unittest.TestCase):
    def test_a_gnu_command_is_split_as_the_shell_splits_it(self):
        """Ninja runs a GNU command through the shell, and CMake quotes a run path that names $ORIGIN with the dollar
        escaped inside double quotes; there a backslash escapes only $, `, ", \\ and a newline."""
        self.assertEqual(graph.split_command('-Wl,-rpath,"\\$ORIGIN" \'a b\' c\\ d "e\\"f" "g\\h" \'\\$i\'', 'gnu'),
                         ['-Wl,-rpath,$ORIGIN', 'a b', 'c d', 'e"f', 'g\\h', '\\$i'])

    def test_a_quote_left_open_is_read_word_by_word(self):
        self.assertEqual(graph.split_command('a "b c', 'gnu'), ['a', '"b', 'c'])


class CMakeFrontEndCase(ScratchCase):
    """The fixture project's configured tree, written under the case's own directory."""

    def setUp(self):
        super().setUp()
        self.build = fixture.materialize(self.root)

    def load(self, **arguments):
        workspaces = graph.load_cmake_tree(self.build, self.root, **arguments)
        self.assertIsNotNone(workspaces)
        return {name: target for workspace in workspaces for name, target in workspace.targets.items()}, workspaces

    def path(self, *parts):
        return os.path.normpath(os.path.join(self.root, *parts))


class CMakeFrontEndTests(CMakeFrontEndCase):
    def test_every_binary_target_is_read_and_nothing_else(self):
        """A utility target, the build's interface libraries and the imported libraries make no binary of the build."""
        targets, _ = self.load()
        self.assertEqual(sorted(targets), [
            'AfterNightControls', 'AfterNightEngine', 'AfterNightEnginePythonAdapter', 'AfterNightExtensionHostLite',
            'AfterNightExtensionProtocol', 'AfterNightPlatform', 'AfterNightProcesses', 'EngineBenchCommon',
            'Fuzz_EngineCodec', 'Test_EngineCore'])

    def test_the_registry_places_each_target_in_its_workspace(self):
        _, (main, tests) = self.load()
        self.assertEqual(main.label, 'cmake/fixture/main')
        self.assertEqual(tests.label, 'cmake/fixture/tests')
        self.assertIn('AfterNightEngine', main.targets)
        self.assertEqual(sorted(tests.targets), ['EngineBenchCommon', 'Fuzz_EngineCodec', 'Test_EngineCore'])
        self.assertEqual((main.kind, tests.kind), ('cmake', 'cmake'))

    def test_without_a_registry_every_target_is_in_one_workspace(self):
        for name in fixture.REGISTRY_FILES:
            os.remove(os.path.join(self.root, name))
        _, (main, tests) = self.load()
        self.assertIn('Test_EngineCore', main.targets)
        self.assertEqual(tests.targets, {})
        self.assertEqual(main.expected, ())

    def test_a_workspace_expects_its_active_records_but_those_still_pending(self):
        _, (main, tests) = self.load()
        self.assertIn('AfterNightEngine', main.expected)
        self.assertNotIn('AfterNightCLI', main.expected)
        self.assertEqual(main.pending, ('AfterNightCLI',))
        self.assertEqual(sorted(tests.expected), ['EngineBenchCommon', 'Fuzz_EngineCodec', 'Test_EngineCore'])

    def test_the_compiler_is_the_toolchains_object(self):
        _, (main, _tests) = self.load()
        self.assertEqual((main.compiler, main.platform), ('clang-cl', 'windows'))

        def microsoft(document):
            for toolchain in document['toolchains']:
                toolchain['compiler']['id'] = 'MSVC'
                toolchain['compiler']['path'] = 'C:/VC/bin/Hostx64/x64/cl.exe'
        fixture.edit_reply(self.build, 'toolchains-v1', microsoft)
        _, (main, _tests) = self.load()
        self.assertEqual(main.compiler, 'msvc')

    def test_a_binary_its_import_library_and_its_symbols_are_artifacts(self):
        targets, _ = self.load()
        engine = targets['AfterNightEngine']
        self.assertIn(('target binary', self.path('bin', 'fixture', 'release', 'AfterNightEngine.dll')),
                      engine.artifacts)
        self.assertIn(('import library', self.path('build', 'cmake', 'fixture', 'lib', 'AfterNightEngine.lib')),
                      engine.artifacts)
        self.assertIn(('symbol file', self.path('bin', 'fixture', 'release', 'AfterNightEngine.pdb')),
                      engine.artifacts)
        self.assertIn(('intermediate directory',
                       self.path('build', 'cmake', 'fixture', 'CMakeFiles', 'AfterNightEngine.dir')),
                      engine.artifacts)
        self.assertEqual(engine.outputs, ['AfterNightEngine.dll'])
        self.assertTrue(graph.produces_static_library(targets['EngineBenchCommon']))
        self.assertFalse(graph.produces_static_library(engine))

    def test_sources_are_the_compiled_ones_the_project_names(self):
        """A header is not compiled, and the unit CMake writes to make a precompiled header is not a source."""
        targets, _ = self.load()
        self.assertEqual(targets['AfterNightEngine'].sources, [
            self.path('src', 'AfterNightEngine', 'src', 'core', 'Status.cpp'),
            self.path('src', 'AfterNightEngine', 'src', 'backends', 'cpu', 'StretchCpu.cpp')])
        self.assertEqual(targets['AfterNightControls'].sources, [self.path('src', 'AfterNightControls', 'Controls.cpp')])

    def test_include_directories_and_defines_are_the_compile_groups(self):
        targets, _ = self.load()
        controls = targets['AfterNightControls']
        self.assertEqual(controls.include_dirs, [self.path('src', 'AfterNightEngine', 'include'),
                                                 self.path('src', 'AfterNightPlatform', 'include')])
        self.assertIn(self.path('deps', 'include'), targets['AfterNightEngine'].include_dirs)
        self.assertIn('_WINDLL', controls.defines)

    def test_a_link_to_a_library_of_the_build_names_its_import_library(self):
        targets, _ = self.load()
        processes = targets['AfterNightProcesses']
        for library in ('AfterNightControls', 'AfterNightEngine', 'AfterNightPlatform'):
            self.assertTrue(graph.links_project(processes, library), (library, processes.links))
            self.assertIn(library, processes.build_dependencies)
        self.assertIn(self.path('build', 'cmake', 'fixture', 'lib', 'AfterNightControls.lib'), processes.links)

    def test_an_imported_library_and_the_system_libraries_are_links_too(self):
        targets, _ = self.load()
        engine = targets['AfterNightEngine']
        self.assertTrue(any(graph.link_base_name(entry) == 'tbb12' for entry in engine.links), engine.links)
        self.assertIn('kernel32.lib', engine.links)
        self.assertFalse(any(graph.links_project(engine, other) for other in ('AfterNightPlatform', 'AfterNightControls')))

    def test_a_linker_option_among_the_libraries_is_not_a_link(self):
        """CMake lists a binary's run path among its link fragments with the libraries, and an imported target's
        interface options beside them; a link is a library."""
        def options_among_the_libraries(target):
            target['link']['commandFragments'][:0] = [
                {'fragment': '-Wl,-rpath,"\\$$ORIGIN"', 'role': 'libraries'},
                {'fragment': '-pthread', 'role': 'libraries'},
                {'fragment': '-ltbb', 'role': 'libraries'}]
        fixture.edit_target(self.build, 'AfterNightEngine', options_among_the_libraries)
        targets, _ = self.load()
        links = targets['AfterNightEngine'].links
        self.assertIn('-ltbb', links)
        self.assertFalse([link for link in links if link.startswith('-') and not link.startswith('-l')], links)

    def test_a_library_reached_through_a_static_library_is_not_a_link_of_the_program(self):
        """The program's link line names what the archive links; the archive's own links are read from the archive."""
        def archive_links_platform(target):
            target['linkLibraries'] = [{'id': fixture.target_id(self.build, 'AfterNightPlatform')}]
        fixture.edit_target(self.build, 'EngineBenchCommon', archive_links_platform)

        def program_line_names_it(target):
            target['link']['commandFragments'].insert(0, {'fragment': 'lib\\AfterNightPlatform.lib',
                                                          'role': 'libraries'})
        fixture.edit_target(self.build, 'Test_EngineCore', program_line_names_it)
        targets, (main, tests) = self.load()
        self.assertFalse(graph.links_project(targets['Test_EngineCore'], 'AfterNightPlatform'))
        self.assertTrue(graph.links_project(targets['EngineBenchCommon'], 'AfterNightPlatform'))
        self.assertEqual(graph.linked_static_libraries(tests, 'Test_EngineCore'), ['EngineBenchCommon'])

    def test_a_third_party_target_of_the_tree_is_an_external_library(self):
        """A third-party project built in the tree, its targets in the folder `third-party`, has no record and is no
        target of the build: a target that links one links an external library, by the file its link line names."""
        def third_party(target):
            target['folder'] = {'name': 'third-party'}
        fixture.edit_target(self.build, 'AfterNightControls', third_party)
        targets, _ = self.load()
        self.assertNotIn('AfterNightControls', targets)
        processes = targets['AfterNightProcesses']
        self.assertNotIn('AfterNightControls', processes.build_dependencies)
        self.assertIn('lib\\AfterNightControls.lib', processes.links)
        self.assertNotIn('AfterNightControls', dict(graph.cmake_tree_targets(self.root))['build/cmake/fixture'])

    def test_a_link_a_library_passes_on_is_its_interface_and_not_its_consumers_link(self):
        targets, _ = self.load()
        self.assertEqual(targets['AfterNightControls'].interface_links, [])
        platform = fixture.target_id(self.build, 'AfterNightPlatform')

        def public(target):
            target['interfaceLinkLibraries'] = [{'id': platform}]
            target['interfaceCompileDependencies'] = [{'id': platform}]
        fixture.edit_target(self.build, 'AfterNightControls', public)
        targets, _ = self.load()
        self.assertEqual(targets['AfterNightControls'].interface_links, ['AfterNightPlatform'])

    def test_a_static_library_passes_its_own_links_on_for_the_link_alone(self):
        """A static library's private links reach the program that links it as link items, not as usage requirements:
        CMake lists them among its interface links and nowhere else, and that is no first-party link passed on."""
        platform = fixture.target_id(self.build, 'AfterNightPlatform')

        def private(target):
            target['linkLibraries'] = [{'id': platform}]
            target['interfaceLinkLibraries'] = [{'id': platform}]
        fixture.edit_target(self.build, 'EngineBenchCommon', private)
        targets, _ = self.load()
        self.assertEqual(targets['EngineBenchCommon'].interface_links, [])

    def test_a_flag_on_every_unit_is_the_whole_targets_and_one_on_some_is_theirs(self):
        targets, _ = self.load()
        flags = targets['AfterNightEngine'].compile_flags
        self.assertIn(('the whole project', '/arch:AVX2'), flags)
        self.assertIn(('the whole project', '/clang:-ffp-contract=off'), flags)
        self.assertIn(('src/AfterNightEngine/src/backends/cpu/StretchCpu.cpp', '-maes'), flags)
        self.assertNotIn(('the whole project', '-maes'), flags)
        self.assertFalse(any(flag.startswith(('-I', '/Fo', '/Fd', '-D')) for _scope, flag in flags), flags)
        self.assertFalse(any('Status.cpp' in flag for _scope, flag in flags), flags)

    def test_a_precompiled_header_is_the_compile_groups_and_not_a_forced_include(self):
        targets, _ = self.load()
        controls = targets['AfterNightControls']
        self.assertEqual(controls.precompiled_headers,
                         [('the whole project', self.path('src', 'AfterNightControls', 'stdafx.h').replace('\\', '/'))])
        self.assertEqual(controls.forced_includes, [])
        self.assertEqual(targets['AfterNightEngine'].precompiled_headers, [])

    def test_a_forced_include_is_read_from_the_command(self):
        fixture.add_flag(self.build, 'StretchCpu.cpp', '/FIsrc/AfterNightEngine/Forced.h')
        targets, _ = self.load()
        self.assertEqual(targets['AfterNightEngine'].forced_includes,
                         [('src/AfterNightEngine/src/backends/cpu/StretchCpu.cpp', 'src/AfterNightEngine/Forced.h')])

    def test_the_gnu_spelling_of_a_forced_include_through_the_driver_is_read_too(self):
        self.assertEqual(graph.compile_options(['clang++', '-Xclang', '-include', '-Xclang', 'Forced.h', '-O3',
                                                '-I/r/src', '-o', 'x.o', '-c', '/r/src/x.cpp'], '/r/src/x.cpp', 'gnu'),
                         (['-O3', '-c'], ['Forced.h']))

    def test_a_tree_with_no_reply_is_no_tree(self):
        os.makedirs(os.path.join(self.root, 'empty'))
        self.assertIsNone(graph.load_cmake_tree(os.path.join(self.root, 'empty'), self.root))

    def test_a_reply_that_lacks_an_object_the_checks_read_is_refused(self):
        index = glob.glob(os.path.join(fixture.reply_directory(self.build), 'index-*.json'))[0]
        fixture.edit_json(index, lambda document: document['reply'].pop('toolchains-v1') and None)
        with self.assertRaises(graph.CMakeReplyError) as raised:
            graph.load_cmake_tree(self.build, self.root)
        self.assertIn('holds no toolchains object', str(raised.exception))

    def test_every_configured_tree_under_the_trees_directory_is_found(self):
        fixture.materialize(self.root, preset='second')
        os.makedirs(os.path.join(self.root, 'build', 'cmake', 'never-configured'))
        self.assertEqual([label for label, _directory in graph.cmake_tree_directories(self.root)],
                         ['cmake/fixture', 'cmake/second'])


class CMakeFreshnessTests(CMakeFrontEndCase):
    def test_a_tree_configured_after_every_input_is_current(self):
        self.assertEqual(graph.cmake_stale_inputs(self.build), [])

    def test_an_input_changed_since_the_configure_makes_the_tree_stale(self):
        later = time.time() + 60
        registry = os.path.join(self.root, 'CMakeLists.txt')
        os.utime(registry, (later, later))
        self.assertEqual(graph.cmake_stale_inputs(self.build), [os.path.normpath(registry)])

    def test_the_registry_is_among_the_inputs_once_the_configure_declares_it(self):
        path = os.path.join(self.root, 'build', 'scripts', 'tools', 'consumer_targets.txt')
        fixture.edit_reply(self.build, 'cmakeFiles-v1',
                           lambda document: document['inputs'].append({'path': 'build/scripts/tools/consumer_targets.txt'}))
        self.assertEqual(graph.cmake_stale_inputs(self.build), [])
        later = time.time() + 60
        os.utime(path, (later, later))
        self.assertEqual(graph.cmake_stale_inputs(self.build), [os.path.normpath(path)])

    def test_cmakes_own_modules_and_generated_files_are_not_inputs_a_change_to_the_tree_makes(self):
        def outside(document):
            document['inputs'].append({'isCMake': True, 'path': os.path.join(self.root, 'missing-module.cmake')})
            document['inputs'].append({'isGenerated': True, 'path': 'build/cmake/fixture/missing.cmake'})
        fixture.edit_reply(self.build, 'cmakeFiles-v1', outside)
        self.assertEqual(graph.cmake_stale_inputs(self.build), [])

    def test_an_input_that_is_gone_makes_the_tree_stale(self):
        os.remove(os.path.join(self.root, 'CMakeLists.txt'))
        self.assertEqual(graph.cmake_stale_inputs(self.build), [os.path.normpath(os.path.join(self.root, 'CMakeLists.txt'))])


class CMakeRunnableTreeTests(CMakeFrontEndCase):
    """A configured tree as the campaign runners read it: where its binaries are, its configuration, what it makes and
    what it is instrumented with."""

    def test_an_ordinary_tree_names_its_runnable_directory_and_its_binaries(self):
        tree = graph.cmake_runnable_tree(self.build)
        self.assertEqual(os.path.normcase(tree.directory), os.path.normcase(self.path('bin', 'fixture', 'release')))
        self.assertEqual(tree.config, 'release')
        self.assertEqual(tree.instrumentation, 'none')
        self.assertIn('Test_EngineCore', tree.targets)
        self.assertIn('Fuzz_EngineCodec', tree.targets)
        self.assertNotIn('runtime', tree.targets)
        self.assertEqual(tree.label, 'cmake/fixture')

    def test_the_instrumentation_is_the_one_its_options_ask_for(self):
        fixture.set_cache(self.build, 'AFTERNIGHT_SANITIZE', 'address')
        self.assertEqual(graph.cmake_runnable_tree(self.build).instrumentation, 'address')
        fixture.set_cache(self.build, 'AFTERNIGHT_SANITIZE', '')
        fixture.set_cache(self.build, 'AFTERNIGHT_FUZZ', 'ON')
        self.assertEqual(graph.cmake_runnable_tree(self.build).instrumentation, 'fuzzer')
        fixture.set_cache(self.build, 'AFTERNIGHT_FUZZ', 'OFF')
        self.assertEqual(graph.cmake_runnable_tree(self.build).instrumentation, 'none')

    def test_a_directory_that_holds_no_configured_tree_is_refused(self):
        empty = os.path.join(self.root, 'build', 'cmake', 'empty')
        os.makedirs(empty)
        with self.assertRaises(graph.CMakeReplyError) as raised:
            graph.cmake_runnable_tree(empty)
        self.assertIn('configure', str(raised.exception))

    def test_a_tree_that_names_no_runnable_directory_is_refused(self):
        fixture.edit_reply(self.build, 'cache-v2', lambda document: document.update(entries=[
            entry for entry in document['entries'] if entry['name'] != 'AN_RUNNABLE_DIRECTORY']))
        with self.assertRaises(graph.CMakeReplyError) as raised:
            graph.cmake_runnable_tree(self.build)
        self.assertIn('AN_RUNNABLE_DIRECTORY', str(raised.exception))


if __name__ == '__main__':
    unittest.main(verbosity=2)
