# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for guide_redirects: the file of the old addresses, and the page at each.

Run with the documentation toolchain's Python, which has PyYAML:
    python -m unittest discover -s docs/user-guide/hooks -p "*_test.py"
"""

from __future__ import annotations

import unittest

import guide_redirects

PAGES = {'a/new.html': ['settings'], 'b/kept.html': []}


class ReadTests(unittest.TestCase):
    def test_the_addresses_are_read(self):
        self.assertEqual(guide_redirects.read('a/old.html: a/new.html#settings\n'),
                         ({'a/old.html': 'a/new.html#settings'}, []))

    def test_a_file_with_no_address_states_none(self):
        self.assertEqual(guide_redirects.read('# Nothing moved yet.\n'), ({}, []))

    def test_what_is_no_address_under_the_root_is_refused(self):
        for line in ('a/old.md: a/new.html', 'a/old.html: a/new.md', '/a/old.html: a/new.html',
                     'a/old.html: https://example.com/new.html'):
            redirects, problems = guide_redirects.read(line + '\n')
            self.assertEqual((redirects, len(problems)), ({}, 1), line)

    def test_a_file_that_is_no_list_of_addresses_is_refused(self):
        for text in ('- a/old.html\n', 'a: [\n'):
            redirects, problems = guide_redirects.read(text)
            self.assertEqual((redirects, len(problems)), ({}, 1), text)


class ProblemTests(unittest.TestCase):
    def test_a_redirect_to_a_page_or_a_section_the_guide_has_is_fine(self):
        self.assertEqual(guide_redirects.problems_of({'a/old.html': 'a/new.html', 'old.html': 'a/new.html#settings'},
                                                     PAGES), [])

    def test_a_redirect_that_leads_nowhere_is_reported(self):
        for old, new, fragment in (('a/old.html', 'a/gone.html', 'no page of the guide'),
                                   ('a/old.html', 'a/new.html#gone', 'no such section'),
                                   ('b/kept.html', 'a/new.html', 'is a page of the guide')):
            problems = guide_redirects.problems_of({old: new}, PAGES)
            self.assertEqual(len(problems), 1, new)
            self.assertIn(fragment, problems[0])


class PageTests(unittest.TestCase):
    def test_the_page_leads_from_its_own_folder_and_names_the_new_address(self):
        page = guide_redirects.page_html('a/old.html', 'b/kept.html#top', 'Save & export', 'https://example.com/')
        self.assertIn('<meta http-equiv="refresh" content="0; url=../b/kept.html#top">', page)
        self.assertIn('<a href="../b/kept.html#top">Save &amp; export</a>', page)
        self.assertIn('<link rel="canonical" href="https://example.com/b/kept.html">', page)

    def test_a_page_of_the_root_leads_into_a_folder(self):
        self.assertIn('url=a/new.html"', guide_redirects.page_html('old.html', 'a/new.html', 'New', None))


if __name__ == '__main__':
    unittest.main()
