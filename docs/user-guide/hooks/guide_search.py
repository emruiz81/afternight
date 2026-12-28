# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""The guide's search index: one entry per page, written as a script.

A page opened from disk cannot `fetch()` a file, so the index is a script that sets `window.__guideSearchIndex`, which
the theme's search.js loads with a `<script>` element on the first use of the search box. An entry has the page's
address (`l`), its name in the menu (`t`), its title when that is another (`a`), its menu path in the application
(`m`), its summary (`s`), the plain words its front matter lists under `search` (`k`), its headings (`h`) and its text
(`x`).

Tests: docs/user-guide/hooks/guide_search_test.py
"""

from __future__ import annotations

import json
import re

import guide_html

_HEADING = re.compile(r'<h[23]\b[^>]*>(.*?)</h[23]>', re.DOTALL)
_HEADERLINK = re.compile(r'<a class="headerlink"[^>]*>.*?</a>', re.DOTALL)
# What a reader does not search for: code, diagrams' source, scripts and styles, and equations' TeX.
_UNSEARCHED = re.compile(
    r'<(pre|script|style)\b[^>]*>.*?</\1>'
    r'|<span class="arithmatex"[^>]*>.*?</span>'
    r'|<div class="arithmatex"[^>]*>.*?</div>', re.DOTALL)


def page_entry(content, location, name, title='', menu=(), summary='', words=()):
    """The search entry of one page. `content` is its HTML with the H1 lifted, `location` its URL relative to the
    site's root."""
    content = _HEADERLINK.sub('', content)
    entry = {'l': location, 't': name, 'x': guide_html.text_of(_UNSEARCHED.sub(' ', content))}
    headings = [guide_html.text_of(inner) for inner in _HEADING.findall(content)]
    for key, value in (('a', [title] if title and title != name else []), ('m', ', '.join(menu)), ('s', summary),
                       ('k', list(words)), ('h', headings)):
        if value:
            entry[key] = value
    return entry


def index_script(entries):
    """The index as a script that sets `window.__guideSearchIndex`, ASCII only, so the page's encoding never matters."""
    payload = json.dumps({'version': 2, 'entries': entries}, ensure_ascii=True, separators=(',', ':'))
    return 'window.__guideSearchIndex=%s;\n' % payload
