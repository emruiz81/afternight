# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for build_parity: what it reads of a build, what it takes for one thing written two ways, and what it reports.

Run with:
    python build/scripts/tools/build_parity_test.py

Every case writes its command logs, trees and reports under a temporary directory of its own; no case runs a compiler,
make or a symbol reader. Each normalization has a case that two spellings of one command meet, and beside it a case
where a real difference survives it, so that no normalization can hide what it was not written to hide.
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

import build_parity as parity  # noqa: E402

# A Windows command is read by Windows' path rules and a GNU one by POSIX rules, on any host, so the cases name a
# checkout of each kind rather than this host's.
ROOT = 'E:\\afternight'
PROJECT = ROOT + '\\build\\vs2026-clang'
GNU_ROOT = '/work/afternight'


def write_log(path, records, encoding='utf-16'):
    """A command log as MSBuild writes one: each record a `^` line of sources, then its command."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    text = ''.join('^%s\r\n%s\r\n' % ('|'.join(sources), command) for sources, command in records)
    with open(path, 'wb') as handle:
        handle.write(text.encode(encoding))


def compile_rows(first, second, style='msvc', first_directory=PROJECT, second_directory=PROJECT,
                 source='E:\\afternight\\src\\A\\a.cpp', root=ROOT):
    return parity.fact_rows(parity.normalize_compile(first, style, first_directory, root, source),
                            parity.normalize_compile(second, style, second_directory, root, source))


def link_rows(first, second, style='msvc', first_directory=PROJECT, second_directory=PROJECT, root=ROOT):
    return parity.fact_rows(parity.normalize_link(first, style, first_directory, root),
                            parity.normalize_link(second, style, second_directory, root))


class ScratchCase(unittest.TestCase):
    def setUp(self):
        self.root = tempfile.mkdtemp(prefix='an-build-parity-test-')
        self.addCleanup(shutil.rmtree, self.root, True)

    def path(self, *parts):
        return os.path.join(self.root, *parts)

    def write(self, relative, text):
        path = self.path(relative)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w', encoding='utf-8') as handle:
            handle.write(text)
        return path


class CommandLogTests(ScratchCase):
    def test_a_compile_log_of_the_clang_cl_toolset_is_read_per_source(self):
        path = self.path('X.tlog', 'clang-cl.command.1.tlog')
        write_log(path, [(['E:\\AFTERNIGHT\\SRC\\X\\A.CPP'], '/c /O2 E:\\AFTERNIGHT\\SRC\\X\\A.CPP'),
                         (['E:\\AFTERNIGHT\\SRC\\X\\B.CPP'], '/c /O1 E:\\AFTERNIGHT\\SRC\\X\\B.CPP')])
        self.assertEqual(parity.read_command_log(path),
                         [(['E:\\AFTERNIGHT\\SRC\\X\\A.CPP'], '/c /O2 E:\\AFTERNIGHT\\SRC\\X\\A.CPP'),
                          (['E:\\AFTERNIGHT\\SRC\\X\\B.CPP'], '/c /O1 E:\\AFTERNIGHT\\SRC\\X\\B.CPP')])

    def test_a_link_log_of_lld_link_is_read_whole_across_its_lines(self):
        """A link record names its objects on the `^` line and runs its command on across several lines, one object
        a line; the command is all of them."""
        path = self.path('X.tlog', 'lld-link.command.1.tlog')
        os.makedirs(os.path.dirname(path))
        with open(path, 'wb') as handle:
            handle.write(('^E:\\A.OBJ|E:\\B.OBJ\r\n/OUT:"E:\\BIN\\X.EXE" X.LIB  "E:\\A.OBJ"\r\n"E:\\B.OBJ"\r\n'
                          ).encode('utf-16'))
        self.assertEqual(parity.read_command_log(path),
                         [(['E:\\A.OBJ', 'E:\\B.OBJ'], '/OUT:"E:\\BIN\\X.EXE" X.LIB  "E:\\A.OBJ" "E:\\B.OBJ"')])

    def test_the_microsoft_compilers_logs_are_read_alike_and_a_record_of_several_sources_serves_each(self):
        """CL compiles several sources in one call; the record lists them all and its command serves each."""
        directory = self.path('obj', 'X', 'msvc', 'x64', 'Release')
        write_log(os.path.join(directory, 'X.tlog', 'CL.command.1.tlog'),
                  [(['E:\\S\\A.CPP', 'E:\\S\\B.CPP'], '/c /O2 E:\\S\\A.CPP E:\\S\\B.CPP')])
        write_log(os.path.join(directory, 'X.tlog', 'link.command.1.tlog'), [(['E:\\O\\A.OBJ'], '/OUT:X.EXE A.OBJ')])
        logs = parity.command_logs(directory)
        self.assertEqual(sorted(logs), ['compile', 'link'])
        self.assertEqual(parity.read_command_log(logs['compile'][0])[0][0], ['E:\\S\\A.CPP', 'E:\\S\\B.CPP'])

    def test_command_logs_are_found_by_toolset_and_the_other_logs_are_not_commands(self):
        directory = self.path('obj', 'X', 'clang-cl', 'x64', 'Release')
        for name in ('clang-cl.command.1.tlog', 'lld-link.command.1.tlog', 'clang-cl.read.1.tlog',
                     'rc.command.1.tlog', 'Cl.items.tlog'):
            write_log(os.path.join(directory, 'AfterNig.C7D0EF2D.tlog', name), [(['E:\\A'], '/c')])
        write_log(os.path.join(directory, 'Lib.tlog', 'llvm-lib.command.1.tlog'), [(['E:\\A.OBJ'], '/OUT:A.LIB')])
        logs = parity.command_logs(directory)
        self.assertEqual({kind: [os.path.basename(path) for path in paths] for kind, paths in logs.items()},
                         {'compile': ['clang-cl.command.1.tlog'], 'link': ['lld-link.command.1.tlog'],
                          'archive': ['llvm-lib.command.1.tlog']})

    def test_a_log_without_a_byte_order_mark_is_read_as_utf_8(self):
        path = self.path('X.tlog', 'clang-cl.command.1.tlog')
        write_log(path, [(['E:\\A.CPP'], '/c E:\\A.CPP')], encoding='utf-8')
        self.assertEqual(parity.read_command_log(path), [(['E:\\A.CPP'], '/c E:\\A.CPP')])


class SplitTests(unittest.TestCase):
    def test_a_windows_command_line_keeps_a_quoted_path_whole_and_drops_its_quotes(self):
        self.assertEqual(parity.split_windows('/c /I"..\\A B\\inc" /Fo"E:\\X\\\\" /D NDEBUG'),
                         ['/c', '/I..\\A B\\inc', '/FoE:\\X\\', '/D', 'NDEBUG'])

    def test_an_escaped_quote_is_part_of_its_argument(self):
        self.assertEqual(parity.split_windows('/D "NAME=\\"value\\"" x'), ['/D', 'NAME="value"', 'x'])


class PathRootTests(unittest.TestCase):
    """A path written from the repository root and one written from the project's directory are one path."""

    def test_a_path_from_the_root_and_from_the_project_directory_are_one_path(self):
        self.assertEqual(compile_rows('/c /IE:\\AFTERNIGHT\\SRC\\A\\INCLUDE /I"E:\\afternight\\vcpkg\\inc"',
                                      '/c /I..\\..\\src\\A\\include /I..\\..\\vcpkg\\inc'), [])

    def test_a_project_elsewhere_writes_the_same_path_another_way(self):
        """A CMake tree writes from build/cmake/<preset>; the directory each command ran in resolves it."""
        self.assertEqual(compile_rows('/c /I..\\..\\src\\A\\include',
                                      '/c /I..\\..\\..\\src\\A\\include',
                                      second_directory=ROOT + '\\build\\cmake\\clang-cl-release'), [])

    def test_two_include_directories_in_another_order_are_a_difference(self):
        rows = compile_rows('/c /I..\\..\\src\\A\\include /I..\\..\\src\\B\\include',
                            '/c /I..\\..\\src\\B\\include /I..\\..\\src\\A\\include')
        self.assertEqual(len(rows), 1, rows)
        self.assertTrue(rows[0].startswith('include directories in another order'), rows)


class SpellingTests(unittest.TestCase):
    """`-I` and `/I`, `-D` and `/D`, attached and apart, quoted and bare: one option each."""

    def test_the_spellings_of_an_include_and_a_define_are_one(self):
        self.assertEqual(compile_rows('/c -I ..\\..\\src\\A -DFOO=1 -D BAR /UOLD',
                                      '/c /I"..\\..\\src\\A" /D FOO=1 /DBAR -U OLD'), [])

    def test_a_changed_define_is_a_difference(self):
        rows = compile_rows('/c /D FOO=1', '/c /D FOO=2')
        self.assertEqual(sorted(rows), ['define only in the first: FOO=1', 'define only in the second: FOO=2'])

    def test_a_system_include_is_not_an_include(self):
        """A third-party directory searched as the system's is a stated difference of the new build, never an
        include written another way."""
        rows = compile_rows('/c /I..\\..\\vcpkg\\inc', '/c /external:I..\\..\\vcpkg\\inc')
        self.assertIn('include directory only in the first: vcpkg/inc', rows)
        self.assertIn('system include directory only in the second: vcpkg/inc', rows)


