#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Fail a range of commits for one that is not signed off.

CONTRIBUTING.md asks every commit for a `Signed-off-by` line naming its author, which certifies the change under the
Developer Certificate of Origin 1.1, and a pull request whose commits are not signed off is not merged. A commit that
was pushed without it cannot be amended; its author signs it off in a later commit of the same range instead, with a
line of the form the DCO's own check reads:

    I, Name <address>, hereby add my Signed-off-by to this commit: <the commit's full hash>

written in a commit whose author is that name and address. This reads every commit of the range but merges, and
fails each whose message holds no `Signed-off-by: <author name> <<author address>>` line and that no such later line
signs off.

Usage:
    python build/scripts/tools/check_signoff.py [--repository <dir>] [--range <base>..<head>]

The range is `origin/main..HEAD` unless given. Exits 0 when every commit is signed off, 1 otherwise, printing one line
per commit that is not; 2 when the range cannot be read.

Tests: build/scripts/tools/check_signoff_test.py
"""

from __future__ import annotations

import argparse
import dataclasses
import re
import subprocess
import sys

DEFAULT_RANGE = 'origin/main..HEAD'

# A record of `git log`: the hash, the author's name and address, and the message, each part ended by a unit
# separator and each record by a record separator, which no message holds.
_FIELD = '\x1f'
_RECORD = '\x1e'
_FORMAT = '%H' + _FIELD + '%an' + _FIELD + '%ae' + _FIELD + '%B' + _RECORD

_REMEDIATION = re.compile(
    r'^I, (?P<identity>.+? <[^<>]+>), hereby add my Signed-off-by to this commit: (?P<hash>[0-9a-f]{40})\s*$',
    re.MULTILINE)


@dataclasses.dataclass(frozen=True)
class Commit:
    hash: str
    author: str
    message: str

    @property
    def identity(self) -> str:
        return self.author


def read_commits(repository: str, revision_range: str) -> list[Commit]:
    """The commits of the range, oldest first, merges left out."""
    output = subprocess.run(
        ['git', '-C', repository, 'log', '--no-merges', '--reverse', '--format=' + _FORMAT, revision_range],
        check=True, capture_output=True, text=True, encoding='utf-8').stdout
    commits = []
    for record in output.split(_RECORD):
        record = record.lstrip('\n')
        if not record:
            continue
        hash_, name, address, message = record.split(_FIELD, 3)
        commits.append(Commit(hash_, '%s <%s>' % (name, address), message))
    return commits


def signs_itself_off(commit: Commit) -> bool:
    """Whether the commit's message holds its author's own `Signed-off-by` line."""
    wanted = 'Signed-off-by: ' + commit.identity
    return any(line.strip() == wanted for line in commit.message.splitlines())


def remediated(commits: list[Commit]) -> dict[str, set[str]]:
    """The hashes each identity signs off in a later commit of its own, by the identities that sign them off."""
    signed: dict[str, set[str]] = {}
    for commit in commits:
        for match in _REMEDIATION.finditer(commit.message):
            if match.group('identity') == commit.identity:
                signed.setdefault(match.group('hash'), set()).add(commit.identity)
    return signed


def unsigned(commits: list[Commit]) -> list[Commit]:
    """The commits that are not signed off, by themselves or by their author later in the range."""
    later = remediated(commits)
    return [c for c in commits if not signs_itself_off(c) and c.identity not in later.get(c.hash, set())]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--repository', default='.', help='the repository to read (default: the working directory)')
    parser.add_argument('--range', default=DEFAULT_RANGE, dest='revision_range',
                        help='the commits to read, as git log reads a range (default: %(default)s)')
    arguments = parser.parse_args(argv)
    try:
        commits = read_commits(arguments.repository, arguments.revision_range)
    except (OSError, subprocess.CalledProcessError) as error:
        detail = getattr(error, 'stderr', '') or str(error)
        print('check_signoff: cannot read %s: %s' % (arguments.revision_range, detail.strip()), file=sys.stderr)
        return 2
    missing = unsigned(commits)
    for commit in missing:
        subject = commit.message.splitlines()[0] if commit.message else ''
        print('%s %s: no Signed-off-by: %s' % (commit.hash[:12], subject, commit.identity))
    print('%d of %d commits in %s signed off' % (len(commits) - len(missing), len(commits), arguments.revision_range))
    return 1 if missing else 0


if __name__ == '__main__':
    sys.exit(main())
