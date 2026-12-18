# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for format_changed.

Run with:
    python build/scripts/tools/format_changed_test.py

Each case makes a scratch git repository with a base commit and a change on top of it, and formats with a stand-in that
collapses runs of spaces and writes CRLF, as the repository's .clang-format does, so no clang-format is needed. The last
case runs the clang-format the tool finds over the repository's own .clang-format, and is skipped when there is none.
"""

from __future__ import annotations

import io
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import format_changed  # noqa: E402

FORMATTED = b'int main() {\r\n    return 0;\r\n}\r\n'
UNFORMATTED = b'int  main() {\r\n    return  0;\r\n}\r\n'


def stand_in(root):
    """Formats a file of the scratch repository: runs of spaces after a word collapse into one, lines end in CRLF."""
    def run(path):
        data = (root / path).read_bytes().replace(b'\r\n', b'\n')
        if b'#error' in data:
            return 1, b'', 'error: the stand-in refuses this file'
        formatted = re.sub(rb'(?<=\S)  +', b' ', data)
        return 0, formatted.replace(b'\n', b'\r\n'), ''
    return run


class ScratchRepository(unittest.TestCase):
    def setUp(self):
        self.root = pathlib.Path(tempfile.mkdtemp(prefix='an-format-test-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        self.git('init', '-q')
        self.git('config', 'user.name', 'Test')
        self.git('config', 'user.email', 'test@example.invalid')
        self.git('config', 'core.autocrlf', 'false')
        self.environment = dict(os.environ)
        os.environ.pop('CLANG_FORMAT_BASE', None)
        self.addCleanup(self.restore_environment)

    def restore_environment(self):
        os.environ.clear()
        os.environ.update(self.environment)

    def git(self, *arguments):
        subprocess.run(['git', '-C', str(self.root)] + list(arguments), check=True, capture_output=True)

    def write(self, relative, data):
        path = self.root / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    def commit(self, message='base'):
        self.git('add', '-A')
        self.git('commit', '-q', '-m', message)
        completed = subprocess.run(['git', '-C', str(self.root), 'rev-parse', 'HEAD'], check=True,
                                   capture_output=True, text=True)
        return completed.stdout.strip()

    def run_tool(self, *arguments, formatter=None):
        stream = io.StringIO()
        code = format_changed.main(list(arguments), repo_root=self.root,
                                   run_formatter=formatter or stand_in(self.root), stream=stream)
        return code, stream.getvalue()

    def reported(self, output):
        return sorted(line.split(' ', 1)[0] for line in output.splitlines() if line.endswith(' is not formatted'))


class WholeFileTests(ScratchRepository):
    def test_a_changed_file_is_checked_whole_not_only_its_changed_lines(self):
        """Continuous integration checks whole files: a line nobody touched fails the change that touches its file."""
        self.write('src/a.cpp', b'int  old() {}\r\nint b() {}\r\n')
        base = self.commit()
        self.write('src/a.cpp', b'int  old() {}\r\nint changed() {}\r\n')
        code, output = self.run_tool('--check', base)
        self.assertEqual(code, 1, output)
        self.assertEqual(self.reported(output), ['src/a.cpp'])

    def test_apply_formats_the_whole_file(self):
        self.write('src/a.cpp', FORMATTED)
        base = self.commit()
        self.write('src/a.cpp', UNFORMATTED)
        code, output = self.run_tool('--apply', base)
        self.assertEqual(code, 0, output)
        self.assertEqual((self.root / 'src/a.cpp').read_bytes(), FORMATTED)
        self.assertEqual(self.run_tool('--check', base)[0], 0)

    def test_check_is_the_default_and_writes_nothing(self):
        self.write('src/a.cpp', FORMATTED)
        base = self.commit()
        self.write('src/a.cpp', UNFORMATTED)
        code, output = self.run_tool(base)
        self.assertEqual(code, 1, output)
        self.assertEqual((self.root / 'src/a.cpp').read_bytes(), UNFORMATTED)

    def test_a_file_clang_format_fails_on_fails_the_check(self):
        self.write('src/a.cpp', FORMATTED)
        base = self.commit()
        self.write('src/a.cpp', b'#error broken\r\n')
        code, output = self.run_tool('--check', base)
        self.assertEqual(code, 1, output)
        self.assertIn('src/a.cpp clang-format failed: error: the stand-in refuses this file', output)


class LineEndingTests(ScratchRepository):
    def test_a_crlf_file_is_written_back_with_crlf(self):
        self.write('src/a.cpp', FORMATTED)
        base = self.commit()
        self.write('src/a.cpp', UNFORMATTED)
        self.run_tool('--apply', base)
        data = (self.root / 'src/a.cpp').read_bytes()
        self.assertEqual(data.count(b'\r\n'), data.count(b'\n'))
        self.assertEqual(data, FORMATTED)

    def test_an_lf_file_is_written_back_with_lf(self):
        self.write('src/a.cpp', FORMATTED.replace(b'\r\n', b'\n'))
        base = self.commit()
        self.write('src/a.cpp', UNFORMATTED.replace(b'\r\n', b'\n'))
        self.run_tool('--apply', base)
        data = (self.root / 'src/a.cpp').read_bytes()
        self.assertNotIn(b'\r', data)
        self.assertEqual(data, FORMATTED.replace(b'\r\n', b'\n'))

    def test_line_endings_alone_are_no_difference(self):
        """A checkout writes the repository's sources with CRLF, as .clang-format does, so the endings of the working
        copy are not what the hosted check reads."""
        self.write('src/a.cpp', b'int a() {}\r\n')
        base = self.commit()
        self.write('src/a.cpp', FORMATTED.replace(b'\r\n', b'\n'))
        code, output = self.run_tool('--check', base)
        self.assertEqual(code, 0, output)
        code, _output = self.run_tool('--apply', base)
        self.assertEqual((self.root / 'src/a.cpp').read_bytes(), FORMATTED.replace(b'\r\n', b'\n'))


class ChangeTests(ScratchRepository):
    def test_the_diff_filter_counts_added_copied_modified_and_renamed_sources_under_src(self):
        for name in ('modified.cpp', 'deleted.cpp', 'renamed.cpp', 'untouched.h'):
            self.write('src/' + name, UNFORMATTED if name == 'untouched.h' else FORMATTED)
        self.write('tools/outside.cpp', FORMATTED)
        self.write('src/notes.txt', b'plain\r\n')
        base = self.commit()
        self.write('src/modified.cpp', UNFORMATTED)
        (self.root / 'src/deleted.cpp').unlink()
        self.git('mv', 'src/renamed.cpp', 'src/moved.cpp')
        self.write('src/moved.cpp', UNFORMATTED)
        self.write('src/added.hpp', UNFORMATTED)
        self.git('add', 'src/added.hpp')
        self.write('tools/outside.cpp', UNFORMATTED)
        self.write('src/notes.txt', b'plain  text\r\n')
        code, output = self.run_tool('--check', base)
        self.assertEqual(code, 1, output)
        self.assertEqual(self.reported(output), ['src/added.hpp', 'src/modified.cpp', 'src/moved.cpp'])

    def test_a_committed_change_on_top_of_the_base_is_read_with_the_uncommitted_one(self):
        self.write('src/a.cpp', FORMATTED)
        self.write('src/b.cpp', FORMATTED)
        base = self.commit()
        self.write('src/a.cpp', UNFORMATTED)
        self.commit('a change')
        self.write('src/b.cpp', UNFORMATTED)
        code, output = self.run_tool('--check', base)
        self.assertEqual(self.reported(output), ['src/a.cpp', 'src/b.cpp'])

    def test_an_untracked_source_is_checked_and_an_ignored_one_is_not(self):
        self.write('.gitignore', b'generated/\r\n')
        self.write('src/a.cpp', FORMATTED)
        base = self.commit()
        self.write('src/new.cpp', UNFORMATTED)
        self.write('src/generated/made.cpp', UNFORMATTED)
        code, output = self.run_tool('--check', base)
        self.assertEqual(code, 1, output)
        self.assertEqual(self.reported(output), ['src/new.cpp'])

    def test_no_changed_source_passes(self):
        self.write('src/a.cpp', UNFORMATTED)
        base = self.commit()
        code, output = self.run_tool('--check', base)
        self.assertEqual(code, 0, output)
        self.assertIn('No changed C or C++ file under src', output)


class BaseTests(ScratchRepository):
    def test_an_unresolvable_base_is_refused(self):
        self.write('src/a.cpp', FORMATTED)
        self.commit()
        code, output = self.run_tool('--check', 'no-such-ref')
        self.assertEqual(code, 2)
        self.assertIn('the base no-such-ref cannot be resolved', output)

    def test_the_base_defaults_to_the_environment_then_the_previous_commit(self):
        self.write('src/a.cpp', FORMATTED)
        first = self.commit()
        self.write('src/a.cpp', UNFORMATTED)
        self.commit('second')
        code, output = self.run_tool('--check')
        self.assertIn('against HEAD~1', output)
        os.environ['CLANG_FORMAT_BASE'] = first
        code, output = self.run_tool('--check')
        self.assertIn('against %s' % first, output)
        self.assertEqual(code, 1)


class RealFormatterTests(unittest.TestCase):
    def test_the_repositorys_clang_format_reads_the_root_configuration(self):
        try:
            formatter = format_changed.find_formatter(format_changed.REPO_ROOT)
        except format_changed.Refused:
            self.skipTest('no clang-format')
        root = pathlib.Path(tempfile.mkdtemp(prefix='an-format-real-'))
        self.addCleanup(shutil.rmtree, root, True)
        shutil.copy(format_changed.REPO_ROOT / '.clang-format', root / '.clang-format')
        (root / 'src').mkdir()
        (root / 'src' / 'a.cpp').write_bytes(b'int   main( ) { return 0; }\n')
        code, output, _error = format_changed.clang_format(formatter, root)('src/a.cpp')
        self.assertEqual(code, 0)
        self.assertEqual(output, b'int main()\r\n{\r\n    return 0;\r\n}\r\n')


if __name__ == '__main__':
    unittest.main()