class OutputPathTests(unittest.TestCase):
    """Where an object, a program database or a binary is written is the layout's business, not the command's."""

    def test_object_and_program_database_paths_are_not_compared(self):
        self.assertEqual(compile_rows('/c /O2 /Fo"E:\\AFTERNIGHT\\OBJ\\A\\\\" /Fd"E:\\AFTERNIGHT\\OBJ\\A\\vc.pdb"',
                                      '/c /O2 /FoCMakeFiles\\A.dir\\a.cpp.obj /FdCMakeFiles\\A.dir\\'), [])
        self.assertEqual(link_rows('/OUT:"E:\\AFTERNIGHT\\BIN\\CLANG-CL\\RELEASE\\A.EXE" '
                                   '/PDB:"E:\\AFTERNIGHT\\BIN\\A.PDB" '
                                   '"E:\\AFTERNIGHT\\OBJ\\A\\CLANG-CL\\X64\\RELEASE\\MAIN.OBJ" B.LIB',
                                   '/OUT:..\\..\\..\\bin\\clang-cl-cmake\\release\\A.exe /PDB:A.pdb '
                                   'CMakeFiles\\A.dir\\src\\main.cpp.obj ..\\..\\..\\lib\\b.lib',
                                   second_directory=ROOT + '\\build\\cmake\\clang-cl-release'), [])

    def test_a_dropped_instruction_set_is_a_difference(self):
        rows = compile_rows('/c /O2 /arch:AVX2 /FoA\\', '/c /O2 /FoB\\')
        self.assertEqual(rows, ['option only in the first: /arch:AVX2'])

    def test_a_binary_of_another_name_is_a_difference(self):
        rows = link_rows('/OUT:A.EXE A.OBJ', '/OUT:A_d.exe A.OBJ')
        self.assertEqual(sorted(rows), ['output only in the first: a.exe', 'output only in the second: a_d.exe'])


class OrderTests(unittest.TestCase):
    """Options are a set; include directories and link inputs are a sequence, and defines are one where a macro is
    named twice."""

    def test_options_in_another_order_are_one_command(self):
        self.assertEqual(compile_rows('/c /O2 /GS /EHsc /std:c++20', '/c /std:c++20 /EHsc /GS /O2'), [])
        self.assertEqual(link_rows('/OUT:A.EXE /OPT:REF /OPT:ICF A.OBJ B.OBJ',
                                   '/OPT:ICF /OUT:A.EXE A.OBJ /OPT:REF B.OBJ'), [])

    def test_objects_in_another_order_are_a_difference(self):
        """A program's static objects are made in the order its objects are linked, and a test framework registers
        its cases, and runs them, in that order."""
        rows = link_rows('/OUT:A.EXE A.OBJ B.OBJ C.OBJ', '/OUT:A.EXE B.cpp.obj A.cpp.obj C.cpp.obj')
        self.assertEqual(rows, ['objects in another order: first [a, b, c]; second [b, a, c]'])

    def test_the_objects_both_links_hold_keep_their_order_beside_one_only_one_holds(self):
        rows = link_rows('/OUT:A.EXE A.OBJ B.OBJ', '/OUT:A.EXE PCH.OBJ B.OBJ A.OBJ')
        self.assertEqual(sorted(rows), ['object only in the second: pch',
                                        'objects in another order: first [a, b]; second [b, a]'])
        self.assertEqual(link_rows('/OUT:A.EXE A.OBJ B.OBJ', '/OUT:A.EXE PCH.OBJ A.OBJ B.OBJ'),
                         ['object only in the second: pch'])

    def test_a_library_dropped_from_a_link_line_is_a_difference(self):
        rows = link_rows('/OUT:A.EXE A.OBJ ENGINE.LIB GSL.LIB', '/OUT:A.EXE A.OBJ ENGINE.LIB')
        self.assertEqual(rows, ['library only in the first: gsl.lib'])

    def test_libraries_in_another_order_are_a_difference(self):
        rows = link_rows('/OUT:A.EXE ENGINE.LIB GSL.LIB', '/OUT:A.EXE GSL.LIB ENGINE.LIB')
        self.assertEqual(len(rows), 1, rows)
        self.assertTrue(rows[0].startswith('libraries in another order'), rows)

    def test_a_define_given_twice_keeps_both(self):
        rows = compile_rows('/c /D A=1 /D A=2', '/c /D A=1')
        self.assertEqual(rows, ['define only in the first: A=2'])

    def test_defines_in_another_order_are_one_command(self):
        self.assertEqual(compile_rows('/c /D WIN64 /D A_EXPORTS /D NDEBUG', '/c -DA_EXPORTS -DNDEBUG -DWIN64'), [])

    def test_a_macro_named_twice_keeps_its_order(self):
        rows = compile_rows('/c /D A=1 /D B /D A=2', '/c /D A=2 /D B /D A=1')
        self.assertEqual(len(rows), 1, rows)
        self.assertTrue(rows[0].startswith('defines in another order'), rows)

    def test_an_option_given_twice_is_given(self):
        self.assertEqual(compile_rows('/c /O2 -fPIC -fPIC', '/c /O2 -fPIC'), [])
        self.assertEqual(link_rows('/OUT:A.EXE /OPT:REF /OPT:REF A.OBJ', '/OUT:A.EXE /OPT:REF A.OBJ'), [])


class GnuCommandTests(unittest.TestCase):
    def test_a_gnu_command_is_normalized_alike(self):
        directory = GNU_ROOT + '/build/make-linux'
        rows = compile_rows('clang++ -c -O3 -I../../src/A -isystem ../../vcpkg/inc -DNDEBUG -MMD -MP '
                            '-MF "../../obj/A/a.d" -o "../../obj/A/a.o" "../../src/A/a.cpp"',
                            'clang++ -O3 -c -I ../../src/A -isystem../../vcpkg/inc -D NDEBUG -MMD -MP '
                            '-MF CMakeFiles/A.dir/a.cpp.o.d -o CMakeFiles/A.dir/a.cpp.o ../../src/A/a.cpp',
                            style='gnu', first_directory=directory, second_directory=directory,
                            source='../../src/A/a.cpp', root=GNU_ROOT)
        self.assertEqual(rows, [])

    def test_a_gnu_link_names_its_libraries_and_their_order(self):
        directory = GNU_ROOT + '/build/make-linux'
        first = parity.normalize_link('clang++ -o ../../bin/clang/release/A a.o -L../../lib -lEngine -lgsl '
                                      '-Wl,-rpath,$$ORIGIN', 'gnu', directory, GNU_ROOT)
        self.assertEqual(first['library'], ['-lEngine', '-lgsl'])
        self.assertEqual(first['library directory'], ['lib'])
        self.assertEqual(first['output'], ['A'])
        second = parity.normalize_link('clang++ -o A a.o -L../../lib -lgsl -lEngine -Wl,-rpath,$$ORIGIN', 'gnu',
                                       directory, GNU_ROOT)
        rows = parity.fact_rows(first, second)
        self.assertEqual(len(rows), 1, rows)
        self.assertTrue(rows[0].startswith('libraries in another order'), rows)


