# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for check_build_graph.

Run with:
    python build/scripts/tools/check_build_graph_test.py

Most cases build a tree in memory - the targets of both workspaces, as the reader of a configured tree gives them - and
ask the rules about it, so the suite needs nothing from the real repository and configures nothing. The last cases run
over the fixture project's configured CMake tree, put back by cmake_tree_fixture.py under a temporary checkout, through
the command itself.
"""

from __future__ import annotations

import io
import os
import shutil
import sys
import tempfile
import time
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import check_build_graph as graph  # noqa: E402
import cmake_tree_fixture as fixture  # noqa: E402


ENGINE_INCLUDE = os.path.join('..', '..', 'src', 'AfterNightEngine', 'include')
ENGINE_SOURCE = os.path.join('..', '..', 'src', 'AfterNightEngine', 'src', 'core', 'LibraryInfo.cpp')

# The engine the product's targets link.
PRODUCT_ENGINE = graph.ENGINE_PROJECT

# The tree an in-memory case builds, as a configured tree's label reads.
LABEL = 'cmake/fixture'


def make_target(directory, name, target=None, includes='', links='', sources=(), outdir='', intdir='',
                targetext='.dll', importlib='', pdb=''):
    """A target as the reader of a configured tree gives it: what it links, includes and compiles, each list `;`
    separated, and what it writes - its binary in its output directory with its symbols beside it unless they are named,
    or its binary's name alone when it names no directory; its import library, its object directory."""
    model = graph.Target(name, os.path.join(directory, name))
    model.links.extend(entry for entry in links.split(';') if entry)
    model.include_dirs.extend(entry for entry in includes.split(';') if entry)
    model.sources.extend(sources)
    if importlib:
        model.add_artifact('import library', importlib)
    if pdb:
        model.add_artifact('symbol file', pdb)
    if intdir:
        model.add_artifact('intermediate directory', intdir)
    binary = target or name
    model.outputs.append(binary)
    if outdir:
        model.add_artifact('target binary', outdir.rstrip('/\\') + os.sep + binary + targetext)
        if targetext.lower() in ('.dll', '.exe') and not pdb:
            model.add_artifact('symbol file', outdir.rstrip('/\\') + os.sep + binary + '.pdb')
    else:
        model.add_artifact('target binary name', binary + targetext)
    return model


class TreeCase(unittest.TestCase):
    """Builds a minimal but structurally faithful tree in memory: the product's targets and the test side's, each
    linking and built after what the build of record has it link."""

    def setUp(self):
        self.root = tempfile.mkdtemp(prefix='an-graph-test-')
        self.main = os.path.join(self.root, 'build', 'cmake', 'fixture')
        self.tests = self.main
        self.addCleanup(shutil.rmtree, self.root, True)
        self.workspaces = None

    def build_tree(self, extra_main=(), extra_tests=(), engine_links='', engine_includes=None,
                   engine_sources=None, consumer_links=PRODUCT_ENGINE + '.lib',
                   main_dependencies=None, drop_main=(), drop_tests=(), adapter_links=None,
                   main_overrides=None, test_overrides=None):
        main_overrides = main_overrides or {}
        test_overrides = test_overrides or {}
        main = graph.Workspace(LABEL + '/main', graph.EXPECTED_MAIN_PROJECTS)
        tests = graph.Workspace(LABEL + '/tests', graph.EXPECTED_TEST_PROJECTS)
        for workspace in (main, tests):
            workspace.compiler, workspace.platform = 'msvc', 'windows'

        def add(workspace, name, kwargs, after):
            target = make_target(self.main, name, **kwargs)
            target.build_dependencies.extend(after)
            workspace.targets[name] = target

        main_after = {}
        main_kwargs = {}
        for name in graph.EXPECTED_MAIN_PROJECTS:
            if name in drop_main:
                continue
            # The platform library links nothing of this workspace, as an engine does not, and the style plugin
            # links the Controls library whose theme it draws.
            links = '' if name in graph.ENGINE_PROJECTS + (graph.PLATFORM_PROJECT,) else consumer_links
            built_after = PRODUCT_ENGINE
            if name == graph.STYLE_PLUGIN_PROJECT:
                links, built_after = graph.STYLE_PLUGIN_THROUGH + '.lib', graph.STYLE_PLUGIN_THROUGH
            # The engine-free extension boundary: the Lite host links the protocol library alone, which links nothing.
            for boundary, allowed in graph.EXTENSION_BOUNDARY:
                if name == boundary:
                    links = ';'.join(project + '.lib' for project in allowed)
                    built_after = allowed[0] if allowed else built_after
            kwargs = dict({'links': links}, **main_overrides.get(name, {}))
            # A target that links another one of this workspace also builds after it.
            main_kwargs[name] = kwargs
            main_after[name] = [built_after] if kwargs['links'] else []
        if graph.ENGINE_PROJECT not in drop_main:
            main_kwargs[graph.ENGINE_PROJECT] = {
                'links': engine_links, 'includes': ENGINE_INCLUDE if engine_includes is None else engine_includes,
                'sources': (ENGINE_SOURCE,) if engine_sources is None else engine_sources}
            main_after[graph.ENGINE_PROJECT] = []
        # The optional adapters, which every tree makes and which link the engine's published surface. Overridable per
        # case, because what these rules are about is a link line that is wrong in one direction or the other.
        for adapter in sorted(graph.OPTIONAL_ADAPTER_SUITES):
            if adapter in drop_main:
                continue
            links = adapter_links.get(adapter, 'AfterNightEngine.lib') if adapter_links else 'AfterNightEngine.lib'
            main_kwargs[adapter] = {'links': links, 'includes': ENGINE_INCLUDE}
            main_after[adapter] = [graph.ENGINE_PROJECT]
        for name, kwargs in extra_main:
            main_kwargs[name] = kwargs
            main_after[name] = []
        main_after.update(main_dependencies or {})
        for name, kwargs in main_kwargs.items():
            add(main, name, kwargs, main_after.get(name, []))

        for name in graph.EXPECTED_TEST_PROJECTS:
            if name in drop_tests:
                continue
            if graph.is_engine_target(name):
                links = 'AfterNightEngine.lib;gtest.lib'
            elif name == graph.PLATFORM_SUITE:
                links = 'AfterNightPlatform.lib;gtest.lib'
            else:
                links = PRODUCT_ENGINE + '.lib;gtest.lib'
            kwargs = dict({'links': links}, **test_overrides.get(name, {}))
            add(tests, name, kwargs, self.built_after(kwargs['links'], main))
        for name, kwargs in extra_tests:
            add(tests, name, kwargs, self.built_after(kwargs.get('links', ''), main, tests))
        self.workspaces = [main, tests]

    @staticmethod
    def built_after(links, *workspaces):
        """What a target that links `links` builds after: every library of the tree it links."""
        linked = [graph.link_base_name(entry) for entry in links.split(';') if entry]
        return sorted({name for name in linked for workspace in workspaces if name in workspace.targets})

    def run_check(self):
        """The command's verdict over this tree: its problems, as the command writes them, and its exit status."""
        workspaces = self.workspaces or [graph.Workspace(LABEL + '/main', graph.EXPECTED_MAIN_PROJECTS),
                                         graph.Workspace(LABEL + '/tests', graph.EXPECTED_TEST_PROJECTS)]
        problems = graph.findings(self.root, [(LABEL, workspaces)])
        lines = ['inspected trees: %s' % LABEL] + problems
        lines.append('%d build-graph problem(s)' % len(problems) if problems else 'build graph ok')
        return (1 if problems else 0), '\n'.join(lines) + '\n'


class CleanTreeTests(TreeCase):
    def test_clean_tree_passes(self):
        self.build_tree()
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def test_reports_which_trees_were_inspected(self):
        self.build_tree()
        _, output = self.run_check()
        self.assertIn(LABEL, output)



class MissingProjectTests(TreeCase):
    def test_missing_pre_existing_project_fails(self):
        self.build_tree(drop_main=('AfterNightProcesses',))
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightProcesses', output)

    def test_missing_pre_existing_test_project_fails(self):
        self.build_tree(drop_tests=('Test_Persistence',))
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('Test_Persistence', output)

    def test_missing_engine_fails(self):
        self.build_tree(drop_main=(graph.ENGINE_PROJECT,))
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn(graph.ENGINE_PROJECT, output)



class EngineTestProjectTests(TreeCase):

    def test_engine_test_project_linking_the_engine_passes(self):
        self.build_tree(extra_tests=[('Test_EngineCore', {'links': 'AfterNightEngine.lib;gtest.lib',
                                                        'includes': ENGINE_INCLUDE})])
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def test_engine_test_project_linking_another_first_party_library_fails(self):
        """Any AfterNight component but the engine would break self-containment."""
        self.build_tree(extra_tests=[('Test_EngineCore', {'links': 'AfterNightControls.lib'})])
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightControls', output)

    def test_engine_test_project_including_another_first_party_tree_fails(self):
        self.build_tree(extra_tests=[('Test_EngineCore', {
            'links': 'AfterNightEngine.lib',
            'includes': os.path.join('..', '..', 'src', 'AfterNightProcesses')})])
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightProcesses', output)

    def test_engine_test_project_including_the_engines_private_tree_fails(self):
        self.build_tree(extra_tests=[('Test_EnginePublicHeaders', {
            'links': 'AfterNightEngine.lib',
            'includes': os.path.join('..', '..', 'src', 'AfterNightEngine', 'src')})])
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('private', output)

    def test_the_engine_itself_may_use_its_own_private_tree(self):
        self.build_tree(engine_includes=ENGINE_INCLUDE + ';' +
                        os.path.join('..', '..', 'src', 'AfterNightEngine', 'src'))
        code, output = self.run_check()
        self.assertEqual(code, 0, output)


    def test_fuzz_target_linking_the_engine_passes(self):
        """A fuzz target is an engine target: it links the engine and nothing else of AfterNight's."""
        self.build_tree(extra_tests=[('Fuzz_EngineCodec', {'links': 'AfterNightEngine.lib',
                                                         'includes': ENGINE_INCLUDE})])
        code, output = self.run_check()
        self.assertEqual(code, 0, output)


    def test_the_fault_suite_is_expected_to_exist(self):
        """The fault campaign's suite is part of the floor: losing it would lose the campaign."""
        self.assertIn('Test_EngineFaults', graph.EXPECTED_TEST_PROJECTS)

    def test_the_fault_suite_is_an_engine_target(self):
        """It links the engine like every other suite, and is held to an engine target's rules."""
        self.assertTrue(graph.is_engine_target('Test_EngineFaults'))


    def test_the_benchmark_layers_suite_is_not_an_engine_target(self):
        """It shares the benchmark layer's prefix, not this engine's, and links no engine."""
        self.assertFalse(graph.is_engine_target('Test_EngineBenchCommon'))
        self.assertTrue(graph.is_engine_target(graph.BENCH_RUNNER))

    def test_fuzz_target_including_the_engines_private_tree_fails(self):
        self.build_tree(extra_tests=[('Fuzz_EngineCodec', {
            'links': 'AfterNightEngine.lib',
            'includes': os.path.join('..', '..', 'src', 'AfterNightEngine', 'src')})])
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('private', output)


