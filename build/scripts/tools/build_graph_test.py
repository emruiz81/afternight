# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for build_graph: the model of a generated build tree, the front ends that fill it, and its dump.

Run with:
    python build/scripts/tools/build_graph_test.py

Every case writes its project files or its tree under a temporary directory of its own, so the suite needs nothing
from the real repository and never generates projects; a CMake tree is the fixture project's, put back by
cmake_tree_fixture.py.
"""

from __future__ import annotations

import glob
import io
import json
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


class VisualStudioFrontEndTests(ScratchCase):
    def test_a_project_reports_an_instruction_set_at_both_scopes(self):
        path = self.write('P.vcxproj',
                          '<?xml version="1.0" encoding="utf-8"?>\n'
                          '<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">\n'
                          '  <ItemDefinitionGroup>\n'
                          '    <ClCompile>\n'
                          '      <AdditionalOptions>/arch:AVX2 %(AdditionalOptions)</AdditionalOptions>\n'
                          '      <EnableEnhancedInstructionSet>AdvancedVectorExtensions2'
                          '</EnableEnhancedInstructionSet>\n'
                          '    </ClCompile>\n'
                          '  </ItemDefinitionGroup>\n'
                          '  <ItemGroup>\n'
                          '    <ClCompile Include="a\\b\\Simd.cpp">\n'
                          '      <AdditionalOptions>-maes %(AdditionalOptions)</AdditionalOptions>\n'
                          '    </ClCompile>\n'
                          '  </ItemGroup>\n'
                          '</Project>\n')
        target = graph.parse_vcxproj(path)
        self.assertIn(('the whole project', '/arch:AVX2'), target.compile_flags)
        self.assertIn(('the whole project', 'AdvancedVectorExtensions2'), target.compile_flags)
        self.assertIn(('a\\b\\Simd.cpp', '-maes'), target.compile_flags)

    def test_the_setting_that_means_no_precompiled_header_is_not_one(self):
        """Premake emits `NotUsing` for every file of a project without one; that is the clean tree."""
        path = self.write('AfterNightEngine.vcxproj',
                          '<?xml version="1.0" encoding="utf-8"?>\n'
                          '<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">\n'
                          '  <ItemDefinitionGroup>\n'
                          '    <ClCompile>\n'
                          '      <PrecompiledHeader>NotUsing</PrecompiledHeader>\n'
                          '    </ClCompile>\n'
                          '  </ItemDefinitionGroup>\n'
                          '</Project>\n')
        target = graph.parse_vcxproj(path)
        self.assertEqual(target.precompiled_headers, [])
        self.assertEqual(target.forced_includes, [])

    def test_a_project_reports_a_precompiled_header_at_both_scopes(self):
        path = self.write('AfterNightEngine.vcxproj',
                          '<?xml version="1.0" encoding="utf-8"?>\n'
                          '<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">\n'
                          '  <ItemDefinitionGroup>\n'
                          '    <ClCompile>\n'
                          '      <PrecompiledHeader>Use</PrecompiledHeader>\n'
                          '      <PrecompiledHeaderFile>pch.hpp</PrecompiledHeaderFile>\n'
                          '      <ForcedIncludeFiles>framework.h;%(ForcedIncludeFiles)</ForcedIncludeFiles>\n'
                          '    </ClCompile>\n'
                          '  </ItemDefinitionGroup>\n'
                          '  <ItemGroup>\n'
                          '    <ClCompile Include="a\\b\\pch.cpp">\n'
                          '      <PrecompiledHeader>Create</PrecompiledHeader>\n'
                          '    </ClCompile>\n'
                          '  </ItemGroup>\n'
                          '</Project>\n')
        target = graph.parse_vcxproj(path)
        self.assertIn(('the whole project', 'Use pch.hpp'), target.precompiled_headers)
        self.assertIn(('a\\b\\pch.cpp', 'Create pch.hpp'), target.precompiled_headers)
        self.assertIn(('the whole project', 'framework.h'), target.forced_includes)

    def test_a_project_states_its_defines_in_order(self):
        """A define is a fact of the graph the parity tool compares, so the reader keeps each one and its order,
        and leaves out what MSBuild inherits."""
        path = self.write('P.vcxproj',
                          '<?xml version="1.0" encoding="utf-8"?>\n'
                          '<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">\n'
                          '  <ItemDefinitionGroup>\n'
                          '    <ClCompile>\n'
                          '      <PreprocessorDefinitions>WIN64;NDEBUG;AN_LEVEL=2;%(PreprocessorDefinitions)'
                          '</PreprocessorDefinitions>\n'
                          '    </ClCompile>\n'
                          '  </ItemDefinitionGroup>\n'
                          '</Project>\n')
        self.assertEqual(graph.parse_vcxproj(path).defines, ['WIN64', 'NDEBUG', 'AN_LEVEL=2'])


class MakeFrontEndTests(ScratchCase):
    def test_a_makefile_pairs_a_per_file_flag_set_with_its_source(self):
        path = self.write('P.make',
                          'ALL_CXXFLAGS += $(CXXFLAGS) -m64 -mavx2\n'
                          'PERFILE_FLAGS_0 = $(ALL_CXXFLAGS) -maes -mpclmul\n'
                          'TARGET = $(TARGETDIR)/libP.so\n'
                          '$(OBJDIR)/Other.o: ../src/Other.cpp\n'
                          '\t@echo "$(notdir $<)"\n'
                          '\t$(SILENT) $(CXX) $(ALL_CXXFLAGS) -c "$<"\n'
                          '$(OBJDIR)/Simd.o: ../src/Simd.cpp\n'
                          '\t@echo "$(notdir $<)"\n'
                          '\t$(SILENT) $(CXX) $(PERFILE_FLAGS_0) -c "$<"\n')
        target = graph.parse_make_project(path)
        self.assertIn(('the whole project', '-mavx2'), target.compile_flags)
        self.assertIn(('../src/Simd.cpp', '-maes'), target.compile_flags)
        self.assertNotIn(('../src/Other.cpp', '-maes'), target.compile_flags)

    def test_a_makefile_reports_its_precompiled_header_and_forced_include(self):
        path = self.write('AfterNightEngine.make',
                          'PCH = ../../src/AfterNightEngine/pch.hpp\n'
                          'PCH_PLACEHOLDER = $(OBJDIR)/$(notdir $(PCH))\n'
                          'GCH = $(PCH_PLACEHOLDER).gch\n'
                          'FORCE_INCLUDE += -include framework.h\n'
                          'ALL_CXXFLAGS += $(CXXFLAGS) -m64\n'
                          '$(OBJDIR)/Thing.o: ../../src/AfterNightEngine/src/Thing.cpp\n'
                          '\t$(SILENT) $(CXX) -include $(PCH_PLACEHOLDER) $(ALL_CXXFLAGS) -c "$<"\n'
                          '-include $(OBJECTS:%.o=%.d)\n')
        target = graph.parse_make_project(path)
        self.assertIn(('the whole project', '../../src/AfterNightEngine/pch.hpp'), target.precompiled_headers)
        self.assertIn(('the whole project', '-include framework.h'), target.forced_includes)

    def test_a_makefile_without_one_reports_neither(self):
        """An empty `FORCE_INCLUDE +=` and the unused `.gch` rule template are what premake always emits; only a
        value means the target has one."""
        path = self.write('AfterNightEngine.make',
                          'FORCE_INCLUDE +=\n'
                          'ALL_CXXFLAGS += $(CXXFLAGS) -m64\n'
                          '$(PCH_PLACEHOLDER).gch: $(PCH)\n'
                          '\t$(SILENT) $(CXX) -x c++-header $(ALL_CXXFLAGS) -o "$@" -c "$<"\n'
                          '$(OBJDIR)/Thing.o: ../../src/AfterNightEngine/src/Thing.cpp\n'
                          '\t$(SILENT) $(CXX) $(ALL_CXXFLAGS) $(FORCE_INCLUDE) -c "$<"\n'
                          '-include $(OBJECTS:%.o=%.d)\n'
                          'ifneq (,$(PCH))\n'
                          '  -include $(PCH_PLACEHOLDER).d\n'
                          'endif\n')
        target = graph.parse_make_project(path)
        self.assertEqual(target.precompiled_headers, [])
        self.assertEqual(target.forced_includes, [])

    def test_a_makefiles_own_name_among_its_link_prerequisites_is_not_a_link(self):
        """Every binary depends on its own makefile, so that a changed link line relinks it; the makefile is a
        prerequisite of the link and nothing the link reads."""
        path = self.write('Fuzz_EngineCodec.make',
                          'LDDEPS += ../../bin/clang/release/libEngineBenchCommon.a\n'
                          'LDDEPS += Fuzz_EngineCodec.make\n'
                          'TARGET = $(TARGETDIR)/Fuzz_EngineCodec\n')
        target = graph.parse_make_project(path)
        self.assertIn('../../bin/clang/release/libEngineBenchCommon.a', target.links)
        self.assertIn('../../bin/clang/release/libEngineBenchCommon.a', target.link_dependencies)
        self.assertNotIn('Fuzz_EngineCodec.make', target.links)

    def test_a_makefile_states_its_defines_in_order(self):
        path = self.write('P.make',
                          'DEFINES += -DNDEBUG -DAN_LEVEL=2\n'
                          'ALL_CXXFLAGS += $(CXXFLAGS) -m64\n'
                          'TARGET = $(TARGETDIR)/libP.so\n')
        self.assertEqual(graph.parse_make_project(path).defines, ['NDEBUG', 'AN_LEVEL=2'])


class FreshnessTests(ScratchCase):
    def test_the_registry_is_a_definition_a_tree_can_be_older_than(self):
        definitions = self.write(os.path.join('build', 'premake', 'premake5.lua'), '-- definitions\n')
        os.utime(definitions, (1000, 1000))
        for relative in ('consumer_targets.txt', 'isolated_sources.txt'):
            registry = self.write(os.path.join('build', 'scripts', 'tools', relative), '# registry\n')
            os.utime(registry, (2000, 2000))
            self.assertEqual(graph.newest_definition_mtime(self.root), 2000)
            os.utime(registry, (500, 500))
        self.assertEqual(graph.newest_definition_mtime(self.root), 1000)


# A generated Visual Studio project with what the model reads of one: its output, its links, its include
# directories, its defines and one source.
VCXPROJ = """\
<?xml version="1.0" encoding="utf-8"?>
<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
  <PropertyGroup Condition="'$(Configuration)|$(Platform)'=='Release|x64'">
    <OutDir>..\\..\\bin\\clang-cl\\release\\</OutDir>
    <IntDir>..\\..\\obj\\{name}\\clang-cl\\x64\\Release\\</IntDir>
    <TargetName>{name}</TargetName>
    <TargetExt>{ext}</TargetExt>
  </PropertyGroup>
  <ItemDefinitionGroup Condition="'$(Configuration)|$(Platform)'=='Release|x64'">
    <ClCompile>
      <AdditionalIncludeDirectories>..\\..\\src\\{name}\\include</AdditionalIncludeDirectories>
      <PreprocessorDefinitions>NDEBUG;{define};%(PreprocessorDefinitions)</PreprocessorDefinitions>
      <AdditionalOptions>/clang:-ffp-contract=off %(AdditionalOptions)</AdditionalOptions>
    </ClCompile>
    <Link>
      <AdditionalDependencies>{links}%(AdditionalDependencies)</AdditionalDependencies>
    </Link>
  </ItemDefinitionGroup>
  <ItemGroup>
    <ClCompile Include="..\\..\\src\\{name}\\{name}.cpp" />
  </ItemGroup>