class GnuLinkSpellingTests(unittest.TestCase):
    """What a GNU link spells two ways means one thing: a linker argument handed through `-Wl,` or `-Xlinker`, an
    option's value after `=` or as the next argument, a whole-archive region closed by `--no-whole-archive` or by
    `--pop-state`, a word the shell unquotes. The file in which the linker lists what it read is Ninja's bookkeeping."""

    PREMAKE = GNU_ROOT + '/build/make-linux'
    CMAKE = GNU_ROOT + '/build/cmake/linux-release'

    def rows(self, first, second):
        return link_rows(first, second, style='gnu', first_directory=self.PREMAKE, second_directory=self.CMAKE,
                         root=GNU_ROOT)

    def test_a_linker_argument_is_the_same_through_wl_or_xlinker(self):
        self.assertEqual(self.rows('clang++ -shared -o libA.so a.o -Wl,-Bsymbolic -Wl,--exclude-libs,ALL '
                                   '-Wl,-z,noexecstack',
                                   '/usr/bin/clang++ -shared -Xlinker -Bsymbolic -Xlinker --exclude-libs -Xlinker ALL '
                                   '-Xlinker -z -Xlinker noexecstack -o libA.so a.o'), [])

    def test_an_option_s_value_after_an_equals_sign_is_the_same_value(self):
        self.assertEqual(self.rows('clang++ -shared -o libA.so a.o -Wl,-soname=libA.so',
                                   '/usr/bin/clang++ -shared -Wl,-soname,libA.so -o libA.so a.o'), [])

    def test_a_linker_option_s_other_value_is_a_difference(self):
        rows = self.rows('clang++ -shared -o libA.so a.o -Wl,-soname=libA.so',
                         '/usr/bin/clang++ -shared -Xlinker -soname -Xlinker libB.so -o libA.so a.o')
        self.assertEqual(sorted(rows), ['option only in the first: -Wl,-soname,libA.so',
                                        'option only in the second: -Wl,-soname,libB.so'])

    def test_a_whole_archive_region_closed_either_way_holds_the_same_libraries(self):
        second = ('/usr/bin/clang++ -shared -o libA.so a.o -Xlinker --push-state -Xlinker --whole-archive -lc1 -lc2 '
                  '-Xlinker --pop-state -lz')
        self.assertEqual(self.rows('clang++ -shared -o libA.so a.o -Wl,--whole-archive -lc1 -lc2 '
                                   '-Wl,--no-whole-archive -lz', second), [])
        self.assertEqual(parity.normalize_link(second, 'gnu', self.CMAKE, GNU_ROOT)['library'],
                         ['--whole-archive -lc1', '--whole-archive -lc2', '-lz'])

    def test_a_library_taken_out_of_a_whole_archive_region_is_a_difference(self):
        rows = self.rows('clang++ -shared -o libA.so a.o -Wl,--whole-archive -lc1 -Wl,--no-whole-archive',
                         '/usr/bin/clang++ -shared -o libA.so a.o -lc1')
        self.assertEqual(sorted(rows), ['library only in the first: --whole-archive -lc1',
                                        'library only in the second: -lc1'])

    def test_a_word_the_shell_unquotes_is_read_as_the_shell_reads_it(self):
        self.assertEqual(self.rows("clang++ -shared -o libA.so a.o -Wl,-rpath,'$ORIGIN'",
                                   '/usr/bin/clang++ -shared -o libA.so a.o -Wl,-rpath,"\\$ORIGIN"'), [])

    def test_a_directory_a_run_path_names_is_read_from_the_root(self):
        option = parity.normalize_link('/usr/bin/clang++ -o A a.o -Wl,-rpath-link,%s/openfits/lib:%s/openxisf/lib '
                                       '-Wl,-rpath,$ORIGIN:$ORIGIN/lib' % (GNU_ROOT, GNU_ROOT), 'gnu', self.CMAKE,
                                       GNU_ROOT)['option']
        self.assertIn('-Wl,-rpath-link,openfits/lib:openxisf/lib', option)
        self.assertIn('-Wl,-rpath,$ORIGIN:$ORIGIN/lib', option)

    def test_a_run_path_given_in_several_options_is_the_one_the_linker_writes(self):
        """The linker joins the directories of every -rpath in order and writes a directory once."""
        self.assertEqual(self.rows("clang++ -o A a.o -Wl,-rpath,'$ORIGIN':'$ORIGIN/lib' -Wl,-rpath,'$ORIGIN/lib'",
                                   '/usr/bin/clang++ -o A a.o -Wl,-rpath,"\\$ORIGIN:\\$ORIGIN/lib"'), [])
        self.assertEqual(self.rows('clang++ -o A a.o -Wl,-rpath,$ORIGIN -Xlinker -rpath -Xlinker $ORIGIN/lib',
                                   '/usr/bin/clang++ -o A a.o -Wl,-rpath,$ORIGIN:$ORIGIN/lib'), [])

    def test_a_run_path_in_another_order_is_a_difference(self):
        rows = self.rows('clang++ -o A a.o -Wl,-rpath,$ORIGIN -Wl,-rpath,$ORIGIN/lib',
                         '/usr/bin/clang++ -o A a.o -Wl,-rpath,$ORIGIN/lib:$ORIGIN')
        self.assertEqual(sorted(rows), ['option only in the first: -Wl,-rpath,$ORIGIN:$ORIGIN/lib',
                                        'option only in the second: -Wl,-rpath,$ORIGIN/lib:$ORIGIN'])

    def test_the_file_of_what_a_link_read_is_bookkeeping(self):
        self.assertEqual(self.rows('clang++ -o A a.o', '/usr/bin/clang++ -Xlinker '
                                   '--dependency-file=src/A/CMakeFiles/A.dir/link.d -o A a.o'), [])


class MakeDryRunTests(unittest.TestCase):
    def test_a_dry_run_gives_each_unit_its_command_and_the_link_its_own(self):
        text = ('echo "==== Building AfterNightPlatform (release) ===="\n'
                'mkdir -p ../../obj/AfterNightPlatform/clang/Release\n'
                'echo "Logger.cpp"\n'
                'clang++ -O3 -c -o "../../obj/P/Logger.o" -MF "../../obj/P/Logger.d" "../../src/P/Logger.cpp"\n'
                'echo Linking AfterNightPlatform\n'
                'clang++ -o "../../bin/clang/release/libAfterNightPlatform.so" ../../obj/P/Logger.o -shared -lpthread\n'
                'ar -rcs "../../bin/clang/release/libStatic.a" ../../obj/P/Logger.o\n')
        records = parity.parse_make_dry_run(text)
        self.assertEqual([sources for sources, _command in records['compile']], [['../../src/P/Logger.cpp']])
        self.assertEqual(len(records['link']), 1)
        self.assertIn('-shared', records['link'][0][1])
        self.assertEqual(len(records['archive']), 1)

    def test_a_precompiled_header_is_the_unit_its_compile_names(self):
        """A header compiled on its own is a unit of the build, as the source that makes MSVC's precompiled header is:
        named by the header, not by the header it force-includes or by the files the command writes."""
        text = ('clang++ -x c++-header -MD -MP -DNDEBUG -include "../../src/P/Config.hpp" '
                '-o "../../obj/P/stdafx.hpp.gch" -MF "../../obj/P/stdafx.hpp.d" -c "../../src/P/stdafx.hpp"\n'
                'clang++ -MD -MP -DNDEBUG -include ../../obj/P/stdafx.hpp -o "../../obj/P/Logger.o" '
                '-MF "../../obj/P/Logger.d" -c "../../src/P/Logger.cpp"\n')
        records = parity.parse_make_dry_run(text)
        self.assertEqual([sources for sources, _command in records['compile']],
                         [['../../src/P/stdafx.hpp'], ['../../src/P/Logger.cpp']])


PE_READING = """\
File: E:/afternight/bin/clang-cl/release/AfterNightPlatform.dll
Format: COFF-x86-64
ImageFileHeader {
  Machine: IMAGE_FILE_MACHINE_AMD64 (0x8664)
}
ImageOptionalHeader {
  Subsystem: IMAGE_SUBSYSTEM_WINDOWS_CUI (0x3)
  SizeOfStackReserve: 1048576
}
Export {
  Ordinal: 1
  Name: ??0LoggingConfig@platform@an@@QEAA@XZ
  RVA: 0x46770
}
Export {
  Ordinal: 2
  Name: initializeLogging
  RVA: 0x465A0
}
Import {
  Name: KERNEL32.dll
  ImportLookupTableRVA: 0x1
  Symbol: CloseHandle (0)
}
DelayImport {
  Name: dbghelp.dll
  Symbol: StackWalk64 (0)
}
Resources [
  Type: MANIFEST (ID 24) [
    Name: (ID 1) [
      Language: (ID 1033) [
        Data [
          Data (
            0000: 3C777332 3A6C6F6E 67506174 68417761 |<ws2:longPathAwa|
            0010: 72653E74 7275653C 2F777332 3A6C6F6E |re>true</ws2:lon|
            0020: 67506174 68417761 72653E            |gPathAware>|
          )
        ]
      ]
    ]
  ]
]
"""

ELF_READING = """\
File: ../../bin/clang/release/libAfterNightPlatform.so
Format: elf64-x86-64
DynamicSection [ (30 entries)
  Tag                Type                 Name/Value
  0x0000000000000001 NEEDED               Shared library: [libc.so.6]
  0x000000000000001D RUNPATH              Library runpath: [$ORIGIN:$ORIGIN/lib]
]
NeededLibraries [
  libc.so.6
  libstdc++.so.6
]
DynamicSymbols [
  Symbol {
    Name:  (0)
    Section: Undefined (0x0)
  }
  Symbol {
    Name: _ZN2an8platform17initializeLoggingEv (812)
    Value: 0x46770
    Size: 112
    Binding: Global (0x1)
    Type: Function (0x2)
    Other: 0
    Section: .text (0xE)
  }
  Symbol {
    Name: _ZN7QString8fromUtf8E14QByteArrayView (960)
    Value: 0x467F0
    Size: 64
    Binding: Weak (0x2)
    Type: Function (0x2)
    Other: 0
    Section: .text (0xE)
  }
  Symbol {
    Name: malloc@GLIBC_2.2.5 (40)
    Section: Undefined (0x0)
  }
]
"""

DEBUGLINK_READING = """\
String dump of section '.gnu_debuglink':
[     0] libAfterNightPlatform.so.debug
"""


