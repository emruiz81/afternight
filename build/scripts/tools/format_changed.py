# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Check or format the C and C++ files a change touches, each whole, as continuous integration checks them.

    python build/scripts/tools/format_changed.py [--check | --apply] [<base>]

The files are every C or C++ source under src/ that the working tree adds, copies, modifies or renames against <base>
(git's diff filter ACMR) and every one git does not track yet and does not ignore: a check that compared two commits
would pass over the change that is not committed yet, which is the change a check before a commit exists for, and a
file git has never seen is in no diff. <base> defaults to CLANG_FORMAT_BASE, then origin/main, then HEAD~1. Each file is
formatted whole by the root's .clang-format, because continuous integration checks whole files: a check of the changed
lines alone passes a change that the hosted check then fails on lines nobody touched.

--check, the default, names every file clang-format would change and exits 1 if there is one; --apply writes them. A
file keeps its own line endings. .clang-format writes CRLF and every C and C++ file under src/ is checked out with CRLF,
so the check compares the formatter's output with the file line by line, whatever their endings - which is what the
hosted check sees after its checkout - and --apply writes the result back with the endings the file had: CRLF where it
had them, LF otherwise.

The formatter is CLANG_FORMAT_BIN, else clang-format-<major> or clang-format on the path, else Visual Studio's own,
where <major> is the one build/versions.json pins and continuous integration installs. Its version is printed. Another major
is reported, not refused: majors break lines differently, so a pass under another one is a valid local result that does
not claim the hosted check's.

Exits 0 when no file would change (with --apply, once every file is written), 1 when --check finds one to change or
clang-format fails on one, 2 when the base cannot be resolved or no formatter is found.

Tests: build/scripts/tools/format_changed_test.py
"""

from __future__ import annotations

import argparse
import concurrent.futures
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

REPO_ROOT = pathlib.Path(__file__).resolve().parents[3]
VERSIONS = 'build/versions.json'

# The sources the check reads, the folder it reads them in and the changes it counts - continuous integration's.
EXTENSIONS = ('.c', '.h', '.cc', '.cpp', '.cxx', '.hpp', '.hxx', '.hh')
SOURCE_ROOT = 'src'
DIFF_FILTER = 'ACMR'


class Refused(Exception):
    """A base or a formatter the tool cannot work with."""


def _git(repo_root, *arguments):
    completed = subprocess.run(['git', '-C', str(repo_root)] + list(arguments), capture_output=True, check=False)
    return completed.returncode, completed.stdout


def resolve_base(repo_root, base=None):
    """The base the change is read against: the one named, else CLANG_FORMAT_BASE, else origin/main, else HEAD~1."""
    candidates = [base] if base else [os.environ.get('CLANG_FORMAT_BASE') or None, 'origin/main', 'HEAD~1']
    for candidate in candidates:
        if not candidate:
            continue
        code, _ = _git(repo_root, 'rev-parse', '--verify', '--quiet', candidate + '^{commit}')
        if code == 0:
            return candidate
        if base or candidate == os.environ.get('CLANG_FORMAT_BASE'):
            raise Refused('the base %s cannot be resolved; name one, for example origin/main' % candidate)
    raise Refused('no base can be resolved: neither origin/main nor HEAD~1 exists; name one')


def changed_files(repo_root, base):
    """The C and C++ sources under src/ the working tree changes against `base`, then the untracked ones, each once,
    every one a file that exists."""
    code, changed = _git(repo_root, 'diff', '--name-only', '--no-ext-diff', '--diff-filter=' + DIFF_FILTER, '-z', base,
                         '--', SOURCE_ROOT)
    if code != 0:
        raise Refused('git diff against %s failed' % base)
    code, untracked = _git(repo_root, 'ls-files', '--others', '--exclude-standard', '-z', '--', SOURCE_ROOT)
    if code != 0:
        raise Refused('git ls-files failed')
    files = []
    seen = set()
    for listing in (changed, untracked):
        for raw in listing.split(b'\0'):
            if not raw:
                continue
            path = raw.decode('utf-8', 'surrogateescape')
            if not path.endswith(EXTENSIONS) or path in seen:
                continue
            if not os.path.isfile(os.path.join(repo_root, path)):
                continue
            seen.add(path)
            files.append(path)
    return files


def pinned_major(repo_root):
    try:
        with open(os.path.join(repo_root, VERSIONS), encoding='utf-8') as handle:
            return int(json.load(handle)['clang-format']['major'])
    except (OSError, KeyError, ValueError):
        return None


def find_formatter(repo_root):
    """The clang-format to run: CLANG_FORMAT_BIN, the pinned major's or the unversioned one on the path, or Visual
    Studio's."""
    named = os.environ.get('CLANG_FORMAT_BIN')
    if named:
        found = shutil.which(named) or (named if os.path.isfile(named) else None)
        if not found:
            raise Refused('CLANG_FORMAT_BIN names %s, which is not a program' % named)
        return found
    major = pinned_major(repo_root)
    for name in (['clang-format-%d' % major] if major else []) + ['clang-format']:
        found = shutil.which(name)
        if found:
            return found
    if os.name == 'nt':
        import bootstrap  # imported here: it is read only to find Visual Studio
        studio = bootstrap.Host().visual_studio()
        if studio:
            candidate = os.path.join(studio, 'VC', 'Tools', 'Llvm', 'x64', 'bin', 'clang-format.exe')
            if os.path.isfile(candidate):
                return candidate
    raise Refused('no clang-format was found: install clang-format %s (python build/scripts/tools/bootstrap.py '
                  '--tools says what is missing), or set CLANG_FORMAT_BIN' % (major or 'of the pinned major'))


def formatter_version(formatter):
    completed = subprocess.run([formatter, '--version'], capture_output=True, text=True, check=False)
    found = re.search(r'clang-format version (\d+)(\S*)', completed.stdout or '')
    return (int(found.group(1)), found.group(1) + found.group(2)) if found else (None, None)


def clang_format(formatter, repo_root):
    """A function that formats one file of the repository whole and returns (exit code, output, error text)."""
    def run(path):
        completed = subprocess.run([formatter, '--style=file', path], cwd=str(repo_root), capture_output=True,
                                   check=False)
        return completed.returncode, completed.stdout, completed.stderr.decode('utf-8', 'replace')
    return run


def _lines(data):
    return data.replace(b'\r\n', b'\n')


def with_endings_of(original, formatted):
    """The formatted text with the line endings the original file has: CRLF where it has them, LF otherwise."""
    text = _lines(formatted)
    return text.replace(b'\n', b'\r\n') if b'\r\n' in original else text


def format_files(repo_root, files, run_formatter, apply):
    """[(path, problem)] for every file that is not formatted (or could not be), writing each with `apply`."""
    def one(path):
        with open(os.path.join(repo_root, path), 'rb') as handle:
            original = handle.read()
        code, formatted, error = run_formatter(path)
        if code != 0:
            return path, 'clang-format failed: %s' % (error.strip() or 'exit code %d' % code)
        if _lines(formatted) == _lines(original):
            return path, None
        if not apply:
            return path, 'is not formatted'
        with open(os.path.join(repo_root, path), 'wb') as handle:
            handle.write(with_endings_of(original, formatted))
        return path, 'formatted'

    workers = max(1, min(len(files), os.cpu_count() or 1))
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
        return list(pool.map(one, files))


def main(argv=None, repo_root=REPO_ROOT, run_formatter=None, stream=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--check', action='store_true', help='name the files clang-format would change (the default)')
    mode.add_argument('--apply', action='store_true', help='format the changed files in place')
    parser.add_argument('base', nargs='?', help='the commit the change is read against (default: CLANG_FORMAT_BASE, '
                                                'then origin/main, then HEAD~1)')
    arguments = parser.parse_args(argv)
    out = stream if stream is not None else sys.stdout
    try:
        base = resolve_base(repo_root, arguments.base)
        files = changed_files(repo_root, base)
        if run_formatter is None:
            formatter = find_formatter(repo_root)
            major, version = formatter_version(formatter)
            pinned = pinned_major(repo_root)
            out.write('clang-format %s: %s\n' % (version or 'of unknown version', formatter))
            if pinned and major != pinned:
                out.write('clang-format %s is not the pinned major, %d, which continuous integration runs: its '
                          'line breaking may differ\n' % (version or '?', pinned))
            run_formatter = clang_format(formatter, repo_root)
    except Refused as error:
        out.write('refused: %s\n' % error)
        return 2
    if not files:
        out.write('No changed C or C++ file under %s against %s.\n' % (SOURCE_ROOT, base))
        return 0
    results = format_files(repo_root, files, run_formatter, arguments.apply)
    failed = 0
    written = 0
    for path, problem in results:
        if problem is None:
            continue
        out.write('%s %s\n' % (path, problem))
        if problem == 'formatted':
            written += 1
        else:
            failed += 1
    if arguments.apply:
        out.write('Formatted %d of %d changed C or C++ file(s) against %s, whole.\n' % (written, len(files), base))
    elif failed:
        out.write('%d of %d changed C or C++ file(s) against %s are not formatted; run: python '
                  'build/scripts/tools/format_changed.py --apply %s\n' % (failed, len(files), base, base))
    else:
        out.write('The %d changed C or C++ file(s) against %s are formatted, whole.\n' % (len(files), base))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
