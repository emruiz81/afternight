# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for check_signoff.

Run with:
    python build/scripts/tools/check_signoff_test.py

The cases make commits in a temporary repository of their own, by authors the cases name.
"""

from __future__ import annotations

import contextlib
import io
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import check_signoff as signoff  # noqa: E402

ADA = ('Ada Example', 'ada@example.org')
BEN = ('Ben Example', 'ben@example.org')


def line(person):
    return 'Signed-off-by: %s <%s>' % person


class SignoffCase(unittest.TestCase):
    def setUp(self):
        self.root = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.root, True)
        self.git('init', '-q', '-b', 'main')
        self.git('config', 'commit.gpgsign', 'false')
        self.base = self.commit(ADA, 'The start\n\n' + line(ADA))

    def git(self, *arguments, person=ADA):
        environment = dict(os.environ, GIT_AUTHOR_NAME=person[0], GIT_AUTHOR_EMAIL=person[1],
                           GIT_COMMITTER_NAME=person[0], GIT_COMMITTER_EMAIL=person[1])
        return subprocess.run(['git', '-C', self.root] + list(arguments), check=True, capture_output=True, text=True,
                              env=environment).stdout.strip()

    def commit(self, person, message):
        self.git('commit', '-q', '--allow-empty', '-m', message, person=person)
        return self.git('rev-parse', 'HEAD')

    def missing(self):
        commits = signoff.read_commits(self.root, self.base + '..HEAD')
        return [c.hash for c in signoff.unsigned(commits)]

    def run_main(self, *arguments):
        output = io.StringIO()
        with contextlib.redirect_stdout(output), contextlib.redirect_stderr(io.StringIO()):
            code = signoff.main(['--repository', self.root] + list(arguments))
        return code, output.getvalue()


class SignedOffTests(SignoffCase):
    def test_a_commit_signed_off_by_its_author_passes(self):
        self.commit(ADA, 'A change\n\nWhat it does.\n\n' + line(ADA))
        self.assertEqual(self.missing(), [])

    def test_a_commit_without_the_line_fails(self):
        unsigned = self.commit(ADA, 'A change\n\nWhat it does.')
        self.assertEqual(self.missing(), [unsigned])

    def test_a_line_naming_another_person_does_not_sign_it_off(self):
        unsigned = self.commit(ADA, 'A change\n\n' + line(BEN))
        self.assertEqual(self.missing(), [unsigned])

    def test_a_line_quoted_inside_a_sentence_does_not_sign_it_off(self):
        unsigned = self.commit(ADA, 'A change\n\nThe template says "%s" on its own line.' % line(ADA))
        self.assertEqual(self.missing(), [unsigned])

    def test_a_merge_is_not_read(self):
        self.git('checkout', '-q', '-b', 'side')
        self.commit(ADA, 'On the side\n\n' + line(ADA))
        self.git('checkout', '-q', 'main')
        self.commit(ADA, 'On main\n\n' + line(ADA))
        self.git('merge', '-q', '--no-ff', '--no-edit', 'side')
        self.assertEqual(self.missing(), [])


class RemediationTests(SignoffCase):
    def remediation(self, person, hashes):
        lines = ['I, %s <%s>, hereby add my Signed-off-by to this commit: %s' % (person[0], person[1], h)
                 for h in hashes]
        return 'Sign off what was pushed without it\n\n' + '\n'.join(lines) + '\n\n' + line(person)

    def test_a_later_commit_of_the_author_signs_an_earlier_one_off(self):
        first = self.commit(ADA, 'First, unsigned')
        second = self.commit(ADA, 'Second, unsigned')
        self.commit(ADA, self.remediation(ADA, [first, second]))
        self.assertEqual(self.missing(), [])

    def test_another_persons_remediation_does_not_sign_it_off(self):
        unsigned = self.commit(ADA, 'Unsigned')
        # Ben's own commit is his and signed off by him; the line in it speaks for Ada.
        self.commit(BEN, self.remediation(ADA, [unsigned]).replace(line(ADA), line(BEN)))
        self.assertEqual(self.missing(), [unsigned])

    def test_a_remediation_names_the_whole_hash(self):
        unsigned = self.commit(ADA, 'Unsigned')
        message = ('Sign off\n\nI, %s <%s>, hereby add my Signed-off-by to this commit: %s\n\n' % (
            ADA[0], ADA[1], unsigned[:12])) + line(ADA)
        self.commit(ADA, message)
        self.assertEqual(self.missing(), [unsigned])

    def test_a_remediation_signs_off_only_the_commits_it_names(self):
        named = self.commit(ADA, 'Named')
        left = self.commit(ADA, 'Left out')
        self.commit(ADA, self.remediation(ADA, [named]))
        self.assertEqual(self.missing(), [left])


class MainTests(SignoffCase):
    def test_it_exits_0_when_every_commit_is_signed_off(self):
        self.commit(ADA, 'A change\n\n' + line(ADA))
        code, output = self.run_main('--range', self.base + '..HEAD')
        self.assertEqual(code, 0, output)
        self.assertIn('1 of 1 commits', output)

    def test_it_exits_1_and_names_each_commit_that_is_not(self):
        unsigned = self.commit(ADA, 'Not signed')
        code, output = self.run_main('--range', self.base + '..HEAD')
        self.assertEqual(code, 1)
        self.assertIn(unsigned[:12] + ' Not signed: no Signed-off-by: Ada Example <ada@example.org>', output)

    def test_it_exits_2_for_a_range_it_cannot_read(self):
        code, _ = self.run_main('--range', 'nothing..HEAD')
        self.assertEqual(code, 2)


if __name__ == '__main__':
    unittest.main()