class BinaryFactTests(unittest.TestCase):
    def test_a_pe_reading_gives_exports_imports_subsystem_stack_and_long_paths(self):
        facts = parity.pe_facts(PE_READING)
        self.assertEqual(facts['export'], ['??0LoggingConfig@platform@an@@QEAA@XZ', 'initializeLogging'])
        self.assertEqual(facts['import'], ['delay:dbghelp.dll', 'kernel32.dll'])
        self.assertEqual(facts['subsystem'], ['IMAGE_SUBSYSTEM_WINDOWS_CUI'])
        self.assertEqual(facts['stack reserve'], ['1048576'])
        self.assertEqual(facts['long path aware'], ['true'])

    def test_a_pe_without_a_manifest_says_so(self):
        facts = parity.pe_facts(PE_READING.split('Resources [')[0])
        self.assertEqual(facts['long path aware'], ['no manifest'])

    def test_an_elf_reading_gives_symbols_needed_runpath_and_debug_link(self):
        facts = parity.elf_facts(ELF_READING, DEBUGLINK_READING)
        self.assertEqual(facts['export'], ['_ZN2an8platform17initializeLoggingEv'])
        self.assertEqual(facts['needed'], ['libc.so.6', 'libstdc++.so.6'])
        self.assertEqual(facts['runpath'], ['$ORIGIN:$ORIGIN/lib'])
        self.assertEqual(facts['debug link'], ['libAfterNightPlatform.so.debug'])

    def test_a_weak_definition_is_a_weak_export_and_not_an_export(self):
        """A weak definition is a copy of an inline function, a template's instance or an inline variable, which a
        binary emits where the compiler kept it out of line; what it defines once is its interface."""
        facts = parity.elf_facts(ELF_READING, DEBUGLINK_READING)
        self.assertNotIn('_ZN7QString8fromUtf8E14QByteArrayView', facts['export'])
        self.assertEqual(facts['weak export'], ['_ZN7QString8fromUtf8E14QByteArrayView'])


class RegisterTests(ScratchCase):
    def test_an_entry_names_rows_by_pattern_and_a_reason(self):
        path = self.write('register.txt',
                          '# level  target  subject  difference  reason\n'
                          'L2\t*\t*\toption only in the first: /Zi\tRelease writes /Z7, which a compiler cache can '
                          'cache\n')
        entries = parity.read_register(path)
        row = parity.Row('L2', 'AfterNightCLI', 'src/afternightcli/main.cpp', 'option only in the first: /Zi')
        self.assertEqual(parity.explaining(entries, row).reason,
                         'Release writes /Z7, which a compiler cache can cache')
        self.assertIsNone(parity.explaining(entries, row._replace(difference='option only in the first: /Od')))

    def test_an_entry_without_a_reason_is_refused(self):
        path = self.write('register.txt', 'L2\t*\t*\toption only in the first: /Zi\t\n')
        with self.assertRaises(parity.RegisterError):
            parity.read_register(path)

    def test_an_entry_of_an_unknown_level_is_refused(self):
        path = self.write('register.txt', 'L9\t*\t*\t*\twhy\n')
        with self.assertRaises(parity.RegisterError):
            parity.read_register(path)


VCXPROJ = """\
<?xml version="1.0" encoding="utf-8"?>
<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
  <PropertyGroup Condition="'$(Configuration)|$(Platform)'=='Release|x64'">
    <OutDir>..\\..\\bin\\clang-cl\\release\\</OutDir>
    <IntDir>..\\..\\obj\\{name}\\clang-cl\\x64\\Release\\</IntDir>
    <TargetName>{name}</TargetName>
    <TargetExt>.exe</TargetExt>
  </PropertyGroup>
  <ItemDefinitionGroup Condition="'$(Configuration)|$(Platform)'=='Release|x64'">
    <ClCompile>
      <AdditionalIncludeDirectories>..\\..\\src\\{name}\\include</AdditionalIncludeDirectories>
      <PreprocessorDefinitions>NDEBUG;%(PreprocessorDefinitions)</PreprocessorDefinitions>
    </ClCompile>
    <Link>
      <AdditionalDependencies>AfterNightEngine.lib;%(AdditionalDependencies)</AdditionalDependencies>
    </Link>
  </ItemDefinitionGroup>
  <ItemGroup>
    <ClCompile Include="..\\..\\src\\{name}\\main.cpp" />
  </ItemGroup>
</Project>
"""


def gtest_report(cases):
    """A report as gtest writes one: `cases` maps `Suite.Case` to passed, skipped or failed."""
    suites = {}
    for name, outcome in cases.items():
        suite, case = name.split('.')
        entry = {'name': case, 'status': 'RUN', 'result': 'SKIPPED' if outcome == 'skipped' else 'COMPLETED',
                 'classname': suite}
        if outcome == 'failed':
            entry['failures'] = [{'failure': 'expected 1', 'type': ''}]
        suites.setdefault(suite, []).append(entry)
    return {'tests': len(cases), 'name': 'AllTests',
            'testsuites': [{'name': suite, 'testsuite': entries} for suite, entries in suites.items()]}


def windows_spelling(path):
    """A path as MSBuild's logs spell it: upper case, with backslashes. The scratch checkout is a directory of the host,
    so off Windows its root is a POSIX path, which a Windows command written with forward slashes would turn into a
    `/` option - as clang-cl itself reads one - where Windows' rules read the same path rooted with a backslash."""
    return path.upper().replace('/', '\\')


class CaptureCase(ScratchCase):
    """A scratch checkout with a generated tree, its object directory's command logs and a runnable directory."""

    def make_checkout(self, root=None, compile_command='/c /O2 /arch:AVX2 /I..\\..\\src\\App\\include '
                                                       '/D NDEBUG /Fo"{root}\\obj\\App\\\\" {root}\\src\\App\\main.cpp'):
        root = root or self.path('checkout')
        tree = os.path.join(root, 'build', 'vs2026-clang')
        os.makedirs(os.path.join(tree, 'tests'))
        with open(os.path.join(tree, 'App.vcxproj'), 'w', encoding='utf-8') as handle:
            handle.write(VCXPROJ.format(name='App'))
        with open(os.path.join(tree, 'AfterNight.slnx'), 'w', encoding='utf-8') as handle:
            handle.write('<Solution>\n  <Project Path="App.vcxproj" />\n</Solution>\n')
        logs = os.path.join(root, 'obj', 'App', 'clang-cl', 'x64', 'Release', 'App.tlog')
        source = windows_spelling(os.path.join(root, 'src', 'App', 'main.cpp'))
        write_log(os.path.join(logs, 'clang-cl.command.1.tlog'),
                  [([source], compile_command.format(root=windows_spelling(root))),
                   ([windows_spelling(os.path.join(root, 'src', 'App', 'gone.cpp'))], '/c /O2 GONE.CPP')])
        write_log(os.path.join(logs, 'lld-link.command.1.tlog'),
                  [([windows_spelling(os.path.join(root, 'obj', 'App', 'MAIN.OBJ'))],
                    '/OUT:"%s\\BIN\\CLANG-CL\\RELEASE\\APP.EXE" AFTERNIGHTENGINE.LIB "%s\\OBJ\\APP\\MAIN.OBJ"'
                    % (windows_spelling(root), windows_spelling(root)))])
        binaries = os.path.join(root, 'bin', 'clang-cl', 'release')
        os.makedirs(binaries)
        for name, size in (('App.exe', 10), ('App.pdb', 20), ('Qt6Core.dll', 300)):
            with open(os.path.join(binaries, name), 'wb') as handle:
                handle.write(b'x' * size)
        return root

    def read_binary(self, path):
        return {'export': [], 'import': ['kernel32.dll'], 'subsystem': ['IMAGE_SUBSYSTEM_WINDOWS_CUI']}

    def capture(self, root, name, **options):
        output = self.path('captures', name)
        options.setdefault('read_binary', self.read_binary)
        parity.capture(os.path.join(root, 'build', 'vs2026-clang'), output, root, **options)
        return output

    def run_main(self, *arguments):
        stream = io.StringIO()
        return parity.main(list(arguments), stream=stream), stream.getvalue()