class LinkedStaticLibraryTests(TreeCase):
    """An engine target's isolation has to hold through the code it links, not only its own.

    The benchmark runner links a static library of engine-neutral fixtures, and a static library
    is not a boundary: its objects end up inside the executable. So a forbidden include directory, a
    source or an import library named by that library reaches the runner exactly as if the runner had
    named it, while every line of the runner's own project stays clean.
    """

    def engine_runner(self, library_kwargs):
        return [('EngineBenchCommon', dict(library_kwargs, targetext='.lib')),
                ('AfterNightEngineBench',
                 {'links': 'EngineBenchCommon.lib;AfterNightEngine.lib',
                  'includes': ENGINE_INCLUDE})]


    def test_a_clean_linked_static_library_passes(self):
        self.build_tree(extra_tests=self.engine_runner({'includes': os.path.join('..', '..', 'src',
                                                                                 'AfterNightBench', 'common')}))
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def test_the_reach_is_followed_through_two_static_libraries(self):
        self.build_tree(extra_tests=[
            ('BenchFixtures', {'links': 'AfterNightControls.lib', 'targetext': '.lib'}),
            ('EngineBenchCommon', {'links': 'BenchFixtures.lib', 'targetext': '.lib'}),
            ('AfterNightEngineBench', {'links': 'EngineBenchCommon.lib;AfterNightEngine.lib',
                                            'includes': ENGINE_INCLUDE})])
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('BenchFixtures', output)

    def test_a_shared_library_is_not_followed(self):
        """An import library is a boundary: the code behind it is not linked into the consumer."""
        self.build_tree(extra_tests=[
            ('AfterNightEngineBench', {'links': 'AfterNightEngine.lib', 'includes': ENGINE_INCLUDE})])
        code, output = self.run_check()
        self.assertEqual(code, 0, output)


class RunnerEngineTests(TreeCase):
    """A runner that links no engine still writes a result file; nothing else would notice."""


    def test_the_engine_runner_without_an_engine_fails(self):
        self.build_tree(extra_tests=[('AfterNightEngineBench', {'links': 'EngineBenchCommon.lib'})])
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightEngineBench', output)


class OutputCollisionTests(TreeCase):
    def test_two_projects_producing_one_binary_fail(self):
        self.build_tree(extra_main=[('AfterNightClone', {'target': graph.ENGINE_PROJECT})])
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn(graph.ENGINE_PROJECT, output)

    def test_two_projects_sharing_an_intermediate_directory_fail(self):
        shared = os.path.join('..', '..', 'obj', 'shared')
        self.build_tree(extra_main=[
            ('FirstExtra', {'intdir': shared}),
            ('SecondExtra', {'intdir': shared}),
        ])
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('intermediate directory', output)

    def test_two_projects_producing_one_import_library_fail(self):
        shared = os.path.join('..', '..', 'lib', 'SharedEngine.lib')
        self.build_tree(extra_main=[
            ('FirstExtra', {'importlib': shared}),
            ('SecondExtra', {'importlib': shared}),
        ])
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('import library', output)

    def test_two_projects_producing_one_program_database_fail(self):
        shared = os.path.join('..', '..', 'bin', 'SharedEngine.pdb')
        self.build_tree(extra_main=[
            ('FirstExtra', {'pdb': shared}),
            ('SecondExtra', {'pdb': shared}),
        ])
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('symbol file', output)


class CrossTreeCollisionTests(unittest.TestCase):
    """Two configured trees may not write to one object directory, binary or symbol file.

    Stated against the function rather than against a pair of configured trees, because what is being checked is the
    comparison itself: the same target exists in both trees and only the preset each was configured by distinguishes
    their output.
    """

    # A configured tree names every artifact by its absolute path.
    CHECKOUT = os.path.abspath(os.path.join(os.sep, 'checkout'))

    @classmethod
    def tree(cls, preset, name, intermediate, binary):
        label = 'cmake/' + preset
        target = graph.Target(name, os.path.join(cls.CHECKOUT, 'build', 'cmake', preset, name))
        target.add_artifact('intermediate directory', os.path.join(cls.CHECKOUT, intermediate))
        target.add_artifact('target binary', os.path.join(cls.CHECKOUT, binary))
        target.add_artifact('target binary name', os.path.basename(binary))
        workspace = graph.Workspace(label, ())
        workspace.targets[name] = target
        return (label, [workspace])

    def check(self, *trees):
        return graph.check_cross_tree_collisions(list(trees))

    def test_separate_object_trees_pass(self):
        problems = self.check(
            self.tree('msvc-release', 'Test_EngineImage', 'build/cmake/msvc-release/CMakeFiles/Test_EngineImage.dir',
                      'bin/msvc/release/Test_EngineImage.exe'),
            self.tree('clang-cl-release', 'Test_EngineImage',
                      'build/cmake/clang-cl-release/CMakeFiles/Test_EngineImage.dir',
                      'bin/clang-cl/release/Test_EngineImage.exe'))
        self.assertEqual(problems, [])

    def test_one_object_tree_shared_by_two_toolchains_fails(self):
        problems = self.check(
            self.tree('msvc-release', 'Test_EngineImage', 'build/cmake/msvc-release/CMakeFiles/Test_EngineImage.dir',
                      'bin/msvc/release/Test_EngineImage.exe'),
            self.tree('clang-cl-release', 'Test_EngineImage',
                      'build/cmake/msvc-release/CMakeFiles/Test_EngineImage.dir',
                      'bin/clang-cl/release/Test_EngineImage.exe'))
        self.assertEqual(len(problems), 1)
        self.assertIn('intermediate directory', problems[0])
        self.assertIn('cmake/msvc-release', problems[0])
        self.assertIn('cmake/clang-cl-release', problems[0])

    def test_one_binary_written_by_two_toolchains_fails(self):
        problems = self.check(
            self.tree('msvc-release', 'Test_EngineImage', 'build/cmake/msvc-release/CMakeFiles/Test_EngineImage.dir',
                      'bin/msvc/release/Test_EngineImage.exe'),
            self.tree('clang-cl-release', 'Test_EngineImage',
                      'build/cmake/clang-cl-release/CMakeFiles/Test_EngineImage.dir',
                      'bin/msvc/release/Test_EngineImage.exe'))
        self.assertEqual(len(problems), 1)
        self.assertIn('target binary', problems[0])

    def test_the_shared_binary_name_is_not_a_collision(self):
        """Every tree writes a file of the same name; only a shared path is the fault."""
        problems = self.check(
            self.tree('msvc-release', 'Test_EngineImage', 'build/cmake/msvc-release/CMakeFiles/Test_EngineImage.dir',
                      'bin/msvc/release/Test_EngineImage.exe'),
            self.tree('linux-release', 'Test_EngineImage', 'build/cmake/linux-release/CMakeFiles/Test_EngineImage.dir',
                      'bin/clang/release/Test_EngineImage'))
        self.assertEqual(problems, [])

    def test_one_tree_alone_cannot_collide_with_itself(self):
        problems = self.check(
            self.tree('msvc-release', 'Test_EngineImage', 'build/cmake/msvc-release/CMakeFiles/Test_EngineImage.dir',
                      'bin/msvc/release/Test_EngineImage.exe'))
        self.assertEqual(problems, [])


class EmptyTreeTests(TreeCase):
    def test_a_tree_without_targets_fails_loudly(self):
        """A reader that silently reads nothing must never read as a pass."""
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('no target of the build', output)


class OptionalAdapterTests(TreeCase):
    """The optional adapter's two link rules, read from both ends."""

    def test_clean_tree_with_the_adapter_passes(self):
        self.build_tree()
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def test_adapter_that_does_not_link_the_engine_fails(self):
        self.build_tree(adapter_links={'AfterNightEnginePythonAdapter': 'python314.lib'})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightEnginePythonAdapter does not link AfterNightEngine', output)

    def test_the_engine_linking_an_adapter_fails(self):
        self.build_tree(engine_links='AfterNightEnginePythonAdapter.lib')
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('an optional adapter is never a dependency of the engine', output)

    def test_another_suite_linking_an_adapter_fails(self):
        self.build_tree(extra_tests=[(
            'Test_EngineImage2',
            {'links': 'AfterNightEngine.lib;AfterNightEnginePythonAdapter.lib'})])
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('only Test_EnginePythonAdapter may link an optional adapter', output)

    def test_the_adapters_own_suite_may_link_it(self):
        self.build_tree(extra_tests=[(
            'Test_EnginePythonAdapter',
            {'links': 'AfterNightEngine.lib;AfterNightEnginePythonAdapter.lib;gtest.lib'})])
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def adapter_problems(self):
        """The optional adapters' link rules alone, over the test workspace: whether a consumer may reach the engine
        at all is the target registry's, which a synthetic tree does not carry."""
        tests = self.workspaces[1]
        return graph.check_optional_adapters(tests)

    def test_no_product_library_may_link_the_adapter(self):
        self.build_tree(main_overrides={'AfterNightProcesses': {
            'links': 'AfterNightControls.lib;AfterNightEngine.lib;AfterNightEnginePythonAdapter.lib'}})
        main = self.workspaces[0]
        problems = graph.check_optional_adapters(main)
        expected = ('AfterNightProcesses links AfterNightEnginePythonAdapter; only Test_EnginePythonAdapter '
                    'may link an optional adapter')
        self.assertTrue(any(expected in problem for problem in problems), problems)

    def test_a_suite_of_the_product_may_not_link_the_adapter(self):
        self.build_tree(extra_tests=[(
            'Test_ProcessesSpatial',
            {'links': 'AfterNightEngine.lib;AfterNightEnginePythonAdapter.lib;gtest.lib'})])
        problems = self.adapter_problems()
        expected = ('Test_ProcessesSpatial links AfterNightEnginePythonAdapter; only Test_EnginePythonAdapter '
                    'may link an optional adapter')
        self.assertTrue(any(expected in problem for problem in problems), problems)

    def test_a_product_target_building_after_an_adapter_fails(self):
        self.build_tree(main_dependencies={
            'AfterNightApp': [PRODUCT_ENGINE,
                                      'AfterNightEnginePythonAdapter']})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('has taken a dependency on an optional adapter', output)

    def test_a_missing_adapter_project_fails(self):
        self.build_tree(drop_main=('AfterNightEnginePythonAdapter',))
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('target AfterNightEnginePythonAdapter is not made', output)


