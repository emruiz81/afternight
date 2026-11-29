#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Fail the developer documents for a test case they name that does not exist.

A guide names the case that holds what it describes - `StageList.HoldsEveryRecordedPage` - so that a reader can run
it, and a case renamed or removed leaves the guide naming nothing, as a moved file leaves a link. This reads every
case the sources under `src/` declare (`TEST`, `TEST_F`, `TEST_P`, `TYPED_TEST` and `TYPED_TEST_P`, and the suites
`INSTANTIATE_TEST_SUITE_P` makes of them) and every code span of the documents `check_markdown_links.py` reads, outside
fenced blocks. A span that is a case's name - `Suite.Case`, or `Suite.Case/<parameter>`, alone or in a list of them -
whose suite the sources declare must name a case of that suite. A case's name or a suite's (`Suite.*`) whose suite the
sources do not declare but whose `SuiteTest` or `SuiteTests` they do names the suite as no case does, and fails too:
a document names a file by its extension (`ImageIntegrationProcess.h`), never by a wildcard a suite's name would
read as. Any other span - a member, a value - is not read.

Usage:
    python build/scripts/tools/check_case_references.py [--root <dir>] [<document or directory>...]

Exits 0 when every case a document names exists, 1 otherwise, printing one line per name that names no case.

Tests: build/scripts/tools/check_case_references_test.py
"""

from __future__ import annotations

import argparse
import os
import pathlib
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import check_markdown_links as links  # noqa: E402
import tree_files  # noqa: E402

REPO_ROOT = links.REPO_ROOT

DECLARATION = re.compile(r'\b(?:TEST|TEST_F|TEST_P|TYPED_TEST|TYPED_TEST_P)\s*\(\s*(\w+)\s*,\s*(\w+)\s*\)')
INSTANTIATION = re.compile(r'\bINSTANTIATE_TEST_SUITE_P\s*\(\s*(\w+)\s*,\s*(\w+)\s*,')
REFERENCE = re.compile(r'^([A-Z][A-Za-z0-9_]*)\.(\*|[A-Z][A-Za-z0-9_]*)(?:/[\w<>*-]+)?$')
SUITE_SUFFIXES = ('Test', 'Tests')


def declared_cases(root) -> dict[str, set[str]]:
    """The cases the sources declare, by suite: an instantiated suite's under its prefixed name too."""
    cases: dict[str, set[str]] = {}
    instantiations = []
    for relative in tree_files.list_files(root):
        if not relative.startswith('src/') or not relative.endswith(('.cpp', '.h', '.inl')):
            continue
        text = (pathlib.Path(root) / relative).read_text(encoding='utf-8', errors='replace')
        for suite, case in DECLARATION.findall(text):
            cases.setdefault(suite, set()).add(case)
        instantiations.extend(INSTANTIATION.findall(text))
    for prefix, suite in instantiations:
        cases.setdefault(prefix + '/' + suite, set()).update(cases.get(suite, set()))
    return cases


def references(text):
    """(line number, suite, case) for every span of the text that is a case's name - the case `*` for a suite's -
    outside fenced blocks."""
    fenced = False
    for number, line in enumerate(text.replace('\r\n', '\n').split('\n'), start=1):
        if links.FENCE.match(line):
            fenced = not fenced
            continue
        if fenced:
            continue
        for match in links.CODE_SPAN.finditer(line):
            for piece in re.split(r'[,\s]+', match.group(2)):
                named = REFERENCE.match(piece.strip())
                if named:
                    yield number, named.group(1), named.group(2)


def check_file(root, relative, cases):
    """The names of one document that name no case, and how many case names it holds."""
    text = (pathlib.Path(root) / relative).read_text(encoding='utf-8', errors='replace')
    problems = []
    count = 0
    for number, suite, case in references(text):
        if suite not in cases:
            declared = [suite + suffix for suffix in SUITE_SUFFIXES if suite + suffix in cases]
            if declared:
                count += 1
                problems.append('%s:%d: %s.%s names no suite; the sources declare %s' %
                                (relative, number, suite, case, declared[0]))
            continue
        count += 1
        if case != '*' and case not in cases[suite]:
            problems.append('%s:%d: %s.%s names no case of %s' % (relative, number, suite, case, suite))
    return problems, count


def main(argv=None, stream=None):
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--root', default=str(REPO_ROOT), help='the repository to read')
    parser.add_argument('roots', nargs='*', default=list(links.DEFAULT_ROOTS),
                        help='documents or directories to read, relative to the root')
    arguments = parser.parse_args(argv)
    stream = stream or sys.stdout
    cases = declared_cases(arguments.root)
    problems = []
    count = 0
    found = links.documents(arguments.root, arguments.roots)
    for relative in found:
        missing, named = check_file(arguments.root, relative, cases)
        problems.extend(missing)
        count += named
    for problem in problems:
        print(problem, file=stream)
    if problems:
        print('%d case name(s) name no case, in %d document(s)' % (len(problems), len(found)), file=stream)
        return 1
    print('%d case name(s) in %d document(s) name a case' % (count, len(found)), file=stream)
    return 0


if __name__ == '__main__':
    sys.exit(main())