class CaptureTests(CaptureCase):
    def test_a_capture_holds_each_level_it_was_given(self):
        output = self.capture(self.make_checkout(), 'first')
        with open(os.path.join(output, 'manifest.json'), encoding='utf-8') as handle:
            manifest = json.load(handle)
        self.assertEqual(manifest['tree'], 'vs2026-clang')
        self.assertEqual(manifest['levels'], ['L1', 'L2', 'L3', 'L5'])

    def test_a_log_entry_for_a_source_the_project_no_longer_compiles_is_left_out(self):
        output = self.capture(self.make_checkout(), 'first')
        with open(os.path.join(output, 'l2.json'), encoding='utf-8') as handle:
            units = json.load(handle)['targets']['App']['compile']
        self.assertEqual(len(units), 1)
        self.assertTrue(units[0]['sources'][0].endswith('MAIN.CPP'))

    def test_the_listing_records_sizes_only_of_what_the_build_does_not_produce(self):
        output = self.capture(self.make_checkout(), 'first')
        with open(os.path.join(output, 'l5.json'), encoding='utf-8') as handle:
            files = json.load(handle)['files']
        self.assertEqual(files, {'App.exe': None, 'App.pdb': None, 'Qt6Core.dll': 300})

    def test_a_stale_tree_is_refused(self):
        root = self.make_checkout()
        definitions = os.path.join(root, 'build', 'premake', 'premake5.lua')
        os.makedirs(os.path.dirname(definitions))
        with open(definitions, 'w', encoding='utf-8') as handle:
            handle.write('-- newer than the tree\n')
        later = os.path.getmtime(os.path.join(root, 'build', 'vs2026-clang', 'App.vcxproj')) + 60
        os.utime(definitions, (later, later))
        with self.assertRaises(parity.CaptureError):
            self.capture(root, 'first')
        self.assertFalse(os.path.exists(self.path('captures', 'first')))


# A project makefile as Premake writes one: each configuration is named by its configuration and its platform.
MAKE_PROJECT = ('ifndef config\n'
                '  config=release_x64\n'
                'endif\n'
                'ifeq ($(config),release_x64)\n'
                'TARGETDIR = ../../bin/clang/release\n'
                'TARGET = $(TARGETDIR)/App\n'
                'OBJDIR = ../../obj/App/clang/x64/Release\n'
                'else ifeq ($(config),debug_x64)\n'
                'TARGETDIR = ../../bin/clang/debug\n'
                'TARGET = $(TARGETDIR)/App_d\n'
                'OBJDIR = ../../obj/App/clang/x64/Debug\n'
                'endif\n'
                '$(OBJDIR)/main.o: ../../src/App/main.cpp\n')

# What `make -n -B` prints for that project in its Release configuration.
MAKE_DRY_RUN = ('echo "main.cpp"\n'
                'clang++   -MD -MP -DNDEBUG -I../../src/App/include -m64 -O2 '
                '-o "../../obj/App/clang/x64/Release/main.o" -MF "../../obj/App/clang/x64/Release/main.d" '
                '-c "../../src/App/main.cpp"\n'
                'echo Linking App\n'
                'clang++ -o "../../bin/clang/release/App" ../../obj/App/clang/x64/Release/main.o -lAfterNightEngine\n'
                'objcopy --only-keep-debug "../../bin/clang/release/App" "../../bin/clang/release/App.debug"\n')


class MakeCaptureTests(CaptureCase):
    """A make tree's commands come from make's dry run, asked for the configuration as the makefiles name it."""

    def make_tree(self, project=MAKE_PROJECT):
        root = self.path('checkout')
        tree = os.path.join(root, 'build', 'make-linux')
        os.makedirs(tree)
        with open(os.path.join(tree, 'App.make'), 'w', encoding='utf-8') as handle:
            handle.write(project)
        with open(os.path.join(tree, 'Makefile'), 'w', encoding='utf-8') as handle:
            handle.write('App:\n')
        binaries = os.path.join(root, 'bin', 'clang', 'release')
        os.makedirs(binaries)
        with open(os.path.join(binaries, 'App'), 'wb') as handle:
            handle.write(b'x' * 10)
        return root

    def capture_make(self, root, dry_run=MAKE_DRY_RUN):
        asked = []

        def run_make(directory, makefile, config):
            asked.append(config)
            return dry_run if config == 'release_x64' else ':\n'

        output = self.path('captures', 'make')
        parity.capture(os.path.join(root, 'build', 'make-linux'), output, root, read_binary=None, run_make=run_make)
        return output, asked

    def test_make_is_asked_for_the_configuration_the_makefile_names(self):
        output, asked = self.capture_make(self.make_tree())
        self.assertEqual(asked, ['release_x64'])
        with open(os.path.join(output, 'l2.json'), encoding='utf-8') as handle:
            commands = json.load(handle)['targets']['App']
        self.assertEqual([unit['sources'] for unit in commands['compile']], [['../../src/App/main.cpp']])
        self.assertEqual(len(commands['link']), 1)

    def test_a_makefile_that_names_no_such_configuration_is_refused(self):
        project = MAKE_PROJECT.replace('release_x64', 'profile_x64')
        with self.assertRaisesRegex(parity.CaptureError, 'names no release configuration'):
            self.capture_make(self.make_tree(project))
        self.assertFalse(os.path.exists(self.path('captures', 'make')))

    def test_a_project_make_runs_no_command_for_is_refused(self):
        with self.assertRaisesRegex(parity.CaptureError, 'no command'):
            self.capture_make(self.make_tree(), dry_run='echo nothing to do\n')
        self.assertFalse(os.path.exists(self.path('captures', 'make')))


class CompareTests(CaptureCase):
    def test_a_capture_compared_with_itself_finds_nothing(self):
        output = self.capture(self.make_checkout(), 'first')
        code, text = self.run_main('compare', output, output)
        self.assertEqual(code, 0, text)
        self.assertIn('no difference', text)

    def test_two_checkouts_of_one_build_in_two_places_are_one_build(self):
        first = self.capture(self.make_checkout(self.path('one')), 'first')
        second = self.capture(self.make_checkout(self.path('two', 'deeper')), 'second')
        code, text = self.run_main('compare', first, second)
        self.assertEqual(code, 0, text)

    def test_a_difference_planted_in_a_copy_is_reported(self):
        first = self.capture(self.make_checkout(self.path('one')), 'first')
        planted = self.make_checkout(self.path('two'), compile_command='/c /O2 /I..\\..\\src\\App\\include '
                                                                       '/D NDEBUG /Fo"{root}\\obj\\App\\\\" '
                                                                       '{root}\\src\\App\\main.cpp')
        second = self.capture(planted, 'second')
        code, text = self.run_main('compare', first, second)
        self.assertEqual(code, 1, text)
        self.assertIn('L2\tApp\tsrc/app/main.cpp\toption only in the first: /arch:AVX2', text)
        self.assertIn('1 unexplained', text)

    def test_a_row_the_register_explains_is_reported_and_does_not_fail(self):
        first = self.capture(self.make_checkout(self.path('one')), 'first')
        second = self.capture(self.make_checkout(self.path('two'), compile_command='/c /O2 /I..\\..\\src\\App\\include '
                                                                                   '/D NDEBUG /Fo"{root}\\obj\\App\\\\" '
                                                                                   '{root}\\src\\App\\main.cpp'),
                              'second')
        register = self.write('register.txt', 'L2\tApp\t*\toption only in the first: /arch:AVX2\tthe new build '
                                              'states the floor once, for the whole target\n')
        code, text = self.run_main('compare', first, second, '--register', register)
        self.assertEqual(code, 0, text)
        self.assertIn('explained: the new build states the floor once', text)

    def test_results_are_compared_suite_by_suite(self):
        root = self.make_checkout()
        results = {}
        for name, cases in (('first', {'A.One': 'passed', 'A.Two': 'skipped', 'B.Three': 'passed'}),
                            ('second', {'A.One': 'passed', 'A.Two': 'passed'})):
            directory = self.path('results', name)
            os.makedirs(directory)
            with open(os.path.join(directory, 'Test_App.json'), 'w', encoding='utf-8') as handle:
                json.dump(gtest_report(cases), handle)
            results[name] = self.capture(root, name, results=directory)
        code, text = self.run_main('compare', results['first'], results['second'])
        self.assertEqual(code, 1, text)
        self.assertIn('L4\tTest_App\tcases\tonly in the first: B.Three', text)
        self.assertIn('L4\tTest_App\tskipped\tonly in the first: 1', text)
        self.assertIn('L4\tTest_App\tran\tonly in the first: 3', text)

    def test_a_level_only_one_capture_holds_is_named_and_not_compared(self):
        root = self.make_checkout()
        first = self.capture(root, 'first')
        second = self.capture(root, 'second', read_binary=None)
        code, text = self.run_main('compare', first, second)
        self.assertEqual(code, 0, text)
        self.assertIn('L3 is not in the second capture', text)

    def elf_reader(self, exports, weak=None):
        def read(path):
            facts = {'export': list(exports), 'needed': ['libc.so.6'], 'runpath': ['$ORIGIN'], 'debug link': ['none']}
            if weak is not None:
                facts['weak export'] = list(weak)
            return facts
        return read

    def test_a_weak_export_one_binary_holds_alone_is_a_row_of_its_own(self):
        root = self.make_checkout()
        first = self.capture(root, 'first', read_binary=self.elf_reader(['a'], weak=['w']))
        second = self.capture(root, 'second', read_binary=self.elf_reader(['a'], weak=[]))
        code, text = self.run_main('compare', first, second)
        self.assertEqual(code, 1, text)
        self.assertIn('\tweak export\tonly in the first: w', text)
        self.assertNotIn('\texport\t', text)

    def test_an_older_capture_that_read_weak_exports_as_exports_compares_by_every_export(self):
        """A capture taken before weak exports were read apart holds them among its exports; the other's are
        joined to its exports for the comparison, so the same binary compares the same."""
        root = self.make_checkout()
        older = self.capture(root, 'older', read_binary=self.elf_reader(['a', 'w']))
        newer = self.capture(root, 'newer', read_binary=self.elf_reader(['a'], weak=['w']))
        code, text = self.run_main('compare', older, newer)
        self.assertEqual(code, 0, text)
        code, text = self.run_main('compare', newer, older)
        self.assertEqual(code, 0, text)

    def test_timings_are_reported_and_never_fail(self):
        root = self.make_checkout()
        captures = []
        for name, seconds in (('first', 100.0), ('second', 150.0)):
            timings = self.write(name + '-timings.json', json.dumps({'cold build': seconds}))
            captures.append(self.capture(root, name, timings=timings))
        code, text = self.run_main('compare', *captures)
        self.assertEqual(code, 0, text)
        self.assertIn('L6\tcold build: 100 s, then 150 s (+50 %)', text)

    def test_compare_refuses_a_directory_that_is_no_capture(self):
        output = self.capture(self.make_checkout(), 'first')
        code, text = self.run_main('compare', output, self.root)
        self.assertEqual(code, 2)
        self.assertIn('not a capture', text)