class PlatformIsolationTests(TreeCase):
    """The platform library reaches no engine, no Qt and no other product library; its suite reaches it alone."""

    def test_platform_library_linking_the_engine_fails(self):
        self.build_tree(main_overrides={graph.PLATFORM_PROJECT: {'links': PRODUCT_ENGINE + '.lib'}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightPlatform links ' + PRODUCT_ENGINE, output)

    def test_platform_library_linking_the_engines_debug_library_fails(self):
        self.build_tree(main_overrides={graph.PLATFORM_PROJECT: {'links': 'AfterNightEngine_d.lib'}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightPlatform links AfterNightEngine', output)

    def test_platform_library_including_an_engine_tree_fails(self):
        self.build_tree(main_overrides={graph.PLATFORM_PROJECT: {'includes': ENGINE_INCLUDE}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightPlatform includes', output)

    def test_platform_library_linking_qt_fails(self):
        self.build_tree(main_overrides={graph.PLATFORM_PROJECT: {'links': 'Qt6Cored.lib'}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightPlatform reaches Qt', output)

    def test_platform_library_including_qt_fails(self):
        qt_include = os.path.join('..', '..', 'Qt6', '6.10.3', 'msvc2022_64', 'include')
        self.build_tree(main_overrides={graph.PLATFORM_PROJECT: {'includes': qt_include}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightPlatform reaches Qt', output)

    def test_platform_library_compiling_a_foreign_source_fails(self):
        foreign = os.path.join('..', '..', 'src', 'AfterNightControls', 'app', 'SessionConsoleBridge.cpp')
        own = os.path.join('..', '..', 'src', 'AfterNightPlatform', 'src', 'Logging.cpp')
        self.build_tree(main_overrides={graph.PLATFORM_PROJECT: {'sources': (own, foreign)}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('SessionConsoleBridge.cpp', output)
        self.assertNotIn('Logging.cpp', output)

    def test_platform_library_compiling_a_source_outside_every_product_tree_fails(self):
        # A vendored source belongs to no first-party project, so only the own-sources rule can refuse it.
        vendored = os.path.join('..', '..', '3rdparty', 'crashpad', 'client', 'crashpad_client_linux.cc')
        own = os.path.join('..', '..', 'src', 'AfterNightPlatform', 'src', 'CrashHandler.cpp')
        self.build_tree(main_overrides={graph.PLATFORM_PROJECT: {'sources': (own, vendored)}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('crashpad_client_linux.cc, which is not one of its own sources', output)
        self.assertNotIn('CrashHandler.cpp', output)

    def test_platform_suite_linking_the_engine_fails(self):
        self.build_tree(test_overrides={graph.PLATFORM_SUITE: {
            'links': 'AfterNightPlatform.lib;' + PRODUCT_ENGINE + '.lib'}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('Test_Platform links ' + PRODUCT_ENGINE, output)

    def test_platform_suite_linking_the_platform_library_passes(self):
        self.build_tree()
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def test_lite_host_linking_the_platform_library_fails(self):
        self.build_tree(main_overrides={'AfterNightExtensionHostLite': {'links': 'AfterNightPlatform.lib'}},
                        main_dependencies={'AfterNightExtensionHostLite': ['AfterNightPlatform']})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightExtensionHostLite links AfterNightPlatform', output)
        self.assertIn('AfterNightExtensionHostLite builds after AfterNightPlatform', output)

    def test_protocol_including_the_platform_library_fails(self):
        platform_include = os.path.join('..', '..', 'src', 'AfterNightPlatform', 'include')
        self.build_tree(main_overrides={'AfterNightExtensionProtocol': {'includes': platform_include}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightExtensionProtocol includes', output)


class ExtensionBoundaryTests(TreeCase):
    """The licensing boundary: the Lite host reaches the protocol library alone, and the protocol library nothing."""

    def test_the_boundary_linking_what_it_always_linked_passes(self):
        self.build_tree()
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def test_the_lite_host_linking_controls_fails(self):
        self.build_tree(main_overrides={'AfterNightExtensionHostLite': {
                            'links': 'AfterNightExtensionProtocol.lib;AfterNightControls.lib'}},
                        main_dependencies={'AfterNightExtensionHostLite': [
                            'AfterNightExtensionProtocol', 'AfterNightControls']})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightExtensionHostLite links AfterNightControls; the engine-free extension boundary '
                      "reaches AfterNightExtensionProtocol of AfterNight's", output)
        self.assertIn('AfterNightExtensionHostLite builds after AfterNightControls', output)

    def test_the_lite_host_linking_the_engine_fails(self):
        self.build_tree(main_overrides={'AfterNightExtensionHostLite': {
            'links': 'AfterNightExtensionProtocol.lib;' + PRODUCT_ENGINE + '.lib'}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightExtensionHostLite links %s; the engine-free extension boundary reaches '
                      "AfterNightExtensionProtocol of AfterNight's" % PRODUCT_ENGINE, output)

    def test_the_lite_host_including_the_controls_tree_fails(self):
        controls_include = os.path.join('..', '..', 'src', 'AfterNightControls')
        self.build_tree(main_overrides={'AfterNightExtensionHostLite': {'includes': controls_include}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightExtensionHostLite includes %s from the AfterNightControls tree' % controls_include,
                      output)

    def test_the_protocol_library_linking_controls_fails(self):
        self.build_tree(main_overrides={'AfterNightExtensionProtocol': {'links': 'AfterNightControls.lib'}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightExtensionProtocol links AfterNightControls; the engine-free extension boundary '
                      "reaches nothing of AfterNight's", output)


class StylePluginIsolationTests(TreeCase):
    """The style plugin reaches the engine only through the Controls library whose theme it draws."""

    def test_style_plugin_linking_controls_alone_passes(self):
        self.build_tree(main_overrides={graph.STYLE_PLUGIN_PROJECT: {'links': 'AfterNightControls.lib'}},
                        main_dependencies={'AfterNightStylePlugin': ['AfterNightControls']})
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def test_style_plugin_linking_the_engine_fails(self):
        self.build_tree(main_overrides={graph.STYLE_PLUGIN_PROJECT: {
            'links': 'AfterNightControls.lib;AfterNightEngine.lib'}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightStylePlugin links AfterNightEngine; the style plugin reaches the engine only '
                      'through AfterNightControls', output)

    def test_style_plugin_linking_another_product_library_fails(self):
        self.build_tree(main_overrides={graph.STYLE_PLUGIN_PROJECT: {
            'links': 'AfterNightControls.lib;AfterNightProcesses.lib'}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightStylePlugin links AfterNightProcesses', output)

    def test_style_plugin_searching_an_engine_tree_fails(self):
        self.build_tree(main_overrides={graph.STYLE_PLUGIN_PROJECT: {'includes': ENGINE_INCLUDE}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightStylePlugin includes', output)
        self.assertIn('from the AfterNightEngine tree', output)


RUNTIME_INCLUDE = os.path.join('..', '..', 'src', 'AfterNightConsumerRuntime', 'include')
RUNTIME_SOURCE = os.path.join('..', '..', 'src', 'AfterNightConsumerRuntime', 'src', 'SessionCore.cpp')
PLATFORM_INCLUDE = os.path.join('..', '..', 'src', 'AfterNightPlatform', 'include')


class ConsumerRuntimeIsolationTests(TreeCase):
    """The consumer runtime reaches the engine and the platform library and nothing else; nothing below it reaches
    it."""

    def runtime_problems(self, runtime=None, suite=None, main_overrides=None):
        runtime = dict({'links': 'AfterNightEngine.lib;AfterNightPlatform.lib',
                        'includes': ';'.join((RUNTIME_INCLUDE, ENGINE_INCLUDE, PLATFORM_INCLUDE)),
                        'sources': (RUNTIME_SOURCE,)}, **(runtime or {}))
        suite = dict({'links': 'AfterNightConsumerRuntime.lib;AfterNightEngine.lib;AfterNightPlatform.lib;gtest.lib',
                      'includes': ';'.join((RUNTIME_INCLUDE, ENGINE_INCLUDE, PLATFORM_INCLUDE))}, **(suite or {}))
        self.build_tree(extra_main=[(graph.CONSUMER_RUNTIME_PROJECT, runtime)],
                        extra_tests=[(graph.CONSUMER_RUNTIME_SUITE, suite)], main_overrides=main_overrides)
        main = self.workspaces[0]
        tests = self.workspaces[1]
        return graph.check_consumer_runtime_isolation(main) + graph.check_consumer_runtime_isolation(tests)

    def test_the_runtime_on_the_new_engine_and_the_platform_library_passes(self):
        self.assertEqual(self.runtime_problems(), [])


    def test_the_runtime_linking_a_product_library_fails(self):
        problems = self.runtime_problems(runtime={'links': 'AfterNightEngine.lib;AfterNightControls.lib'})
        self.assertTrue(any('AfterNightConsumerRuntime links AfterNightControls' in problem for problem in problems),
                        problems)

    def test_the_runtime_reaching_qt_fails(self):
        qt_include = os.path.join('..', '..', 'Qt6', '6.10.3', 'msvc2022_64', 'include')
        problems = self.runtime_problems(runtime={'includes': qt_include})
        self.assertTrue(any('AfterNightConsumerRuntime reaches Qt' in problem for problem in problems), problems)

    def test_the_runtime_reaching_python_fails(self):
        problems = self.runtime_problems(runtime={'links': 'AfterNightEngine.lib;python314.lib'})
        self.assertTrue(any('AfterNightConsumerRuntime reaches Python' in problem for problem in problems), problems)

    def test_the_runtime_compiling_a_foreign_source_fails(self):
        foreign = os.path.join('..', '..', 'src', 'AfterNightControls', 'app', 'SessionConsoleBridge.cpp')
        problems = self.runtime_problems(runtime={'sources': (RUNTIME_SOURCE, foreign)})
        self.assertTrue(any('SessionConsoleBridge.cpp' in problem for problem in problems), problems)
        self.assertFalse(any('SessionCore.cpp' in problem for problem in problems), problems)

    def test_the_suite_reaching_qt_fails(self):
        problems = self.runtime_problems(suite={'links': 'AfterNightConsumerRuntime.lib;Qt6Core.lib'})
        self.assertTrue(any('Test_ConsumerRuntime reaches Qt' in problem for problem in problems), problems)


    def test_the_platform_library_linking_the_runtime_fails(self):
        problems = self.runtime_problems(main_overrides={graph.PLATFORM_PROJECT: {'links': 'AfterNightConsumerRuntime.lib'}})
        self.assertTrue(any('AfterNightPlatform links AfterNightConsumerRuntime' in problem for problem in problems),
                        problems)

    def test_the_lite_host_including_the_runtime_fails(self):
        problems = self.runtime_problems(main_overrides={'AfterNightExtensionHostLite': {'includes': RUNTIME_INCLUDE}})
        self.assertTrue(any('AfterNightExtensionHostLite includes' in problem for problem in problems), problems)


CLI_SOURCE = os.path.join('..', '..', 'src', 'AfterNightCLI', 'OneShotRun.cpp')
CLI_SUITE_SOURCES = (os.path.join('..', '..', 'src', 'AfterNightTests', 'Test_AfterNightCLI', 'OneShotRunTest.cpp'),
                     os.path.join('..', '..', 'src', 'AfterNightTests', 'fixtures', 'common', 'FixtureFits.cpp'),
                     CLI_SOURCE)


class CommandLineToolIsolationTests(TreeCase):
    """The command-line tool and its suite reach no Qt, no Python and no product library, and compile only what is
    theirs."""

    def tool_problems(self, tool=None, suite=None):
        tool = dict({'links': 'AfterNightConsumerRuntime.lib;AfterNightEngine.lib;AfterNightPlatform.lib',
                     'includes': ';'.join((RUNTIME_INCLUDE, ENGINE_INCLUDE, PLATFORM_INCLUDE)),
                     'sources': (CLI_SOURCE,)}, **(tool or {}))
        suite = dict({'links': 'AfterNightConsumerRuntime.lib;AfterNightEngine.lib;AfterNightPlatform.lib;gtest.lib',
                      'includes': ';'.join((RUNTIME_INCLUDE, ENGINE_INCLUDE, PLATFORM_INCLUDE)),
                      'sources': CLI_SUITE_SOURCES}, **(suite or {}))
        self.build_tree(extra_tests=[(graph.CLI_SUITE, suite)], main_overrides={graph.CLI_PROJECT: tool})
        main = self.workspaces[0]
        tests = self.workspaces[1]
        return graph.check_command_line_tool_isolation(main) + graph.check_command_line_tool_isolation(tests)

    def test_the_tool_and_its_suite_on_the_runtime_pass(self):
        self.assertEqual(self.tool_problems(), [])

    def test_the_default_tree_passes(self):
        self.build_tree()
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def test_the_tool_linking_a_product_library_fails(self):
        problems = self.tool_problems(tool={'links': 'AfterNightEngine.lib;AfterNightControls.lib'})
        self.assertTrue(any('AfterNightCLI links AfterNightControls' in problem for problem in problems), problems)

    def test_the_tool_linking_an_optional_adapter_fails(self):
        problems = self.tool_problems(tool={'links': 'AfterNightEngine.lib;AfterNightEnginePythonAdapter.lib'})
        self.assertTrue(any('AfterNightCLI links AfterNightEnginePythonAdapter' in problem for problem in problems),
                        problems)

    def test_the_tool_reaching_qt_fails(self):
        qt_include = os.path.join('..', '..', 'Qt6', '6.10.3', 'msvc2022_64', 'include')
        problems = self.tool_problems(tool={'includes': qt_include})
        self.assertTrue(any('AfterNightCLI reaches Qt' in problem for problem in problems), problems)

    def test_the_tool_reaching_python_fails(self):
        problems = self.tool_problems(tool={'links': 'AfterNightEngine.lib;python314.lib'})
        self.assertTrue(any('AfterNightCLI reaches Python' in problem for problem in problems), problems)

    def test_the_tool_compiling_a_foreign_source_fails(self):
        foreign = os.path.join('..', '..', 'src', 'AfterNightControls', 'app', 'SessionConsoleBridge.cpp')
        problems = self.tool_problems(tool={'sources': (CLI_SOURCE, foreign)})
        self.assertTrue(any('SessionConsoleBridge.cpp' in problem for problem in problems), problems)
        self.assertFalse(any('OneShotRun.cpp' in problem for problem in problems), problems)

    def test_the_suite_compiling_a_product_library_source_fails(self):
        foreign = os.path.join('..', '..', 'src', 'AfterNightControls', 'app', 'ApplicationStorage.cpp')
        problems = self.tool_problems(suite={'sources': CLI_SUITE_SOURCES + (foreign,)})
        self.assertTrue(any('Test_AfterNightCLI compiles' in problem and 'ApplicationStorage.cpp' in problem
                            for problem in problems), problems)
        self.assertFalse(any('FixtureFits.cpp' in problem for problem in problems), problems)

    def test_the_suite_reaching_qt_fails(self):
        problems = self.tool_problems(suite={'links': 'AfterNightConsumerRuntime.lib;Qt6Core.lib'})
        self.assertTrue(any('Test_AfterNightCLI reaches Qt' in problem for problem in problems), problems)


BACKEND_SOURCE = os.path.join('..', '..', 'src', 'AfterNightExtensionRuntimeBackend', 'RuntimeSeat.cpp')
BACKEND_INCLUDE = os.path.join('..', '..', 'src', 'AfterNightExtensionRuntimeBackend')
BACKEND_SUITE_SOURCE = os.path.join('..', '..', 'src', 'AfterNightTests', 'Test_ExtensionRuntimeBackend',
                                    'WritableExportTest.cpp')
PYTHON_INCLUDE = os.path.join('..', '..', 'python', 'python', 'tools_msvc', 'include')


class RuntimeBackendIsolationTests(TreeCase):
    """The runtime backend and its driver reach the interpreter but no Qt and no product library, and compile only what
    is theirs."""

    def backend_problems(self, backend=None, suite=None):
        backend = dict({'links': 'AfterNightConsumerRuntime.lib;AfterNightEngine.lib;AfterNightPlatform.lib;'
                                 'python314.lib',
                        'includes': ';'.join((BACKEND_INCLUDE, RUNTIME_INCLUDE, ENGINE_INCLUDE, PLATFORM_INCLUDE,
                                              PYTHON_INCLUDE)),
                        'sources': (BACKEND_SOURCE,)}, **(backend or {}))
        suite = dict({'links': 'AfterNightConsumerRuntime.lib;AfterNightEngine.lib;AfterNightPlatform.lib;'
                               'python314.lib;gtest.lib',
                      'includes': ';'.join((BACKEND_INCLUDE, RUNTIME_INCLUDE, ENGINE_INCLUDE, PLATFORM_INCLUDE,
                                            PYTHON_INCLUDE)),
                      'sources': (BACKEND_SUITE_SOURCE,)}, **(suite or {}))
        self.build_tree(extra_tests=[(graph.RUNTIME_BACKEND_SUITE, suite)],
                        main_overrides={graph.RUNTIME_BACKEND_PROJECT: backend})
        main = self.workspaces[0]
        tests = self.workspaces[1]
        return graph.check_runtime_backend_isolation(main) + graph.check_runtime_backend_isolation(tests)

    def test_the_backend_and_its_driver_on_the_runtime_and_the_interpreter_pass(self):
        self.assertEqual(self.backend_problems(), [])

    def test_the_default_tree_passes(self):
        self.build_tree()
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def test_the_backend_linking_a_product_library_fails(self):
        problems = self.backend_problems(backend={'links': 'AfterNightEngine.lib;AfterNightControls.lib'})
        self.assertTrue(any('AfterNightExtensionRuntimeBackend links AfterNightControls' in problem
                            for problem in problems), problems)

    def test_the_backend_linking_an_optional_adapter_fails(self):
        problems = self.backend_problems(
            backend={'links': 'AfterNightEngine.lib;AfterNightEnginePythonAdapter.lib'})
        self.assertTrue(any('AfterNightExtensionRuntimeBackend links AfterNightEnginePythonAdapter' in problem
                            for problem in problems), problems)

    def test_the_backend_including_the_protocol_library_fails(self):
        protocol = os.path.join('..', '..', 'src', 'AfterNightExtensionProtocol')
        problems = self.backend_problems(backend={'includes': ';'.join((BACKEND_INCLUDE, protocol))})
        self.assertTrue(any('AfterNightExtensionRuntimeBackend includes' in problem and
                            'AfterNightExtensionProtocol' in problem for problem in problems), problems)

    def test_the_backend_reaching_qt_fails(self):
        qt_include = os.path.join('..', '..', 'Qt6', '6.10.3', 'msvc2022_64', 'include')
        problems = self.backend_problems(backend={'includes': ';'.join((BACKEND_INCLUDE, qt_include))})
        self.assertTrue(any('AfterNightExtensionRuntimeBackend reaches Qt' in problem for problem in problems),
                        problems)

    def test_the_backend_compiling_a_foreign_source_fails(self):
        foreign = os.path.join('..', '..', 'src', 'AfterNightControls', 'app', 'ExtensionHostManager.cpp')
        problems = self.backend_problems(backend={'sources': (BACKEND_SOURCE, foreign)})
        self.assertTrue(any('ExtensionHostManager.cpp' in problem for problem in problems), problems)
        self.assertFalse(any('RuntimeSeat.cpp' in problem for problem in problems), problems)

    def test_the_driver_compiling_the_backends_source_fails(self):
        problems = self.backend_problems(suite={'sources': (BACKEND_SUITE_SOURCE, BACKEND_SOURCE)})
        self.assertTrue(any('Test_ExtensionRuntimeBackend compiles' in problem and 'RuntimeSeat.cpp' in problem
                            for problem in problems), problems)
        self.assertFalse(any('WritableExportTest.cpp' in problem for problem in problems), problems)

    def test_the_driver_reaching_qt_fails(self):
        problems = self.backend_problems(suite={'links': 'AfterNightConsumerRuntime.lib;Qt6Core.lib'})
        self.assertTrue(any('Test_ExtensionRuntimeBackend reaches Qt' in problem for problem in problems), problems)

    def test_the_driver_linking_a_product_library_fails(self):
        problems = self.backend_problems(suite={'links': 'AfterNightConsumerRuntime.lib;AfterNightProcesses.lib'})
        self.assertTrue(any('Test_ExtensionRuntimeBackend links AfterNightProcesses' in problem
                            for problem in problems), problems)


PROCESSES_INCLUDE = os.path.join('..', '..', 'src', 'AfterNightProcesses')
CONTROLS_INCLUDE = os.path.join('..', '..', 'src', 'AfterNightControls')


class ProductLayerTests(TreeCase):
    """Controls sits below Processes, and both below the application and the full host."""

    def test_controls_including_the_processes_tree_fails(self):
        self.build_tree(main_overrides={'AfterNightControls': {'includes': CONTROLS_INCLUDE + ';' + PROCESSES_INCLUDE}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightControls includes %s from the AfterNightProcesses tree' % PROCESSES_INCLUDE, output)

    def test_controls_linking_processes_fails(self):
        self.build_tree(main_overrides={'AfterNightControls': {
                            'links': PRODUCT_ENGINE + '.lib;AfterNightProcesses.lib'}},
                        main_dependencies={'AfterNightControls': ['AfterNightProcesses']})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightControls links AfterNightProcesses', output)
        self.assertIn('AfterNightControls builds after AfterNightProcesses', output)

    def test_controls_compiling_a_processes_source_fails(self):
        foreign = os.path.join('..', '..', 'src', 'AfterNightProcesses', 'processes', 'CurvesProcess.cpp')
        self.build_tree(main_overrides={'AfterNightControls': {'sources': (foreign,)}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightControls compiles %s from the AfterNightProcesses tree' % foreign, output)

    def test_processes_including_the_application_tree_fails(self):
        application = os.path.join('..', '..', 'src', 'AfterNightApp')
        self.build_tree(main_overrides={'AfterNightProcesses': {'includes': application}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightProcesses includes %s from the AfterNightApp tree' % application, output)

    def test_processes_including_the_controls_tree_passes(self):
        self.build_tree(main_overrides={'AfterNightProcesses': {'includes': PROCESSES_INCLUDE + ';' + CONTROLS_INCLUDE}})
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def test_a_suite_including_both_libraries_passes(self):
        self.build_tree(test_overrides={'Test_ProcessFramework': {
            'includes': CONTROLS_INCLUDE + ';' + PROCESSES_INCLUDE}})
        code, output = self.run_check()
        self.assertEqual(code, 0, output)


SHELL_CORE_INCLUDE = os.path.join('..', '..', 'src', 'AfterNightShellCore')


class ShellCoreLayerTests(TreeCase):
    """The shell core sits above Controls and Processes and below the application; no extension host reaches it."""

    def test_the_shell_core_is_made(self):
        self.assertIn('AfterNightShellCore', graph.EXPECTED_MAIN_PROJECTS)
        self.assertIn('Test_ShellCore', graph.EXPECTED_TEST_PROJECTS)

    def test_controls_including_the_shell_core_tree_fails(self):
        self.build_tree(main_overrides={'AfterNightControls': {'includes': CONTROLS_INCLUDE + ';' + SHELL_CORE_INCLUDE}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightControls includes %s from the AfterNightShellCore tree' % SHELL_CORE_INCLUDE, output)

    def test_processes_linking_the_shell_core_fails(self):
        self.build_tree(main_overrides={'AfterNightProcesses': {
                            'links': PRODUCT_ENGINE + '.lib;AfterNightShellCore.lib'}},
                        main_dependencies={'AfterNightProcesses': ['AfterNightShellCore']})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightProcesses links AfterNightShellCore', output)
        self.assertIn('AfterNightProcesses builds after AfterNightShellCore', output)

    def test_the_shell_core_including_the_application_tree_fails(self):
        application = os.path.join('..', '..', 'src', 'AfterNightApp')
        self.build_tree(main_overrides={'AfterNightShellCore': {'includes': SHELL_CORE_INCLUDE + ';' + application}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightShellCore includes %s from the AfterNightApp tree' % application, output)

    def test_the_shell_core_linking_the_full_host_fails(self):
        self.build_tree(main_overrides={'AfterNightShellCore': {
            'links': PRODUCT_ENGINE + '.lib;AfterNightExtensionHost.lib'}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightShellCore links AfterNightExtensionHost', output)

    def test_the_shell_core_reaching_processes_and_controls_passes(self):
        self.build_tree(main_overrides={'AfterNightShellCore': {
                            'includes': SHELL_CORE_INCLUDE + ';' + PROCESSES_INCLUDE + ';' + CONTROLS_INCLUDE,
                            'links': PRODUCT_ENGINE + '.lib;AfterNightProcesses.lib;AfterNightControls.lib'}},
                        main_dependencies={'AfterNightShellCore': [
                            PRODUCT_ENGINE, 'AfterNightProcesses', 'AfterNightControls']})
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def test_the_full_host_linking_the_shell_core_fails(self):
        self.build_tree(main_overrides={'AfterNightExtensionHost': {
            'links': PRODUCT_ENGINE + '.lib;AfterNightShellCore.lib'}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightExtensionHost links AfterNightShellCore; an extension host links no shell library',
                      output)

    def test_the_full_host_including_the_shell_core_tree_fails(self):
        self.build_tree(main_overrides={'AfterNightExtensionHost': {'includes': SHELL_CORE_INCLUDE}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightExtensionHost includes %s from the AfterNightShellCore tree' % SHELL_CORE_INCLUDE,
                      output)

    def test_the_application_linking_the_shell_core_passes(self):
        self.build_tree(main_overrides={'AfterNightApp': {
                            'links': PRODUCT_ENGINE + '.lib;AfterNightShellCore.lib;AfterNightProcesses.lib'}},
                        main_dependencies={'AfterNightApp': [
                            PRODUCT_ENGINE, 'AfterNightShellCore', 'AfterNightProcesses']})
        code, output = self.run_check()
        self.assertEqual(code, 0, output)


class ClassicShellRetiredTests(unittest.TestCase):
    """The classic shell went: neither its library nor its suite is a target of a tree, and the shell libraries the
    layers hold are the shell core and the Observatory shell."""

    def test_the_classic_shell_is_not_made(self):
        self.assertNotIn('AfterNightShellClassic', graph.EXPECTED_MAIN_PROJECTS)
        self.assertNotIn('Test_ShellClassic', graph.EXPECTED_TEST_PROJECTS)
        self.assertIn('Test_ShellParity', graph.EXPECTED_TEST_PROJECTS)

    def test_the_shell_libraries_are_the_shell_core_and_the_observatory_shell(self):
        self.assertEqual(graph.SHELL_LIBRARIES, ('AfterNightShellCore', 'AfterNightShellObservatory'))
        held = {library for library, _ in graph.PRODUCT_LAYERS}
        held.update(above for _, targets in graph.PRODUCT_LAYERS for above in targets)
        self.assertNotIn('AfterNightShellClassic', held)


SHELL_OBSERVATORY_INCLUDE = os.path.join('..', '..', 'src', 'AfterNightShellObservatory')


class ObservatoryShellLayerTests(TreeCase):
    """The Observatory shell sits above the shell core and below the application; no extension host reaches it."""

    def test_the_observatory_shell_is_made(self):
        self.assertIn('AfterNightShellObservatory', graph.EXPECTED_MAIN_PROJECTS)
        self.assertIn('Test_ShellObservatory', graph.EXPECTED_TEST_PROJECTS)

    def test_the_observatory_shell_is_a_shell_library(self):
        self.assertIn('AfterNightShellObservatory', graph.SHELL_LIBRARIES)

    def test_the_shell_core_including_the_observatory_shell_tree_fails(self):
        self.build_tree(main_overrides={'AfterNightShellCore': {
            'includes': SHELL_CORE_INCLUDE + ';' + SHELL_OBSERVATORY_INCLUDE}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightShellCore includes %s from the AfterNightShellObservatory tree'
                      % SHELL_OBSERVATORY_INCLUDE, output)

    def test_controls_linking_the_observatory_shell_fails(self):
        self.build_tree(main_overrides={'AfterNightControls': {
            'links': PRODUCT_ENGINE + '.lib;AfterNightShellObservatory.lib'}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightControls links AfterNightShellObservatory', output)

    def test_processes_linking_the_observatory_shell_fails(self):
        self.build_tree(main_overrides={'AfterNightProcesses': {
                            'links': PRODUCT_ENGINE + '.lib;AfterNightShellObservatory.lib'}},
                        main_dependencies={'AfterNightProcesses': ['AfterNightShellObservatory']})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightProcesses links AfterNightShellObservatory', output)
        self.assertIn('AfterNightProcesses builds after AfterNightShellObservatory', output)

    def test_the_shell_core_compiling_an_observatory_shell_source_fails(self):
        foreign = os.path.join('..', '..', 'src', 'AfterNightShellObservatory', 'ObservatoryShell.cpp')
        self.build_tree(main_overrides={'AfterNightShellCore': {'sources': (foreign,)}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightShellCore compiles %s from the AfterNightShellObservatory tree' % foreign, output)

    def test_the_observatory_shell_including_the_application_tree_fails(self):
        application = os.path.join('..', '..', 'src', 'AfterNightApp')
        self.build_tree(main_overrides={'AfterNightShellObservatory': {
            'includes': SHELL_OBSERVATORY_INCLUDE + ';' + application}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightShellObservatory includes %s from the AfterNightApp tree' % application, output)

    def test_the_observatory_shell_linking_the_full_host_fails(self):
        self.build_tree(main_overrides={'AfterNightShellObservatory': {
            'links': PRODUCT_ENGINE + '.lib;AfterNightExtensionHost.lib'}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightShellObservatory links AfterNightExtensionHost', output)

    def test_the_full_host_linking_the_observatory_shell_fails(self):
        self.build_tree(main_overrides={'AfterNightExtensionHost': {
            'links': PRODUCT_ENGINE + '.lib;AfterNightShellObservatory.lib'}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightExtensionHost links AfterNightShellObservatory; an extension host links no shell '
                      'library', output)

    def test_the_full_host_including_the_observatory_shell_tree_fails(self):
        self.build_tree(main_overrides={'AfterNightExtensionHost': {'includes': SHELL_OBSERVATORY_INCLUDE}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightExtensionHost includes %s from the AfterNightShellObservatory tree'
                      % SHELL_OBSERVATORY_INCLUDE, output)

    def test_the_lite_host_linking_the_observatory_shell_fails(self):
        self.build_tree(main_overrides={'AfterNightExtensionHostLite': {
            'links': 'AfterNightShellObservatory.lib'}})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightExtensionHostLite links AfterNightShellObservatory; an extension host links no '
                      'shell library', output)

    def test_the_observatory_shell_reaching_the_shell_core_passes(self):
        self.build_tree(main_overrides={'AfterNightShellObservatory': {
                            'includes': SHELL_OBSERVATORY_INCLUDE + ';' + SHELL_CORE_INCLUDE + ';' + PROCESSES_INCLUDE
                                        + ';' + CONTROLS_INCLUDE,
                            'links': PRODUCT_ENGINE + '.lib;AfterNightShellCore.lib;AfterNightProcesses.lib;'
                                     'AfterNightControls.lib'}},
                        main_dependencies={'AfterNightShellObservatory': [
                            PRODUCT_ENGINE, 'AfterNightShellCore', 'AfterNightProcesses',
                            'AfterNightControls']})
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def test_the_application_linking_the_shell_passes(self):
        self.build_tree(main_overrides={'AfterNightApp': {
                            'includes': SHELL_OBSERVATORY_INCLUDE,
                            'links': PRODUCT_ENGINE + '.lib;AfterNightShellCore.lib;AfterNightShellObservatory.lib'}},
                        main_dependencies={'AfterNightApp': [
                            PRODUCT_ENGINE, 'AfterNightShellCore',
                            'AfterNightShellObservatory']})
        code, output = self.run_check()
        self.assertEqual(code, 0, output)


OPENCL_SDK_INCLUDE = os.path.join('..', '..', 'vcpkg', 'installed', 'x64-windows-opencl', 'include')
GPU_BACKEND = 'AfterNightEngineOpenClBackend'
GPU_BACKEND_SUITE = 'Test_EngineOpenClBackend'


class OptionalGpuBackendTests(TreeCase):
    """The opt-in GPU backend: absent from a default tree, made together with its suite when it is
    asked for, and the only target that reaches a GPU SDK."""

    def build_opted_in_tree(self, backend=True, suite=True, backend_links=None, suite_links=None,
                            extra_main=(), extra_tests=(), main_dependencies=None, **kwargs):
        main = list(extra_main)
        dependencies = {}
        if backend:
            main.append((GPU_BACKEND, {
                'links': ('AfterNightEngine.lib;OpenCL.lib;delayimp.lib' if backend_links is None
                          else backend_links),
                'includes': ENGINE_INCLUDE + ';' + OPENCL_SDK_INCLUDE}))
            dependencies[GPU_BACKEND] = [graph.ENGINE_PROJECT]
        dependencies.update(main_dependencies or {})
        tests = list(extra_tests)
        if suite:
            tests.append((GPU_BACKEND_SUITE, {
                'links': ('AfterNightEngine.lib;%s.lib;gtest.lib' % GPU_BACKEND if suite_links is None
                          else suite_links),
                'includes': ENGINE_INCLUDE}))
        self.build_tree(extra_main=main, extra_tests=tests, main_dependencies=dependencies, **kwargs)

    def test_a_default_tree_makes_no_gpu_backend_and_passes(self):
        self.build_tree()
        code, output = self.run_check()
        self.assertEqual(code, 0, output)
        self.assertNotIn(GPU_BACKEND, output)

    def test_an_opted_in_tree_with_the_backend_and_its_suite_passes(self):
        self.build_opted_in_tree()
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def test_a_backend_made_without_its_suite_fails(self):
        self.build_opted_in_tree(suite=False)
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('%s is made without %s' % (GPU_BACKEND, GPU_BACKEND_SUITE), output)

    def test_a_suite_made_without_its_backend_fails(self):
        self.build_opted_in_tree(backend=False, suite_links='AfterNightEngine.lib;gtest.lib')
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('%s is made without %s' % (GPU_BACKEND_SUITE, GPU_BACKEND), output)

    def test_a_backend_that_does_not_link_the_engine_fails(self):
        self.build_opted_in_tree(backend_links='OpenCL.lib;delayimp.lib')
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('%s does not link AfterNightEngine' % GPU_BACKEND, output)

    def test_the_engine_linking_the_backend_fails(self):
        self.build_opted_in_tree(engine_links=GPU_BACKEND + '.lib')
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('an optional GPU backend is never a dependency of the engine', output)

    def test_another_suite_linking_the_backend_fails(self):
        self.build_opted_in_tree(extra_tests=[(
            'Test_EngineKernels2', {'links': 'AfterNightEngine.lib;%s.lib' % GPU_BACKEND})])
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('only %s may link an optional GPU backend' % GPU_BACKEND_SUITE, output)

    def test_a_product_target_building_after_the_backend_fails(self):
        self.build_opted_in_tree(main_dependencies={
            'AfterNightCLI': [PRODUCT_ENGINE, GPU_BACKEND]})
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('has taken a dependency on an optional GPU backend', output)

    def test_the_engine_including_a_gpu_sdk_fails(self):
        self.build_tree(engine_includes=ENGINE_INCLUDE + ';' + OPENCL_SDK_INCLUDE)
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightEngine reaches a GPU SDK through', output)

    def test_the_backends_own_suite_linking_the_gpu_sdk_fails(self):
        self.build_opted_in_tree(
            suite_links='AfterNightEngine.lib;%s.lib;OpenCL.lib;gtest.lib' % GPU_BACKEND)
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('%s reaches a GPU SDK through OpenCL.lib' % GPU_BACKEND_SUITE, output)

    def test_a_product_target_including_a_cuda_toolkit_fails(self):
        toolkit = 'C:\\Program Files\\NVIDIA GPU Computing Toolkit\\CUDA\\v13.0\\include'
        self.build_tree(extra_main=[('AfterNightGpuTool', {'includes': toolkit})])
        code, output = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn('AfterNightGpuTool reaches a GPU SDK through', output)


class InstructionSetTests(unittest.TestCase):
    """No project is compiled at a raised instruction set, and only the vector units name one.

    The engine carries kernels for more than one instruction set, and the safe arrangement is the
    one where the sets exist as per-target functions inside an ordinary object. The dangerous one -
    a whole translation unit built with a raised switch - produces the same test results and the
    same benchmark numbers, right up to the first host without those instructions. Nothing but the
    compile command says which arrangement a build has.
    """

    def workspace(self, targets):
        space = graph.Workspace('tree/main', graph.EXPECTED_MAIN_PROJECTS)
        for name, flags in targets.items():
            target = graph.Target(name, name)
            target.compile_flags = list(flags)
            space.targets[name] = target
        return space

    def test_the_packaged_floor_at_project_scope_is_what_a_clean_tree_looks_like(self):
        space = self.workspace({
            graph.ENGINE_PROJECT: [('the whole project', '/arch:AVX2'),
                                    ('the whole project', 'AdvancedVectorExtensions2'),
                                    ('the whole project', '/utf-8')],
            'AfterNightControls': [('the whole project', '-mavx2')],
        })
        self.assertEqual(graph.check_instruction_sets(space), [])

    def test_a_project_wide_avx512_switch_is_refused(self):
        space = self.workspace({graph.ENGINE_PROJECT: [('the whole project', '/arch:AVX512')]})
        problems = graph.check_instruction_sets(space)
        self.assertTrue(any('above the packaged floor' in problem for problem in problems), problems)

    def test_a_per_file_avx512_switch_is_refused_even_on_a_vector_unit(self):
        """The isolation is the abstraction's, not the build system's: no switch says AVX-512."""
        space = self.workspace({
            graph.ENGINE_PROJECT: [
                ('src/backends/cpu/SimdKernelTables.cpp', '-mavx512f')]})
        problems = graph.check_instruction_sets(space)
        self.assertTrue(any('above the packaged floor' in problem for problem in problems), problems)

    def test_an_avx512_switch_in_any_other_project_is_refused_too(self):
        space = self.workspace({'AfterNightControls': [('the whole project', '/arch:AVX512')]})
        problems = graph.check_instruction_sets(space)
        self.assertTrue(any('above the packaged floor' in problem for problem in problems), problems)

    def test_a_project_wide_switch_that_is_not_the_floor_is_refused_in_the_engine(self):
        space = self.workspace({graph.ENGINE_PROJECT: [('the whole project', '/arch:SSE2')]})
        problems = graph.check_instruction_sets(space)
        self.assertTrue(any('packaged floor and nothing else' in problem for problem in problems),
                        problems)

    def test_a_per_file_switch_on_a_unit_that_is_not_a_vector_unit_is_refused(self):
        space = self.workspace({
            graph.ENGINE_PROJECT: [('src/image/Image.cpp', '-mfma')]})
        problems = graph.check_instruction_sets(space)
        self.assertTrue(any('only the vector translation units' in problem for problem in problems),
                        problems)

    def test_the_floor_completing_flags_on_a_vector_unit_are_permitted(self):
        """These complete the floor for a compiler whose own floor switch implies less."""
        space = self.workspace({
            graph.ENGINE_PROJECT: [
                ('../../src/AfterNightEngine/src/backends/cpu/SimdKernelTables.cpp', '-maes'),
                ('../../src/AfterNightEngine/src/backends/cpu/SimdKernelTables.cpp', '-mpclmul'),
                ('../../src/AfterNightEngine/src/backends/cpu/SimdKernelTables.cpp', '-mfma'),
                ('../../src/AfterNightEngine/src/backends/cpu/DemosaicAmazeCpu.cpp', '-maes'),
                ('../../src/AfterNightEngine/src/backends/cpu/DemosaicRcdCpu.cpp', '-mpclmul')]})
        self.assertEqual(graph.check_instruction_sets(space), [])

    def test_non_vector_stacking_and_demosaic_dispatch_units_are_still_refused(self):
        space = self.workspace({
            graph.ENGINE_PROJECT: [('src/algorithms/stacking/StackMethods.cpp', '-mfma')]})
        self.assertTrue(graph.check_instruction_sets(space))
        space = self.workspace({
            graph.ENGINE_PROJECT: [
                ('src/backends/cpu/DemosaicKernelsCpu.cpp', '-maes')]})
        problems = graph.check_instruction_sets(space)
        self.assertTrue(any('only the vector translation units' in problem for problem in problems),
                        problems)

    def test_a_non_instruction_set_option_is_not_a_finding(self):
        space = self.workspace({
            graph.ENGINE_PROJECT: [('src/image/Image.cpp', '/utf-8'),
                                    ('the whole project', '-fPIC')]})
        self.assertEqual(graph.check_instruction_sets(space), [])

    def test_stack_vector_sources_can_complete_but_not_raise_the_packaged_floor(self):
        for name in ('StackAccumulatorCpu.cpp', 'StackMethodCpu.cpp', 'StackRejectionCpu.cpp', 'StackSourceCpu.cpp'):
            with self.subTest(name=name):
                source = 'src/backends/cpu/' + name
                allowed = self.workspace({graph.ENGINE_PROJECT: [(source, '-mfma'), (source, '-mf16c')]})
                self.assertEqual(graph.check_instruction_sets(allowed), [])
                raised = self.workspace({graph.ENGINE_PROJECT: [(source, '-mavx512f')]})
                self.assertTrue(graph.check_instruction_sets(raised))

    def test_every_declared_vector_source_exists_in_the_engine(self):
        """A renamed vector unit would otherwise turn the per-file rule into an allowance for none."""
        engine = os.path.join(graph.REPO_ROOT, 'src', 'AfterNightEngine', 'src')
        present = set()
        for base, _directories, files in os.walk(engine):
            present.update(files)
        for name in graph.ENGINE_VECTOR_SOURCES:
            self.assertIn(name, present)


class TargetRegistryTests(TreeCase):
    """The target registry is an input of every configure, and every inspected tree is held to it."""

    def test_a_tree_the_registry_does_not_declare_fails(self):
        self.build_tree()
        registry = os.path.join(self.root, 'build', 'scripts', 'tools', 'consumer_targets.txt')
        os.makedirs(os.path.dirname(registry), exist_ok=True)
        with open(registry, 'w') as handle:
            handle.write('# an empty registry declares nothing\n')
        code, output = self.run_check()
        self.assertEqual(code, 1, output)
        self.assertIn('cmake/fixture: AfterNightApp is made and consumer_targets.txt does not declare it', output)

    def test_the_shell_core_without_its_record_fails(self):
        self.build_tree()
        registry = os.path.join(self.root, 'build', 'scripts', 'tools', 'consumer_targets.txt')
        os.makedirs(os.path.dirname(registry), exist_ok=True)
        with open(registry, 'w') as handle:
            handle.write('# a registry that declares no shell core\n')
        code, output = self.run_check()
        self.assertEqual(code, 1, output)
        self.assertIn('cmake/fixture: AfterNightShellCore is made and consumer_targets.txt does not declare it',
                      output)
        self.assertIn('cmake/fixture: Test_ShellCore is made and consumer_targets.txt does not declare it', output)

    def test_the_observatory_shell_without_its_record_fails(self):
        self.build_tree()
        registry = os.path.join(self.root, 'build', 'scripts', 'tools', 'consumer_targets.txt')
        os.makedirs(os.path.dirname(registry), exist_ok=True)
        with open(registry, 'w') as handle:
            handle.write('# a registry that declares no Observatory shell\n')
        code, output = self.run_check()
        self.assertEqual(code, 1, output)
        self.assertIn('cmake/fixture: AfterNightShellObservatory is made and consumer_targets.txt does not '
                      'declare it', output)
        self.assertIn('cmake/fixture: Test_ShellObservatory is made and consumer_targets.txt does not declare it',
                      output)


class NoConfiguredTreeTests(unittest.TestCase):
    def test_a_checkout_with_no_configured_tree_fails(self):
        root = tempfile.mkdtemp(prefix='an-graph-empty-')
        self.addCleanup(shutil.rmtree, root, True)
        stream = io.StringIO()
        code = graph.main(['--repo-root', root], stream=stream)
        self.assertEqual(code, 1)
        self.assertIn('no current configured tree found; configure one first', stream.getvalue())


class ContractionTests(unittest.TestCase):
    """Nothing contracts implicitly, and the engine states the setting rather than inheriting it.

    This is the check whose absence is hardest to notice. Contraction moves the scalar reference and
    the kernels it judges together, so every differential test still passes and only the meaning of
    "matches the reference" has changed. A command line is the only place it shows.
    """

    def workspace(self, targets, label='tree/main', compiler='clang'):
        space = graph.Workspace(label, graph.EXPECTED_MAIN_PROJECTS)
        space.compiler = compiler
        for name, flags in targets.items():
            target = graph.Target(name, name)
            target.compile_flags = list(flags)
            space.targets[name] = target
        return space

    def test_a_stated_contraction_setting_is_what_a_clean_gnu_tree_looks_like(self):
        space = self.workspace({
            graph.ENGINE_PROJECT: [('the whole project', '-mavx2'),
                                    ('the whole project', '-ffp-contract=off'),
                                    ('src/backends/cpu/SimdKernelTables.cpp', '-mfma')]})
        self.assertEqual(graph.check_contraction('cmake/linux-release', space), [])

    def test_the_clang_cl_spelling_counts_as_stating_it(self):
        space = self.workspace({
            graph.ENGINE_PROJECT: [('the whole project', '/arch:AVX2'),
                                    ('the whole project', '/clang:-ffp-contract=off')]}, compiler='clang-cl')
        self.assertEqual(graph.check_contraction('cmake/clang-cl-release', space), [])

    def test_an_engine_that_states_nothing_is_refused_where_a_switch_exists(self):
        space = self.workspace({
            graph.ENGINE_PROJECT: [('the whole project', '-mavx2'),
                                    ('src/backends/cpu/SimdKernelTables.cpp', '-mfma')]})
        problems = graph.check_contraction('cmake/linux-release', space)
        self.assertTrue(any('states no contraction setting' in problem for problem in problems),
                        problems)

    def test_the_microsoft_tree_needs_no_switch_because_it_has_none(self):
        """`/fp:contract-` is rejected as an unknown option, so the rule there is the prohibition."""
        space = self.workspace({graph.ENGINE_PROJECT: [('the whole project', '/arch:AVX2')]}, compiler='msvc')
        self.assertEqual(graph.check_contraction('cmake/msvc-release', space), [])

    def test_turning_contraction_on_is_refused_even_on_the_flagless_tree(self):
        space = self.workspace({
            graph.ENGINE_PROJECT: [('the whole project', '/arch:AVX2'),
                                    ('the whole project', '/fp:contract')]}, compiler='msvc')
        problems = graph.check_contraction('cmake/msvc-release', space)
        self.assertTrue(any('implicit fused multiply-add' in problem for problem in problems),
                        problems)

    def test_fast_math_is_refused_in_the_shipping_engine_too(self):
        space = self.workspace({
            graph.ENGINE_PROJECT: [('the whole project', '-ffp-contract=off'), ('the whole project', '-ffast-math')]})
        problems = graph.check_contraction('cmake/linux-release', space)
        self.assertTrue(any('-ffast-math' in problem and graph.ENGINE_PROJECT in problem for problem in problems),
                        problems)

    def test_a_per_file_contraction_setting_does_not_satisfy_the_project_rule(self):
        """One unit stating it leaves every other unit on the default, which is what went wrong."""
        space = self.workspace({
            graph.ENGINE_PROJECT: [
                ('the whole project', '-mavx2'),
                ('src/backends/cpu/SimdKernelTables.cpp', '-ffp-contract=off')]})
        problems = graph.check_contraction('cmake/linux-release', space)
        self.assertTrue(any('states no contraction setting' in problem for problem in problems),
                        problems)

    def test_a_workspace_without_the_engine_asks_nothing_of_it(self):
        space = self.workspace({'AfterNightControls': [('the whole project', '-mavx2')]},
                               label='tree/tests')
        self.assertEqual(graph.check_contraction('cmake/linux-release', space), [])


class PrecompiledHeaderTests(unittest.TestCase):
    """Nothing on this engine's side of the workspace compiles through a precompiled header.

    A precompiled header makes everything it holds transitive in every translation unit of the
    target, so its include graph is not what its include lines say. A precompiled header and a forced
    include are the same fact in a build: a header no source asked for, in every unit of the target.
    """

    def workspace(self, targets, label='tree/main', expected=graph.EXPECTED_MAIN_PROJECTS):
        space = graph.Workspace(label, expected)
        for name, (precompiled, forced) in targets.items():
            target = graph.Target(name, name)
            target.precompiled_headers = list(precompiled)
            target.forced_includes = list(forced)
            space.targets[name] = target
        return space

    def test_a_tree_where_only_a_product_library_has_one_passes(self):
        space = self.workspace({
            graph.ENGINE_PROJECT: ((), ()),
            'AfterNightControls': ((('the whole project', 'Use stdafx.hpp'),),
                                   (('the whole project', 'stdafx.hpp'),)),
        })
        self.assertEqual(graph.check_precompiled_headers(space), [])

    def test_the_engine_compiling_through_one_is_refused(self):
        space = self.workspace({graph.ENGINE_PROJECT: ((('the whole project', 'Use pch.hpp'),), ())})
        problems = graph.check_precompiled_headers(space)
        self.assertTrue(any('compiles through a precompiled header' in problem for problem in problems),
                        problems)
        self.assertTrue(any(graph.ENGINE_PROJECT in problem for problem in problems), problems)

    def test_an_engine_suite_compiling_through_one_is_refused(self):
        space = self.workspace({'Test_EngineCore': ((('the whole project', 'Create pch.hpp'),), ())},
                               label='tree/tests', expected=graph.EXPECTED_TEST_PROJECTS)
        self.assertTrue(graph.check_precompiled_headers(space))

    def test_an_optional_adapter_compiling_through_one_is_refused(self):
        space = self.workspace({
            'AfterNightEnginePythonAdapter': ((('the whole project', 'Use pch.hpp'),), ())})
        self.assertTrue(graph.check_precompiled_headers(space))

    def test_a_forced_include_is_refused_on_its_own(self):
        space = self.workspace({graph.ENGINE_PROJECT: ((), (('the whole project', 'framework.h'),))})
        problems = graph.check_precompiled_headers(space)
        self.assertTrue(any('forces an include' in problem for problem in problems), problems)
        self.assertTrue(any('framework.h' in problem for problem in problems), problems)

    def test_a_per_file_precompiled_header_is_refused_too(self):
        space = self.workspace({graph.ENGINE_PROJECT: ((('src/core/Version.cpp', 'Use pch.hpp'),), ())})
        problems = graph.check_precompiled_headers(space)
        self.assertTrue(any('src/core/Version.cpp' in problem for problem in problems), problems)


class CMakeTreeCase(unittest.TestCase):
    """The fixture project's configured CMake tree under a temporary checkout, with the registry of its targets.

    Every rule runs over it, and each case below plants one violation in a copy of it the way a definition would have
    written it, and asks for the finding.
    """

    def setUp(self):
        self.root = tempfile.mkdtemp(prefix='an-graph-cmake-test-')
        self.addCleanup(shutil.rmtree, self.root, True)
        self.build = fixture.materialize(self.root)

    def run_check(self):
        stream = io.StringIO()
        code = graph.main(['--repo-root', self.root], stream=stream)
        return code, stream.getvalue()

    def assertFinding(self, fragment):
        code, output = self.run_check()
        self.assertEqual(code, 1, output)
        self.assertIn(fragment, output)
        return output


class CMakeTreeTests(CMakeTreeCase):
    def test_the_fixture_tree_holds_every_rule(self):
        code, output = self.run_check()
        self.assertEqual(code, 0, output)
        self.assertIn('inspected trees: cmake/fixture', output)

    def test_the_lite_host_linking_controls_fails(self):
        fixture.add_link(self.build, 'AfterNightExtensionHostLite', 'AfterNightControls')
        self.assertFinding('cmake/fixture/main: AfterNightExtensionHostLite links AfterNightControls; the engine-free '
                           'extension boundary')

    def test_an_engine_suite_linking_processes_fails(self):
        fixture.add_link(self.build, 'Test_EngineCore', 'AfterNightProcesses')
        output = self.assertFinding('cmake/fixture/tests: Test_EngineCore links ')
        self.assertIn('AfterNightProcesses.lib', output)

    def test_a_public_link_widening_a_closure_fails(self):
        """`target_link_libraries(AfterNightControls PUBLIC AfterNightPlatform)` gives every target that links the
        library the platform library's include root and link, though none of them wrote it."""
        platform = fixture.target_id(self.build, 'AfterNightPlatform')

        def public(target):
            target['interfaceLinkLibraries'] = [{'id': platform}]
            target['interfaceCompileDependencies'] = [{'id': platform}]
        fixture.edit_target(self.build, 'AfterNightControls', public)
        self.assertFinding('cmake/fixture/main: AfterNightControls passes AfterNightPlatform on to every target that '
                           'links it')

    def test_a_library_whose_published_header_exposes_another_may_pass_it_on(self):
        platform = fixture.target_id(self.build, 'AfterNightPlatform')

        def public(target):
            target['interfaceCompileDependencies'] = [{'id': platform}]
        fixture.edit_target(self.build, 'AfterNightControls', public)
        main, _tests = graph.load_cmake_tree(self.build, self.root)
        self.assertTrue(graph.check_private_links(main))
        self.assertEqual(graph.check_private_links(main, {('AfterNightControls', 'AfterNightPlatform'):
                                                          'AfterNightControls/LoggedWidget.h'}), [])

    def test_an_instruction_set_above_the_floor_on_an_engine_unit_fails(self):
        fixture.add_flag(self.build, 'src/AfterNightEngine/src/core/Status.cpp', '/arch:AVX512F')
        self.assertFinding('AfterNightEngine compiles src/AfterNightEngine/src/core/Status.cpp with /arch:AVX512F')

    def test_implicit_contraction_fails(self):
        fixture.add_flag(self.build, 'src/AfterNightProcesses/Processes.cpp', '-ffp-contract=fast')
        self.assertFinding('AfterNightProcesses compiles the whole project with -ffp-contract=fast; implicit fused '
                           'multiply-add')

    def test_implicit_contraction_asked_of_clang_cl_through_its_driver_option_fails(self):
        fixture.add_flag(self.build, 'src/AfterNightProcesses/Processes.cpp', '/clang:-ffp-contract=fast')
        self.assertFinding('AfterNightProcesses compiles the whole project with /clang:-ffp-contract=fast')

    def test_a_precompiled_header_on_the_engine_side_fails(self):
        def precompiled(target):
            for group in target['compileGroups']:
                group['precompileHeaders'] = [{'header': self.root + '/src/AfterNightEngine/src/pch.h'}]
        fixture.edit_target(self.build, 'Test_EngineCore', precompiled)
        self.assertFinding('cmake/fixture/tests: Test_EngineCore compiles through a precompiled header')

    def test_a_forced_include_on_the_engine_side_fails(self):
        fixture.add_flag(self.build, 'src/AfterNightEngine/src/core/Status.cpp', '/FIsrc/AfterNightEngine/Forced.h')
        self.assertFinding('AfterNightEngine forces an include')

    def test_the_product_librarys_precompiled_header_is_no_finding(self):
        workspaces = graph.load_cmake_tree(self.build, self.root)
        self.assertTrue(workspaces[0].targets['AfterNightControls'].precompiled_headers)
        self.assertEqual(graph.check_precompiled_headers(workspaces[0]), [])

    def test_two_targets_writing_one_symbol_file_fail(self):
        engine_pdb = self.root + '/bin/fixture/release/AfterNightEngine.pdb'

        def shared(target):
            for artifact in target['artifacts']:
                if artifact['path'].endswith('.pdb'):
                    artifact['path'] = engine_pdb
        fixture.edit_target(self.build, 'AfterNightPlatform', shared)
        self.assertFinding('cmake/fixture: AfterNightEngine and AfterNightPlatform share symbol file')

    def test_the_microsoft_compiler_needs_no_contraction_setting_and_clang_cl_does(self):
        def unstated(units):
            for unit in units:
                unit['command'] = unit['command'].replace(' /clang:-ffp-contract=off', '')
        fixture.edit_units(self.build, unstated)
        self.assertFinding('AfterNightEngine states no contraction setting')

        def microsoft(document):
            for toolchain in document['toolchains']:
                toolchain['compiler']['id'] = 'MSVC'
                toolchain['compiler']['path'] = 'C:/VC/bin/Hostx64/x64/cl.exe'
        fixture.edit_reply(self.build, 'toolchains-v1', microsoft)
        code, output = self.run_check()
        self.assertEqual(code, 0, output)

    def test_a_pending_record_is_not_expected_and_any_other_active_one_is(self):
        def none_pending(document):
            for entry in document['entries']:
                if entry['name'] == 'AN_REGISTRY_PENDING':
                    entry['value'] = ''
        fixture.edit_reply(self.build, 'cache-v2', none_pending)
        output = self.assertFinding('cmake/fixture/main: target AfterNightCLI is no longer made')
        self.assertIn('cmake/fixture: AfterNightCLI is active and not made', output)

    def test_a_target_the_registry_does_not_declare_fails(self):
        path = os.path.join(self.root, 'build', 'scripts', 'tools', 'consumer_targets.txt')
        with open(path, encoding='utf-8') as handle:
            text = handle.read()
        start = text.index('target EngineBenchCommon\n')
        end = text.index('\ntarget ', start)
        with open(path, 'w', encoding='utf-8') as handle:
            handle.write(text[:start] + text[end + 1:])
        later = os.path.getmtime(fixture.cmake_tree_index(self.build)) - 1
        os.utime(path, (later, later))
        self.assertFinding('cmake/fixture: EngineBenchCommon is made and consumer_targets.txt does not declare it')

    def test_a_tree_older_than_an_input_of_its_configure_is_skipped_with_its_preset(self):
        later = time.time() + 60
        os.utime(os.path.join(self.root, 'CMakeLists.txt'), (later, later))
        stream = io.StringIO()
        code = graph.main(['--repo-root', self.root], stream=stream)
        self.assertEqual(code, 1)
        self.assertIn('skipped stale CMake trees, configured before an input changed: cmake/fixture '
                      '(cmake --preset fixture)', stream.getvalue())
        self.assertIn('no current configured tree found', stream.getvalue())

    def test_two_configured_trees_writing_one_binary_collide(self):
        fixture.materialize(self.root, preset='second')
        output = self.assertFinding('cmake/fixture and cmake/second share the target binary')
        self.assertIn('afternightengine.dll', output.lower())

    def test_a_reply_that_cannot_be_read_is_a_finding(self):
        index = fixture.cmake_tree_index(self.build)
        fixture.edit_json(index, lambda document: document['reply'].pop('codemodel-v2') and None)
        self.assertFinding('its File API reply holds no codemodel object; configure the tree again')


if __name__ == '__main__':
    unittest.main(verbosity=2)