</Project>
"""


class DumpCase(ScratchCase):
    """A scratch Visual Studio tree of two workspaces, whose test solution lists a project of the main one."""

    def write_vs_tree(self, relative=os.path.join('build', 'vs2026-clang')):
        tree = os.path.join(self.root, relative)
        for directory, name, ext, define, links in (
                ('', 'AfterNightEngine', '.dll', 'AN_ENGINE_EXPORTS', ''),
                ('', 'AfterNightApp', '.exe', 'AN_APP', 'AfterNightEngine.lib;'),
                ('tests', 'Test_EngineCore', '.exe', 'AN_TESTS', 'AfterNightEngine.lib;gtest.lib;')):
            self.write(os.path.join(relative, directory, name + '.vcxproj'),
                       VCXPROJ.format(name=name, ext=ext, define=define, links=links))
        self.write(os.path.join(relative, 'AfterNight.slnx'),
                   '<Solution>\n'
                   '  <Project Path="AfterNightEngine.vcxproj" />\n'
                   '  <Project Path="AfterNightApp.vcxproj">\n'
                   '    <BuildDependency Project="AfterNightEngine.vcxproj" />\n'
                   '  </Project>\n'
                   '</Solution>\n')
        self.write(os.path.join(relative, 'tests', 'AfterNightTest.slnx'),
                   '<Solution>\n'
                   '  <Project Path="..\\AfterNightEngine.vcxproj" />\n'
                   '  <Project Path="Test_EngineCore.vcxproj">\n'
                   '    <BuildDependency Project="..\\AfterNightEngine.vcxproj" />\n'
                   '  </Project>\n'
                   '  <Project Path="..\\Gone.vcxproj" />\n'
                   '</Solution>\n')
        return tree

    def write_make_tree(self, relative=os.path.join('build', 'make-linux')):
        tree = os.path.join(self.root, relative)
        self.write(os.path.join(relative, 'AfterNightEngine.make'),
                   'TARGETDIR = ../../bin/clang/release\n'
                   'TARGET = $(TARGETDIR)/libAfterNightEngine.so\n'
                   'OBJDIR = ../../obj/AfterNightEngine/clang/Release\n'
                   'DEFINES += -DNDEBUG\n'
                   'INCLUDES += -I../../src/AfterNightEngine/include\n'
                   'ALL_CXXFLAGS += $(CXXFLAGS) -m64 -mavx2 -ffp-contract=off\n'
                   '$(OBJDIR)/Image.o: ../../src/AfterNightEngine/src/Image.cpp\n')
        self.write(os.path.join(relative, 'AfterNightApp.make'),
                   'TARGETDIR = ../../bin/clang/release\n'
                   'TARGET = $(TARGETDIR)/AfterNight\n'
                   'LIBS += -lAfterNightEngine\n'
                   'LDDEPS += AfterNightApp.make\n'
                   '$(OBJDIR)/main.o: ../../src/AfterNightApp/main.cpp\n')
        self.write(os.path.join(relative, 'Makefile'),
                   'AfterNightEngine:\n'
                   'AfterNightApp: AfterNightEngine\n')
        return tree


class TreeKindTests(DumpCase):
    def test_each_generator_is_told_by_what_it_wrote(self):
        self.assertEqual(graph.tree_kind(self.write_vs_tree()), 'vs')
        self.assertEqual(graph.tree_kind(self.write_make_tree()), 'make')

    def test_a_directory_with_no_project_is_no_tree(self):
        os.makedirs(os.path.join(self.root, 'empty'))
        self.assertIsNone(graph.tree_kind(os.path.join(self.root, 'empty')))
        self.assertIsNone(graph.tree_kind(os.path.join(self.root, 'missing')))


class DumpTests(DumpCase):
    def round_trip(self, workspaces):
        first = graph.dump_workspaces('tree', 'vs', workspaces, self.root)
        again = graph.dump_workspaces('tree', 'vs', graph.load_dump(first, self.root), self.root)
        return first, again

    def test_a_visual_studio_tree_round_trips(self):
        tree = self.write_vs_tree()
        first, again = self.round_trip(graph.load_tree('', 'vs2026-clang', tree, 'vs'))
        self.assertEqual(first, again)
        targets = first['workspaces'][0]['targets']
        self.assertEqual(sorted(targets), ['AfterNightApp', 'AfterNightEngine'])
        self.assertEqual(targets['AfterNightApp']['defines'], ['NDEBUG', 'AN_APP'])
        self.assertEqual(targets['AfterNightApp']['links'], ['AfterNightEngine.lib'])

    def test_a_make_tree_round_trips(self):
        tree = self.write_make_tree()
        first, again = self.round_trip(graph.load_tree('', 'make-linux', tree, 'make'))
        self.assertEqual(first, again)
        engine = first['workspaces'][0]['targets']['AfterNightEngine']
        self.assertEqual(engine['outputs'], ['libAfterNightEngine.so'])
        self.assertEqual(engine['include_dirs'], ['../../src/AfterNightEngine/include'])
        self.assertIn(['the whole project', '-ffp-contract=off'], engine['compile_flags'])

    def test_a_project_file_is_named_from_the_repository_root(self):
        """Two checkouts in two places describe one tree alike; only where the project file lies in the checkout
        is a fact of the tree."""
        dump = graph.dump_workspaces('tree', 'vs', graph.load_tree('', 'tree', self.write_vs_tree(), 'vs'),
                                     self.root)
        self.assertEqual(dump['workspaces'][0]['targets']['AfterNightApp']['location'],
                         'build/vs2026-clang/AfterNightApp.vcxproj')

    def test_a_project_another_workspace_lists_keeps_its_place_and_a_missing_one_stays_missing(self):
        workspaces = graph.load_dump(
            graph.dump_workspaces('tree', 'vs', graph.load_tree('', 'tree', self.write_vs_tree(), 'vs'),
                                  self.root), self.root)
        listed = workspaces[1].solutions['AfterNightTest.slnx']
        engine, dependencies = listed['AfterNightEngine']
        self.assertEqual(engine.name, 'AfterNightEngine')
        self.assertEqual(engine.outputs, ['AfterNightEngine'])
        self.assertEqual(dependencies, [])
        self.assertEqual(listed['Test_EngineCore'][1], ['AfterNightEngine'])
        self.assertIsNone(listed['Gone'][0])

    def test_the_dump_is_a_stable_text(self):
        """Keys sorted and the lists in the model's order, so two dumps of one tree are one file."""
        workspaces = graph.load_tree('', 'tree', self.write_vs_tree(), 'vs')
        first = graph.dump_text(graph.dump_workspaces('tree', 'vs', workspaces, self.root))
        second = graph.dump_text(graph.dump_workspaces('tree', 'vs', workspaces, self.root))
        self.assertEqual(first, second)
        self.assertEqual(first, json.dumps(json.loads(first), indent=1, sort_keys=True) + '\n')
        # A list is the generator's order, not sorted: AN_APP would sort before NDEBUG.
        app = json.loads(first)['workspaces'][0]['targets']['AfterNightApp']
        self.assertEqual(app['defines'], ['NDEBUG', 'AN_APP'])