class CMakeSpellingTests(unittest.TestCase):
    """What a CMake tree's commands carry that is not a difference: the compiler's path at their head, the end of the
    options, `-` where MSBuild writes `/`, the dependency files Ninja reads, and a program database named for a
    compile that writes none."""

    BUILD = ROOT + '\\build\\cmake\\clang-cl-release'

    def test_a_cmake_compile_of_clang_cl_reads_as_msbuild_s(self):
        msbuild = ('/c /I..\\..\\SRC\\A\\INCLUDE /Z7 /nologo /W3 /WX /O2 /D WIN64 /D A_EXPORTS /D NDEBUG /GF /EHsc /MD '
                   '/std:c++20 /Fo"E:\\AFTERNIGHT\\OBJ\\A\\CLANG-CL\\X64\\RELEASE\\\\" /TP '
                   '/clang:-ffp-contract=off -Wno-overriding-option  E:\\AFTERNIGHT\\SRC\\A\\A.CPP')
        cmake = ('C:\\PROGRA~1\\MICROS~1\\18\\COMMUN~1\\VC\\Tools\\Llvm\\x64\\bin\\clang-cl.exe  /nologo -TP '
                 '-DA_EXPORTS -DNDEBUG -DWIN64 -IE:\\afternight\\src\\A\\include -std:c++20 -MD -Z7 /W3 /O2 /GF /EHsc '
                 '/clang:-ffp-contract=off -Wno-overriding-option -WX -clang:-MD '
                 '-clang:-MTsrc\\A\\CMakeFiles\\A.dir\\a.cpp.obj -clang:-MFsrc\\A\\CMakeFiles\\A.dir\\a.cpp.obj.d '
                 '/Fosrc\\A\\CMakeFiles\\A.dir\\a.cpp.obj /Fdsrc\\A\\CMakeFiles\\A.dir\\ -c -- E:\\afternight\\src\\A\\a.cpp')
        self.assertEqual(compile_rows(msbuild, cmake, second_directory=self.BUILD), [])

    def test_the_microsoft_compiler_s_dependency_listing_is_bookkeeping(self):
        self.assertEqual(compile_rows('/c /O2', 'cl.exe /O2 /showIncludes -c -- E:\\afternight\\src\\A\\a.cpp',
                                      second_directory=self.BUILD), [])

    def test_an_option_spelled_with_a_dash_is_still_compared(self):
        rows = compile_rows('/c /O2 /GS', '-c -O1 -GS')
        self.assertEqual(sorted(rows), ['option only in the first: /O2', 'option only in the second: /O1'])

    def test_a_program_database_beside_a_shared_one_is_compared(self):
        """Under /Zi the compile writes the program database /Fd names, so whether it names one is a difference."""
        rows = compile_rows('/c /Zi /FdE:\\X\\vc.pdb', '/c /Zi')
        self.assertEqual(rows, ['option only in the first: /Fd<path>'])

    def test_a_gnu_dependency_file_is_bookkeeping(self):
        directory = GNU_ROOT + '/build/cmake/linux-release'
        self.assertEqual(compile_rows('clang++ -MD -MP -O3 -MF ../../obj/a.d -o ../../obj/a.o -c ../../src/A/a.cpp',
                                      '/usr/bin/clang++ -O3 -MD -MT CMakeFiles/A.dir/a.cpp.o -MF CMakeFiles/A.dir/a.cpp.o.d '
                                      '-o CMakeFiles/A.dir/a.cpp.o -c /work/afternight/src/A/a.cpp',
                                      style='gnu', first_directory=GNU_ROOT + '/build/make-linux',
                                      second_directory=directory, source='/work/afternight/src/A/a.cpp',
                                      root=GNU_ROOT), [])

    def test_a_unit_compiled_through_cmake_s_wrapper_of_the_precompiled_header_reads_as_msbuild_s(self):
        """MSBuild uses and forces the target's header; CMake a wrapper of its own that includes it alone."""
        wrapper = 'E:/afternight/build/cmake/clang-cl-release/src/A/CMakeFiles/A.dir/cmake_pch.hxx'
        msbuild = ('/c /O2 /Yu"stdafx.hpp" /Fp"E:\\AFTERNIGHT\\OBJ\\A\\CLANG-CL\\X64\\RELEASE\\A.PCH" /FISTDAFX.HPP '
                   'E:\\AFTERNIGHT\\SRC\\A\\A.CPP')
        cmake = ('clang-cl.exe /O2 /Yu%s /FpE:/afternight/build/cmake/clang-cl-release/src/A/CMakeFiles/A.dir/.//'
                 'cmake_pch.cxx.pch /FI%s -c -- E:\\afternight\\src\\A\\a.cpp' % (wrapper, wrapper))
        self.assertEqual(compile_rows(msbuild, cmake, second_directory=self.BUILD), [])

    def test_a_unit_compiled_through_cmake_s_gnu_precompiled_header_reads_as_premake_s(self):
        """Premake's make file forces a placeholder of the target's header from the object directory, its `.gch`
        beside it; CMake loads its precompiled header and forces its wrapper, asking to be warned when it cannot be
        used. Both compile the unit through the target's precompiled header."""
        cmake_dir = GNU_ROOT + '/build/cmake/linux-release/src/A/CMakeFiles/A.dir'
        premake = ('clang++ -MD -MP -DNDEBUG -O3 -include ../../obj/A/clang/x64/Release/stdafx.hpp '
                   '-o "../../obj/A/clang/x64/Release/a.o" -MF "../../obj/A/clang/x64/Release/a.d" -c '
                   '"../../src/A/a.cpp"')
        cmake = ('/usr/bin/clang++ -DNDEBUG -O3 -Winvalid-pch -Xclang -include-pch -Xclang %s/cmake_pch.hxx.pch '
                 '-Xclang -include -Xclang %s/cmake_pch.hxx -MD -MT src/A/CMakeFiles/A.dir/a.cpp.o '
                 '-MF src/A/CMakeFiles/A.dir/a.cpp.o.d -o src/A/CMakeFiles/A.dir/a.cpp.o -c %s/src/A/a.cpp'
                 % (cmake_dir, cmake_dir, GNU_ROOT))
        self.assertEqual(compile_rows(premake, cmake, style='gnu', first_directory=GNU_ROOT + '/build/make-linux',
                                      second_directory=GNU_ROOT + '/build/cmake/linux-release',
                                      source=GNU_ROOT + '/src/A/a.cpp', root=GNU_ROOT), [])

    def test_the_gnu_wrapper_a_precompiled_header_is_built_from_is_read_from_the_root(self):
        """CMake builds a target's precompiled header from its wrapper, which it hands the compiler's own `-include`
        (`-Xclang -include -Xclang <wrapper>`) by its whole path: two checkouts build it from the same file of each."""
        def facts(root):
            wrapper = root + '/build/cmake/linux-release/src/A/CMakeFiles/A.dir/cmake_pch.hxx'
            command = ('/usr/bin/clang++ -O3 -Winvalid-pch -fpch-instantiate-templates -Xclang -emit-pch -Xclang '
                       '-include -Xclang %s -x c++-header -o src/A/CMakeFiles/A.dir/cmake_pch.hxx.pch -c %s.cxx'
                       % (wrapper, wrapper))
            return parity.normalize_compile(command, 'gnu', root + '/build/cmake/linux-release', root, wrapper + '.cxx')
        self.assertEqual(parity.fact_rows(facts(GNU_ROOT), facts('/work/an-scratch')), [])

    def test_a_gnu_unit_compiled_without_the_precompiled_header_is_a_difference(self):
        rows = compile_rows('clang++ -O3 -include ../../obj/A/clang/x64/Release/stdafx.hpp -c ../../src/A/a.cpp',
                            '/usr/bin/clang++ -O3 -c /work/afternight/src/A/a.cpp', style='gnu',
                            first_directory=GNU_ROOT + '/build/make-linux',
                            second_directory=GNU_ROOT + '/build/cmake/linux-release',
                            source=GNU_ROOT + '/src/A/a.cpp', root=GNU_ROOT)
        self.assertEqual(rows, ['forced include only in the first: <precompiled header>'])

    def test_a_header_forced_from_the_sources_is_not_a_precompiled_header(self):
        facts = parity.normalize_compile('clang++ -O3 -Winvalid-pch -include ../../src/A/Config.hpp -c '
                                         '../../src/A/a.cpp', 'gnu', GNU_ROOT + '/build/make-linux', GNU_ROOT,
                                         '../../src/A/a.cpp')
        self.assertEqual(facts['forced include'], ['src/A/Config.hpp'])
        self.assertIn('-Winvalid-pch', facts['option'])

    def test_a_unit_compiled_without_the_precompiled_header_is_a_difference(self):
        rows = compile_rows('/c /O2 /Yu"stdafx.hpp" /FpE:\\X\\A.PCH /FISTDAFX.HPP', 'clang-cl.exe /O2 -c',
                            second_directory=self.BUILD)
        self.assertEqual(sorted(rows), ['forced include only in the first: <precompiled header>',
                                        'option only in the first: /Fp<path>',
                                        'option only in the first: /Yu<precompiled header>'])

    def test_a_cmake_link_reads_as_msbuild_s(self):
        msbuild = ('/OUT:"E:\\AFTERNIGHT\\BIN\\CLANG-CL\\RELEASE\\A.DLL" /IMPLIB:"..\\..\\LIB\\CLANG-CL\\A.LIB" '
                   '/PDB:"E:\\AFTERNIGHT\\BIN\\CLANG-CL\\RELEASE\\A.PDB" /DLL /DEBUG:FULL /OPT:REF B.LIB KERNEL32.LIB '
                   '"E:\\AFTERNIGHT\\OBJ\\A\\CLANG-CL\\X64\\RELEASE\\A.OBJ"')
        cmake = ('C:\\PROGRA~1\\MICROS~1\\18\\COMMUN~1\\VC\\Tools\\Llvm\\x64\\bin\\lld-link.exe '
                 'src\\A\\CMakeFiles\\A.dir\\src\\a.cpp.obj /out:E:\\afternight\\bin\\clang-cl-cmake\\release\\A.dll '
                 '/implib:lib\\A.lib /pdb:E:\\afternight\\bin\\clang-cl-cmake\\release\\A.pdb /dll /OPT:REF '
                 '/DEBUG:FULL E:\\afternight\\vcpkg\\installed\\x64-windows\\lib\\b.lib kernel32.lib')
        self.assertEqual(link_rows(msbuild, cmake, second_directory=self.BUILD), [])


