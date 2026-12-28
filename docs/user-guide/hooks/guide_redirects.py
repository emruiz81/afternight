# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""The addresses the guide had and has no more: each still answers, and leads to the page that took its place.

data/redirects.yml states them as `<old address>: <new address>`, both relative to the site's root and ending in
`.html`, the new one with a `#section` where a part of the page took the old page's place. guide_hooks.py reads the file,
warns about what does not fit, and writes a small page at each old address: a page of its own rather than a rule of the
web server, because GitHub Pages has no such rules and the copy the application ships is opened from disk.

Tests: docs/user-guide/hooks/guide_redirects_test.py
"""

from __future__ import annotations

import html
import posixpath

import yaml

PAGE = """\
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>%(title)s</title>
<link rel="canonical" href="%(canonical)s">
<meta http-equiv="refresh" content="0; url=%(target)s">
</head>
<body>
<p>This page is now part of <a href="%(target)s">%(title)s</a>.</p>
</body>
</html>
"""


def read(text):
    """({old address: new address}, problems) of the file's text."""
    try:
        stated = yaml.safe_load(text)
    except yaml.YAMLError as error:
        return {}, ['it is not valid YAML: %s' % str(error).split('\n')[0]]
    if stated is None:
        return {}, []
    if not isinstance(stated, dict):
        return {}, ['it states no list of `<old address>: <new address>`']
    redirects, problems = {}, []
    for old, new in stated.items():
        page = str(new).partition('#')[0]
        if not all(address.endswith('.html') and not address.startswith('/') and '://' not in address
                   for address in (str(old), page)):
            problems.append('`%s: %s` is not two addresses under the site\'s root that end in .html' % (old, new))
        else:
            redirects[str(old)] = str(new)
    return redirects, problems


def problems_of(redirects, pages):
    """What is wrong with the redirects of a guide whose `pages` are {address: the ids of its headings}."""
    problems = []
    for old, new in redirects.items():
        page, _, section = new.partition('#')
        if old in pages:
            problems.append('%s is a page of the guide, and an address leads to one place' % old)
        if page not in pages:
            problems.append('%s leads to %s, which is no page of the guide' % (old, page))
        elif section and section not in pages[page]:
            problems.append('%s leads to %s, and that page has no such section' % (old, new))
    return problems


def page_html(old, new, title, site_url):
    """The page at the address `old`, which leads its reader to `new`."""
    page, _, section = new.partition('#')
    target = posixpath.relpath(page, posixpath.dirname(old) or '.') + ('#' + section if section else '')
    return PAGE % {'title': html.escape(title), 'target': html.escape(target),
                   'canonical': html.escape((site_url or '') + page)}
