# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for check_case_references.

Run with:
    python build/scripts/tools/check_case_references_test.py

The cases plant sources and documents in a temporary directory; the last case reads the repository's own.
"""

from __future__ import annotations

import io
import os
import pathlib
import shutil
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import check_case_references as cases  # noqa: E402

SOURCE = """\
TEST(StageList, HoldsEveryRecordedPage)
{
}

TEST_F(Workspaces, ALockedWorkspaceKeepsItsViews)
{
}

TEST_P(Scenario, OpensAnImage)
{
}

TEST_F(DialogServiceTest, OpensTheSettings)
{
}

TEST_F(ImageIntegrationProcessTest, Runs)
{
}

INSTANTIATE_TEST_SUITE_P(Shells, Scenario, ::testing::Values(1));
"""


class ReferenceCase(unittest.TestCase):
    def setUp(self):
        self.root = pathlib.Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.root, True)
        self.write('src/AfterNightTests/Test_Sample/SampleTest.cpp', SOURCE)

    def write(self, relative, text):
        path = self.root / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding='utf-8', newline='')

    def problems(self, text):
        self.write('docs/dev/GUIDE.md', text)
        output = io.StringIO()
        code = cases.main(['--root', str(self.root), 'docs/dev'], stream=output)
        return code, output.getvalue()

    def assertClean(self, text):
        code, output = self.problems(text)
        self.assertEqual(code, 0, output)

    def assertNamesNothing(self, text, name, line=1):
        code, output = self.problems(text)
        self.assertEqual(code, 1, output)
        self.assertIn('docs/dev/GUIDE.md:%d: %s names no case' % (line, name), output)


class DeclarationTests(ReferenceCase):
    def test_every_kind_of_declaration_is_read(self):
        found = cases.declared_cases(self.root)
        self.assertEqual(found['StageList'], {'HoldsEveryRecordedPage'})
        self.assertEqual(found['Workspaces'], {'ALockedWorkspaceKeepsItsViews'})
        self.assertEqual(found['Scenario'], {'OpensAnImage'})
        self.assertEqual(found['Shells/Scenario'], {'OpensAnImage'})


class ReferenceTests(ReferenceCase):
    def test_a_case_that_exists_is_clean(self):
        self.assertClean('`StageList.HoldsEveryRecordedPage` holds the list.\n')

    def test_a_renamed_case_names_nothing(self):
        self.assertNamesNothing('Intro.\nAnd `StageList.HoldsEveryTabPage` holds it.\n', 'StageList.HoldsEveryTabPage',
                                line=2)

    def test_each_name_of_a_list_in_one_span_is_read(self):
        self.assertNamesNothing('`StageList.HoldsEveryRecordedPage, Workspaces.Gone`\n', 'Workspaces.Gone')

    def test_a_parameterized_name_is_read_by_its_case(self):
        self.assertClean('`Scenario.OpensAnImage/observatory`\n')
        self.assertNamesNothing('`Scenario.ClosesIt/observatory`\n', 'Scenario.ClosesIt')

    def test_a_suite_the_sources_do_not_declare_is_not_read(self):
        self.assertClean('`QStyle.PE_Frame` and `Config.Value` are not cases.\n')

    def test_a_suite_named_without_its_test_suffix_names_nothing(self):
        code, output = self.problems('`DialogService.*` and `DialogService.OpensTheSettings`\n')
        self.assertEqual(code, 1, output)
        self.assertIn('DialogService.* names no suite; the sources declare DialogServiceTest', output)
        self.assertIn('DialogService.OpensTheSettings names no suite; the sources declare DialogServiceTest', output)

    def test_a_wildcard_of_a_suite_the_sources_declare_is_clean(self):
        self.assertClean('`DialogServiceTest.*` and `StageList.*` run them all.\n')

    def test_a_file_named_by_its_extension_is_not_read(self):
        self.assertClean('`ImageIntegrationProcess.h` and `ImageIntegrationProcess.h/.cpp` are its files.\n')
        self.assertNamesNothingAsASuite('`ImageIntegrationProcess.*` are its files.\n', 'ImageIntegrationProcess.*')

    def assertNamesNothingAsASuite(self, text, name):
        code, output = self.problems(text)
        self.assertEqual(code, 1, output)
        self.assertIn('%s names no suite' % name, output)

    def test_a_fenced_block_is_not_read(self):
        self.assertClean('```text\nStageList.Gone\n`StageList.Gone`\n```\n')

    def test_a_name_outside_a_code_span_is_not_read(self):
        self.assertClean('StageList.Gone is prose.\n')


class RepositoryTests(unittest.TestCase):
    """The repository's own documents, because a check that only passes on planted ones proves nothing."""

    def test_every_case_the_documents_name_exists(self):
        output = io.StringIO()
        self.assertEqual(cases.main([], stream=output), 0, output.getvalue())


if __name__ == '__main__':
    unittest.main()