class UnwrapTests(unittest.TestCase):
    """CMake runs a Windows link inside `cmd /C` and its own `cmake -E vs_link_*`, and a Linux link between `:` and its
    post-build steps; what is compared is the linker's own command."""

    def test_a_windows_link_is_taken_out_of_cmd_and_cmake_s_wrapper(self):
        command = ('C:\\WINDOWS\\system32\\cmd.exe /C "cd . && "C:\\Program Files\\CMake\\bin\\cmake.exe" '
                   '-E vs_link_dll --msvc-ver=1951 --intdir=src\\A\\CMakeFiles\\A.dir --rc=rc.exe --mt=llvm-mt.exe '
                   '--manifests  -- C:\\LLVM\\bin\\lld-link.exe /nologo a.cpp.obj /out:A.dll /dll && cd ."')
        self.assertEqual(parity.unwrap_cmake_command(command, 'msvc'),
                         'C:\\LLVM\\bin\\lld-link.exe /nologo a.cpp.obj /out:A.dll /dll')

    def test_a_windows_archive_is_taken_out_of_cmd(self):
        command = 'C:\\WINDOWS\\system32\\cmd.exe /C "cd . && C:\\LLVM\\bin\\llvm-lib.exe /nologo /out:lib\\A.lib a.obj && cd ."'
        self.assertEqual(parity.unwrap_cmake_command(command, 'msvc'),
                         'C:\\LLVM\\bin\\llvm-lib.exe /nologo /out:lib\\A.lib a.obj')

    def test_a_linux_link_is_taken_from_between_its_steps(self):
        command = (': && /usr/bin/clang++ -fPIC -shared -o libA.so a.cpp.o -lz && cd /b/src/A && '
                   '/usr/bin/objcopy --only-keep-debug libA.so libA.so.debug && :')
        self.assertEqual(parity.unwrap_cmake_command(command, 'gnu'),
                         '/usr/bin/clang++ -fPIC -shared -o libA.so a.cpp.o -lz')

    def test_a_plain_command_is_itself(self):
        self.assertEqual(parity.unwrap_cmake_command('C:\\LLVM\\bin\\clang-cl.exe /c a.cpp', 'msvc'),
                         'C:\\LLVM\\bin\\clang-cl.exe /c a.cpp')


def cmake_unit(build, root, target, source):
    """One entry of compile_commands.json as CMake writes one for clang-cl. The command spells the scratch checkout's
    root as a Windows command does, so that off Windows the source after `--` is not read as a `/` option."""
    relative = 'src\\%s\\CMakeFiles\\%s.dir\\src\\%s.obj' % (target, target, source)
    spelled = windows_spelling(root)
    return {'directory': build.replace('\\', '/'),
            'command': ('C:\\LLVM\\bin\\clang-cl.exe  -DNDEBUG -I%s\\src\\%s\\include /O2 /arch:AVX2 '
                        '-clang:-MD /Fo%s -c -- %s\\src\\%s\\%s' % (spelled, target, relative, spelled, target,
                                                                    source)),
            'file': ('%s\\src\\%s\\%s' % (root, target, source)).replace('\\', '/'),
            'output': ('%s\\%s' % (build, relative)).replace('\\', '/')}


class CMakeCaptureCase(CaptureCase):
    """A scratch checkout holding a configured and built CMake tree: its cache, its compile database, what Ninja says
    of every edge, and a runnable directory."""

    def make_cmake_tree(self, root=None, targets=(('App', 'exe', ('main.cpp',)),)):
        root = root or self.path('checkout')
        build = os.path.join(root, 'build', 'cmake', 'clang-cl-release')
        binaries = os.path.join(root, 'bin', 'clang-cl-cmake', 'release')
        os.makedirs(build, exist_ok=True)
        os.makedirs(binaries, exist_ok=True)
        with open(os.path.join(build, 'CMakeCache.txt'), 'w', encoding='utf-8') as handle:
            handle.write('# This is the CMakeCache file.\n'
                         'CMAKE_BUILD_TYPE:STRING=Release\n'
                         'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n'
                         'CMAKE_MAKE_PROGRAM:FILEPATH=C:/Ninja/ninja.exe\n'
                         'AN_TOOLCHAIN:INTERNAL=clang-cl\n'
                         'AN_RUNNABLE_DIRECTORY:INTERNAL=%s\n' % (root.replace('\\', '/'), binaries.replace('\\', '/')))
        units = []
        edges = [{'directory': build, 'command': 'C:\\WINDOWS\\system32\\cmd.exe /C "cd /D %s && cmake.exe -E echo '
                  'No interactive CMake dialog available."' % build, 'file': 'CMakeFiles/edit_cache.util',
                  'output': 'edit_cache'}]
        for target, kind, sources in targets:
            objects = []
            for source in sources:
                unit = cmake_unit(build, root, target, source)
                units.append(unit)
                edges.append(dict(unit))
                objects.append('src\\%s\\CMakeFiles\\%s.dir\\src\\%s.obj' % (target, target, source))
            binary = os.path.join(binaries, '%s.%s' % (target, kind))
            wrapper = 'vs_link_exe' if kind == 'exe' else 'vs_link_dll'
            edges.append({'directory': build,
                          'command': ('C:\\WINDOWS\\system32\\cmd.exe /C "cd . && C:\\CMake\\bin\\cmake.exe -E %s '
                                      '--intdir=src\\%s\\CMakeFiles\\%s.dir --manifests  -- C:\\LLVM\\bin\\lld-link.exe '
                                      '%s /out:%s AfterNightEngine.lib && cd ."'
                                      % (wrapper, target, target, ' '.join(objects), binary)),
                          'file': objects[0], 'output': binary.replace('\\', '/')})
            for name, size in ((os.path.basename(binary), 10), (target + '.pdb', 20)):
                with open(os.path.join(binaries, name), 'wb') as handle:
                    handle.write(b'x' * size)
        with open(os.path.join(binaries, 'Qt6Core.dll'), 'wb') as handle:
            handle.write(b'x' * 300)
        with open(os.path.join(build, 'compile_commands.json'), 'w', encoding='utf-8') as handle:
            json.dump(units, handle)
        self.ninja_edges = edges
        return root

    def run_ninja(self, ninja, build):
        self.ninja_asked = (ninja, build)
        return json.dumps(self.ninja_edges)

    def capture_cmake(self, root, name, **options):
        output = self.path('captures', name)
        options.setdefault('read_binary', self.read_binary)
        options.setdefault('run_ninja', self.run_ninja)
        parity.capture_cmake(os.path.join(root, 'build', 'cmake', 'clang-cl-release'), output, root, **options)
        return output


