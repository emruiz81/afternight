# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for build_graph: the model of a generated build tree, the front ends that fill it, and its dump.

Run with:
    python build/scripts/tools/build_graph_test.py

Every case writes its project files or its tree under a temporary directory of its own, so the suite needs nothing
from the real repository and never generates projects.
"""

from __future__ import annotations

import io
import json
import os
import shutil
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import build_graph as graph  # noqa: E402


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


if __name__ == '__main__':
    unittest.main(verbosity=2)
