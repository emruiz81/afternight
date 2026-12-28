# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""The passes the guide's theme makes over a page's rendered HTML.

They rely on the shape of Python-Markdown's output at the versions the guide pins (an `<h1 id>` with a permalink
anchor, plain `<table>` and `<pre>` elements), and guide_html_test.py pins that shape.

Tests: docs/user-guide/hooks/guide_html_test.py
"""

from __future__ import annotations

import html
import re

_H1 = re.compile(r'<h1(?P<attrs>[^>]*)>(?P<inner>.*?)</h1>\s*', re.DOTALL)
_ID = re.compile(r'\bid="([^"]*)"')
_HEADERLINK = re.compile(r'<a class="headerlink"[^>]*>.*?</a>', re.DOTALL)
_TAG = re.compile(r'<[^>]+>')
_SPACE = re.compile(r'\s+')
_H2 = re.compile(r'<h2[\s>]')
_H2_FULL = re.compile(r'<h2(?P<attrs>[^>]*)>(?P<inner>.*?)</h2>', re.DOTALL)
_TABLE = re.compile(r'<table(?=[\s>]).*?</table>', re.DOTALL)

# The section of a process page that ends with a link to what every process shares, by its `<h2>`, lower-cased.
SETTINGS = 'settings'


def text_of(fragment):
    """The visible text of an HTML fragment: tags dropped, entities decoded, white space collapsed."""
    return _SPACE.sub(' ', html.unescape(_TAG.sub(' ', fragment))).strip()


def lift_h1(content):
    """(the H1's inner HTML, its text, its id, the content without it). The theme's page head renders the H1, so the
    content keeps the rest; a page without an H1 comes back unchanged with empty title parts."""
    match = _H1.search(content)
    if not match:
        return '', '', '', content
    inner = _HEADERLINK.sub('', match.group('inner')).strip()
    identifier = _ID.search(match.group('attrs'))
    rest = content[:match.start()] + content[match.end():]
    return inner, text_of(inner), identifier.group(1) if identifier else '', rest


# The lightbox plugin hands a page's content over inside a document of its own.
_INTRO = re.compile(r'(?P<before>(?:\s|</?(?:html|head|body)>)*)<p>(?P<inner>.*?)</p>\s*', re.DOTALL)
_SETTINGS_TABLE = re.compile(r'<div class="table-wrap" tabindex="0"><table>(?=\s*<thead>\s*<tr>\s*<th[^>]*>Setting</th>)')
_CREDITS = re.compile(r'<p>(?=Credits: )')


def lift_intro(content):
    """(the inner HTML of the paragraph the content opens with, the content without it): what the page is for, which the
    page head says under the title. Empty when the content opens with something else."""
    match = _INTRO.match(content)
    return (match.group('inner'), match.group('before') + content[match.end():]) if match else ('', content)


def end_settings(content, address):
    """A process page's settings followed by where the rest of its window is described, `address`."""
    headings = list(_H2_FULL.finditer(content))
    for index, heading in enumerate(headings):
        if text_of(_HEADERLINK.sub('', heading.group('inner'))).lower() == SETTINGS:
            end = headings[index + 1].start() if index + 1 < len(headings) else len(content)
            return ('%s<p class="shared">Everything else in the window works <a href="%s">as in every process</a>.</p>\n%s'
                    % (content[:end], html.escape(address, quote=True), content[end:]))
    return content


def dress(content):
    """The content with what the theme draws in its own way named by a class: a table of settings is `table.settings`,
    and the line that credits a derived page's sources `p.credits`."""
    content = _SETTINGS_TABLE.sub('<div class="table-wrap" tabindex="0"><table class="settings">', content)
    return _CREDITS.sub('<p class="credits">', content)


def wrap_tables(content):
    """Every table inside a `.table-wrap` that scrolls sideways when the table is wider than the column, and that the
    keyboard can reach, so a table never widens the page."""
    return _TABLE.sub(lambda match: '<div class="table-wrap" tabindex="0">%s</div>' % match.group(0), content)


def focusable_scrollers(content):
    """Code blocks, which scroll sideways when they are wider than the column, reachable by the keyboard.
    The highlighter's empty anchor on each code line (for a link to the line) is kept out of the reading order and the
    tab order: it has no text a screen reader could announce."""
    content = re.sub(r'<pre(?![^>]*\btabindex=)(?=[\s>])', '<pre tabindex="0"', content)
    return re.sub(r'<a id="(__codelineno-[^"]*)"(?![^>]*\baria-hidden=)',
                  r'<a id="\1" aria-hidden="true" tabindex="-1"', content)


def split_lead(content):
    """(the lead before the first `<h2>`, the rest from it)."""
    match = _H2.search(content)
    if not match:
        return content, ''
    return content[:match.start()], content[match.start():]