class CMakeCaptureTests(CMakeCaptureCase):
    def test_a_cmake_tree_is_captured_by_target_without_a_graph_level(self):
        output = self.capture_cmake(self.make_cmake_tree(), 'cmake')
        with open(os.path.join(output, 'manifest.json'), encoding='utf-8') as handle:
            manifest = json.load(handle)
        self.assertEqual((manifest['kind'], manifest['tree'], manifest['config']),
                         ('cmake', 'build/cmake/clang-cl-release', 'release'))
        self.assertEqual(manifest['levels'], ['L2', 'L3', 'L5'])
        with open(os.path.join(output, 'l2.json'), encoding='utf-8') as handle:
            l2 = json.load(handle)
        self.assertEqual(l2['style'], 'msvc')
        app = l2['targets']['App']
        self.assertEqual(app['directory'], 'build/cmake/clang-cl-release')
        self.assertEqual(len(app['compile']), 1)
        self.assertTrue(app['compile'][0]['sources'][0].endswith('src/App/main.cpp'))
        self.assertEqual(len(app['link']), 1)
        self.assertTrue(app['link'][0]['command'].startswith('C:\\LLVM\\bin\\lld-link.exe '), app['link'][0])
        self.assertEqual(self.ninja_asked[0], 'C:/Ninja/ninja.exe')

    def test_the_binaries_and_the_listing_are_the_runnable_tree_s(self):
        output = self.capture_cmake(self.make_cmake_tree(targets=(('App', 'exe', ('main.cpp',)),
                                                                  ('Lib', 'dll', ('lib.cpp', 'more.cpp')))), 'cmake')
        with open(os.path.join(output, 'l3.json'), encoding='utf-8') as handle:
            l3 = json.load(handle)
        self.assertEqual(sorted(l3['binaries']), ['App.exe', 'Lib.dll'])
        self.assertEqual(l3['owners'], {'App.exe': 'App', 'Lib.dll': 'Lib'})
        with open(os.path.join(output, 'l5.json'), encoding='utf-8') as handle:
            files = json.load(handle)['files']
        self.assertEqual(files, {'App.exe': None, 'App.pdb': None, 'Lib.dll': None, 'Lib.pdb': None,
                                 'Qt6Core.dll': 300})

    def test_a_tree_never_configured_is_refused(self):
        root = self.path('checkout')
        os.makedirs(os.path.join(root, 'build', 'cmake', 'clang-cl-release'))
        with self.assertRaisesRegex(parity.CaptureError, 'configure'):
            self.capture_cmake(root, 'cmake')
        self.assertFalse(os.path.exists(self.path('captures', 'cmake')))

    def test_a_tree_without_a_compile_database_is_refused(self):
        root = self.make_cmake_tree()
        os.remove(os.path.join(root, 'build', 'cmake', 'clang-cl-release', 'compile_commands.json'))
        with self.assertRaisesRegex(parity.CaptureError, 'compile_commands.json'):
            self.capture_cmake(root, 'cmake')

    def test_a_tree_not_built_is_refused(self):
        root = self.make_cmake_tree()
        shutil.rmtree(os.path.join(root, 'bin', 'clang-cl-cmake'))
        with self.assertRaisesRegex(parity.CaptureError, 'build'):
            self.capture_cmake(root, 'cmake')

    def test_main_captures_a_cmake_tree(self):
        root = self.make_cmake_tree()
        code, text = self.run_main('capture', '--cmake', os.path.join(root, 'build', 'cmake', 'clang-cl-release'),
                                   '--output', self.path('captures', 'main'), '--repo-root', root, '--no-binaries')
        self.assertEqual(code, 1, text)
        self.assertIn('ninja', text)


class GeneratedUnitTests(unittest.TestCase):
    """A unit a build writes itself - the resource compiler's - is in each build's own directories, Premake's object
    tree or a CMake tree, so it is one unit by its file name; a unit of the repository keeps its path."""

    def units(self, kind, tree, directory, source):
        manifest = {'repo_root': ROOT, 'tree': tree, 'kind': kind}
        data = {'style': 'msvc', 'targets': {'App': {'directory': directory, 'compile': [
            {'sources': [source], 'command': '/c /O2 /D NDEBUG %s' % source}]}}}
        return parity._command_units(manifest, data)

    def test_a_generated_unit_is_one_unit_in_both_builds(self):
        premake = self.units('premake', 'vs2026-clang', 'build/vs2026-clang',
                             'E:\\AFTERNIGHT\\OBJ\\APP\\CLANG-CL\\QRC_APP.CPP')
        cmake = self.units('cmake', 'build/cmake/clang-cl-release', 'build/cmake/clang-cl-release',
                           'E:/afternight/build/cmake/clang-cl-release/src/App/qrc_App.cpp')
        self.assertEqual(list(premake['App']), ['generated/qrc_app.cpp'])
        self.assertEqual(list(cmake['App']), ['generated/qrc_app.cpp'])
        self.assertEqual(parity._command_rows(premake, cmake), [])

    def test_a_unit_of_the_repository_keeps_its_path(self):
        cmake = self.units('cmake', 'build/cmake/clang-cl-release', 'build/cmake/clang-cl-release',
                           'E:/afternight/src/App/qrc_App.cpp')
        self.assertEqual(list(cmake['App']), ['src/app/qrc_app.cpp'])


class SubfolderBinaryTests(CaptureCase):
    def test_a_binary_in_a_folder_of_the_runnable_tree_is_read(self):
        root = self.make_checkout()
        tree = os.path.join(root, 'build', 'vs2026-clang')
        plugin = VCXPROJ.format(name='Plugin').replace('release\\</OutDir>', 'release\\styles\\</OutDir>')
        with open(os.path.join(tree, 'Plugin.vcxproj'), 'w', encoding='utf-8') as handle:
            handle.write(plugin.replace('<TargetExt>.exe', '<TargetExt>.dll'))
        with open(os.path.join(tree, 'AfterNight.slnx'), 'w', encoding='utf-8') as handle:
            handle.write('<Solution>\n  <Project Path="App.vcxproj" />\n  <Project Path="Plugin.vcxproj" />\n'
                         '</Solution>\n')
        styles = os.path.join(root, 'bin', 'clang-cl', 'release', 'styles')
        os.makedirs(styles)
        with open(os.path.join(styles, 'Plugin.dll'), 'wb') as handle:
            handle.write(b'x' * 10)
        output = self.capture(root, 'first')
        with open(os.path.join(output, 'l3.json'), encoding='utf-8') as handle:
            binaries = json.load(handle)['binaries']
        self.assertEqual(sorted(binaries), ['App.exe', 'styles/Plugin.dll'])


class CMakeCompareTests(CMakeCaptureCase):
    """A CMake capture against a Premake one, while the CMake build makes some of the targets."""

    def test_the_same_commands_from_both_builds_are_one_build(self):
        premake = self.capture(self.make_checkout(self.path('one')), 'premake')
        cmake = self.capture_cmake(self.make_cmake_tree(self.path('two')), 'cmake')
        code, text = self.run_main('compare', premake, cmake, '--target', 'App')
        self.assertEqual(code, 0, text)
        self.assertIn('L1 is not in the second capture', text)
        self.assertIn('L5 is not compared when targets are named', text)

    def test_naming_a_target_leaves_out_the_others(self):
        premake = self.capture(self.make_checkout(self.path('one')), 'premake')
        cmake = self.capture_cmake(self.make_cmake_tree(self.path('two'), targets=(
            ('App', 'exe', ('main.cpp',)), ('Lib', 'dll', ('lib.cpp',)))), 'cmake')
        code, text = self.run_main('compare', premake, cmake)
        self.assertEqual(code, 1, text)
        self.assertIn('L2\tLib\tcommands\tonly in the second', text)
        self.assertIn('L3\tLib.dll\tbinary\tonly in the second', text)
        code, text = self.run_main('compare', premake, cmake, '--target', 'App')
        self.assertEqual(code, 0, text)
        self.assertNotIn('Lib', text)

    def test_a_target_named_that_neither_capture_holds_is_refused(self):
        premake = self.capture(self.make_checkout(self.path('one')), 'premake')
        cmake = self.capture_cmake(self.make_cmake_tree(self.path('two')), 'cmake')
        code, text = self.run_main('compare', premake, cmake, '--target', 'Nothing')
        self.assertEqual(code, 2, text)
        self.assertIn('Nothing', text)


if __name__ == '__main__':
    unittest.main(verbosity=2)