class DumpCommandTests(DumpCase):
    def run_main(self, *arguments):
        stream = io.StringIO()
        return graph.main(list(arguments), stream=stream), stream.getvalue()

    def test_the_command_writes_the_model_of_a_tree(self):
        tree = self.write_vs_tree()
        output = os.path.join(self.root, 'out', 'model.json')
        code, text = self.run_main('dump', tree, '--output', output, '--repo-root', self.root)
        self.assertEqual(code, 0, text)
        with open(output, encoding='utf-8') as handle:
            data = json.load(handle)
        self.assertEqual(data['tree'], 'vs2026-clang')
        self.assertEqual(data['kind'], 'vs')
        self.assertEqual([workspace['label'] for workspace in data['workspaces']],
                         ['vs2026-clang/main', 'vs2026-clang/tests'])
        self.assertIn('3 targets', text)

    def test_a_tree_is_found_from_the_repository_root_too(self):
        self.write_make_tree()
        output = os.path.join(self.root, 'model.json')
        code, text = self.run_main('dump', os.path.join('build', 'make-linux'), '--output', output,
                                   '--repo-root', self.root)
        self.assertEqual(code, 0, text)
        with open(output, encoding='utf-8') as handle:
            self.assertEqual(json.load(handle)['tree'], 'make-linux')

    def test_a_directory_with_no_tree_is_refused(self):
        os.makedirs(os.path.join(self.root, 'empty'))
        code, text = self.run_main('dump', os.path.join(self.root, 'empty'), '--output',
                                   os.path.join(self.root, 'model.json'), '--repo-root', self.root)
        self.assertEqual(code, 1)
        self.assertIn('no generated project tree', text)
        self.assertFalse(os.path.exists(os.path.join(self.root, 'model.json')))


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
