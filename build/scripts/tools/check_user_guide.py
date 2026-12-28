#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Hold the user guide to the rules its offline copy and its pages depend on.

The installers bundle the built guide, and Help opens it from disk: a page that names a missing file, a folder, or a
script, stylesheet, font or image on the network works on a web server and breaks in the copy people read offline.
The strict MkDocs build checks the links between pages as Markdown; this checks what the built site references, and
what each page states about itself in its front matter against the guide's data and the application's menus.

Rules, each reported with its id:

  R2  Front matter. Every page opens with YAML front matter whose keys, types and values fit its `kind` (the schema is
      docs/user-guide/hooks/guide_model.py's).
  R3  Every page under the docs folder is in the nav, every nav entry names a page, and each page has exactly one H1.
      A process is in the nav where the application has it and under the name it has there: `Process > Geometry > Crop`
      is Crop, in the group Geometry, and a process of the Image menu is in the group "Image menu".
  R4  Menu parity with the application, read from ProcessRegistryBuiltins.cpp (the registered actions, and the rows
      of ChannelActions.cpp's table of channel and conversion commands, which it registers a command for each of) and
      the shell core's actions (ActionIds.h, the ids; ActionCatalogue.cpp, the labels; MenuTree.cpp, the menus), and
      from the record of the main window's menu bar, data/ui/shell/shell.menu-bar.json, which a test of the
      application writes from the running window and which holds the entries the window adds to the menu tree as it
      is built (View > Command Palette..., File > New Project..., Window > New Workspace): every `menu` path a page
      states is a menu or an action of either, and every registered action, and every other action of the Process
      menu, sits on a page's `menu`, as the path itself or under a submenu the page names.
  R5  Every image a page shows exists, spelled with the file's own case: its Markdown and HTML images and the images of
      its `figure` blocks. An image under assets/images that no page, README.md or the site's logo and favicon uses is
      a warning. A picture a `figure` block states `owed: true` for is not yet taken: it must not exist, it is counted
      in the summary and listed by --owed, and --no-owed refuses it, for a build that must show every picture.
  R6  Credits. A process page that states `derived: true` says whose work its result is computed with: a line that
      opens with `Credits:`, on an older page a `## Credits` section that says something.

R7-R14 hold the pages to docs/dev/USER_GUIDE_STYLE.md, with the budgets of data/limits.yml, the vocabulary of
data/vocabulary.yml and the inventory of the process windows under data/ui/. A page that still states a `summary` is an
older page, which that guide has not reached: of these rules it is held to R9, but for its spelling, to R11, and to R14
as its `controls` blocks were written for it.

  R7  Shape. A page opens with a sentence that says what it is for. A process page then has its steps, an ordered list
      before its first `##`, and at most two sections, `## Settings` and `## Good to know`, in that order, the second
      of at most five bullets; only its settings have `###` headings. No section of any page is empty, no heading is
      deeper than `###`, no page has an equation, and no list has a box to tick: nothing keeps it. The home page and
      the catalog have nothing below their H1.
  R8  Budget. The words a page shows - its text, tables and captions - are within its budget in data/limits.yml.
  R9  Vocabulary. The page says none of the forbidden words of data/vocabulary.yml - what cites its proof, names
      code, dates the application or is not American English - in its prose, its front matter, its `controls` facets
      and its captions, apart from what the allow-list states with a reason. An allowance its page does not use is a
      warning. An HTML comment is a note for the page's authors, and is refused with them.
  R10 Pictures. Every picture is a `figure` block with an alternative text, and a process page has one picture of its
      window before its first section.
  R11 Image files. A picture a page shows is a PNG, WebP or JPEG file within the size and weight of data/limits.yml,
      with a row in the guide's media provenance.
  R12 A process page states what the website's list of processes reads from it: `preview`, `masks`, `sequences`,
      `external`, the `state` of its `glance` - and whether it is `derived`.
  R14 Settings. The names a process page gives are the ones its windows show. The windows are the ones its `menu`
      reaches, and what they hold is their inventory under data/ui/, which a test of the application writes by opening
      every process window and fails on when a window changes. Every control of a window is named by the page - in the
      first column of a table whose first heading is "Setting", or in bold anywhere - or in its `controls_ignore` with a
      reason, or is one every process window has. In a table of settings, every name of the first column, which commas
      part, is a control's label, unless its text opens with "Shows": a count or a plot is no control. A bold name in
      the second column is a control, a choice or a tab of the window, unless it is a menu path or a link; "Default
      **0.9**", "On by default" and "Off by default" are the control's. Under a `###` heading that is the title of a tab
      or a group, a label is that tab's. The names of the Settings page are texts of the sources of the Settings window.
      On an older page the names, kinds, defaults, numbers and choices of the `controls` blocks are the window's, and
      the `controls` blocks of the older interface pages are held in the same way to the main window's own parts - the
      rail, the top bar, the floating toolbar, the readout and the rest - which data/ui/shell/ records.

  R15 Help pages. Help (F1) in a process window opens that process's page, which the application reads from the
      help table of ProcessRegistryBuiltins.cpp: a row per action, and one page for the non-interactive operations
      that have no row. Every path of the table is the path of a built page (`<folder>/<page>.html`) whose source the
      guide has, spelled with its own case; every row is of a registered action, once; every registered action has a
      row or is a non-interactive operation; and the page a row names is one whose `menu` reaches the action, so
      Help opens the page that describes the window it was asked from. A page that moves is moved in the table.

  R1  The built site (--site). Every relative reference in its HTML - `href`, `src`, `srcset`, `poster`, `data`,
      inline `style` and `<style>` - and every `url()` and `@import` in its stylesheets names a file inside the site,
      spelled with the file's own case; a folder does not count, because a browser opened from disk lists a folder
      instead of opening its index.html. A root-relative reference (`/x`) and a `file:` URL are refused. Nothing the
      site loads - a script, stylesheet, font, image, frame or preload - comes from http(s); a link a reader follows
      (`<a>`, and `<link>` relations such as `canonical`) may lead anywhere. The one exception is the site's
      404.html: a web server shows it at whatever address was missing, so MkDocs writes its references
      root-relative, and they must name files from the site's root.
  R16 Token parity (--tokens, run where the website's sources are at hand). The theme's tokens.css is a verbatim copy
      of the website's, so the guide and the site wear one skin: the two files are equal once their line endings are.
  R17 Search (--site, where Node.js is installed). The searches of data/searches.yml, run as the guide's search box
      runs them - its script over the site's index - find their pages: one of them among the first three results of
      every search, and first for at least as many of the searches as the file says.

Usage, with the documentation toolchain's Python, which has PyYAML (docs/user-guide/.venv, made by the build helper):
    python build/scripts/tools/check_user_guide.py [--guide docs/user-guide] [--page <page> ...] [--owed] [--no-owed]
                                                   [--site <site>] [--tokens <the website's assets/css/tokens.css>]

R2-R14 hold every page, or with --page only the pages named (relative to the docs folder or to the working
directory); the guide-wide parts - nav entries, menu coverage, the help table (R15) and unused images - run only over
every page. R1 and R17 run when --site names a built site, R16 when --tokens names the website's file. Each finding
prints as `path:line: Rnn message`, a warning as `path:line: Rnn warning: message`, then a count per rule and what was read.
--page ends with the words R8 counted on each page it names and the page's budget, which R8 otherwise states only once a
page is over it.
Exits 1 on any error, 0 otherwise, and 2 when the guide's own data cannot be read.

Tests: build/scripts/tools/check_user_guide_test.py
"""

from __future__ import annotations

import argparse
import html.parser
import json
import os
import posixpath
import re
import shutil
import subprocess
import sys
import urllib.parse
from dataclasses import dataclass

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
REGISTRY = 'src/AfterNightProcesses/app/ProcessRegistryBuiltins.cpp'
CHANNEL_ACTIONS = 'src/AfterNightProcesses/processes/ChannelActions.cpp'
ACTION_IDS = 'src/AfterNightShellCore/actions/ActionIds.h'
ACTION_CATALOGUE = 'src/AfterNightShellCore/actions/ActionCatalogue.cpp'
MENU_TREE = 'src/AfterNightShellCore/actions/MenuTree.cpp'
SETTINGS_WINDOW = 'src/AfterNightControls/controls/settings'
SETTINGS_PAGE_MENU = 'Edit > Settings...'
IMAGE_EXTENSIONS = ('.png', '.webp', '.jpg', '.jpeg', '.gif', '.svg')
CREDITS = 'Credits'

RULES = {
    'R1': 'built-site references',
    'R2': 'front matter',
    'R3': 'nav and H1',
    'R4': 'menu parity',
    'R5': 'images',
    'R6': 'credits of derived pages',
    'R7': 'shape',
    'R8': 'budget',
    'R9': 'vocabulary',
    'R10': 'pictures',
    'R11': 'image files',
    'R12': 'process keys',
    'R14': 'settings of the windows',
    'R15': 'help pages',
    'R16': 'token parity',
    'R17': 'search',
}
THEME_TOKENS = 'theme/assets/guide/css/tokens.css'

SETTINGS = 'Settings'
GOOD_TO_KNOW = 'Good to know'
PROCESS_SECTIONS = (SETTINGS, GOOD_TO_KNOW)
GOOD_TO_KNOW_MOST = 5
SETTINGS_COLUMN = 'Setting'
CREDITS_LINE = re.compile(r'(?m)^Credits: \S')
EQUATION = re.compile(r'\\\(|\\\[|\$\$')
BOLD = re.compile(r'\*\*(.+?)\*\*')
STATED_DEFAULT = re.compile(r'\bDefault \*\*(.+?)\*\*')
STATED_SWITCH = re.compile(r'\b(On|Off) by default\b')
DATA_DRAWN_KINDS = ('home', 'catalog')
TASK_ITEM = re.compile(r'^\[[ xX]\][ \t]')
# What a process page states for the website, beside the keys its schema asks for (R12).
PROCESS_KEYS = ('preview', 'sequences', 'masks', 'external', 'glance', 'derived')
# The group of data/vocabulary.yml an older page is not held to.
SPELLING = 'spelling'
# The sentences a block puts on the page, which R9 reads; a control's name, default and options are the window's own
# words.
BLOCK_PROSE = {
    'controls': ('range', 'effect', 'enabled', 'tradeoff', 'scope', 'persistence', 'note'),
    'figure': ('alt', 'caption', 'label'),
}


# What Node.js runs for R17: the search box's own script over the index a site was built with. It reads the searches as
# a JSON list and prints the addresses each finds, best first.
SEARCH_RUNNER = '''
global.window = {};
require(process.argv[1]);
const search = require(process.argv[2]);
const pages = search.prepare(window.__guideSearchIndex.entries);
const asked = JSON.parse(require("fs").readFileSync(0, "utf8"));
process.stdout.write(JSON.stringify(asked.map((query) => search.rank(pages, query).map((entry) => entry.l))));
'''
# One of a search's pages is among this many results.
SEARCH_RESULTS = 3


def check_searches(searches, guide, site, display):
    """R17: the searches of data/searches.yml against a built site. Returns its findings and a line for the summary."""
    path = os.path.join(guide, 'data', 'searches.yml')
    node = shutil.which('node')
    if node is None:
        return [], 'R17 not run: Node.js is not installed'
    asked = list(searches.pages)
    script = os.path.join(site, 'assets', 'guide', 'js', 'search.js')
    index = os.path.join(site, 'search', 'search_index.js')
    for needed in (script, index):
        if not os.path.isfile(needed):
            return [Finding(display(needed), 1, 'R17', 'the site does not have it, and its search box needs it')], \
                'searches: none run'
    done = subprocess.run([node, '-e', SEARCH_RUNNER, os.path.abspath(index), os.path.abspath(script)],
                          input=json.dumps(asked), capture_output=True, text=True, encoding='utf-8', timeout=120,
                          check=False)
    if done.returncode:
        return [Finding(display(script), 1, 'R17', 'the search cannot be run: %s' % done.stderr.strip())], \
            'searches: none run'
    lines = _read(path).split('\n')
    findings = []
    first = 0
    for search, found in zip(asked, json.loads(done.stdout)):
        wanted = [re.sub(r'\.md$', '.html', page) for page in searches.pages[search]]
        place = next((number for number, page in enumerate(found, start=1) if page in wanted), None)
        first += place == 1
        if place is None or place > SEARCH_RESULTS:
            line = next((number for number, text in enumerate(lines, start=1)
                         if text.strip().startswith(search + ':')), 1)
            findings.append(Finding(display(path), line, 'R17', '"%s" finds none of its pages among the first %d '
                                    'results (%s); it lists %s first' %
                                    (search, SEARCH_RESULTS, 'the best is number %d' % place if place else
                                     'it finds none at all', ', '.join(found[:SEARCH_RESULTS]) or 'nothing')))
    if first < searches.first:
        findings.append(Finding(display(path), 1, 'R17', '%d of the %d searches have one of their pages first, and '
                                '`first` asks for %d' % (first, len(asked), searches.first)))
    return findings, 'searches: %d of %d find their page first' % (first, len(asked))


def check_tokens(guide, website_tokens, display):
    """R16: the theme's tokens.css against the website's, line endings aside."""
    ours = os.path.join(guide, THEME_TOKENS)
    try:
        theirs_text = _read(website_tokens)
    except OSError as error:
        return [Finding(display(website_tokens), 1, 'R16', 'the website\'s tokens cannot be read: %s' % error)]
    try:
        ours_text = _read(ours)
    except OSError as error:
        return [Finding(display(ours), 1, 'R16', 'the theme\'s tokens cannot be read: %s' % error)]
    if ours_text == theirs_text:
        return []
    ours_lines, theirs_lines = ours_text.split('\n'), theirs_text.split('\n')
    line = next((number for number, (a, b) in enumerate(zip(ours_lines, theirs_lines), start=1) if a != b),
                min(len(ours_lines), len(theirs_lines)) + 1)
    return [Finding(display(ours), line, 'R16', 'differs from %s from this line; copy the website\'s file again' %
                    display(website_tokens))]

# <link> relations whose target the browser loads with the page. Every other relation names a document a reader may
# follow, so it may lead off the site.
LOADED_LINK_RELATIONS = frozenset({
    'stylesheet', 'icon', 'apple-touch-icon', 'apple-touch-icon-precomposed', 'mask-icon', 'manifest', 'preload',
    'prefetch', 'modulepreload', 'preconnect', 'dns-prefetch', 'prerender',
})
# Attributes whose URL any element loads with the page.
LOADED_ATTRIBUTES = ('src', 'poster', 'data')
SRCSET_ATTRIBUTES = ('srcset', 'imagesrcset')
FOLLOWED_TAGS = frozenset({'a', 'area'})
# Pages a web server shows at any address, whose references MkDocs writes root-relative.
SERVED_AT_ANY_ADDRESS = frozenset({'404.html'})

SCHEME = re.compile(r'^([A-Za-z][A-Za-z0-9+.-]*):')
NETWORK_SCHEMES = frozenset({'http', 'https', 'ftp', 'ws', 'wss'})
INERT_SCHEMES = frozenset({'data', 'blob', 'mailto', 'tel', 'javascript', 'about', 'sms'})
CSS_COMMENT = re.compile(r'/\*.*?\*/', re.S)
CSS_URL = re.compile(r'url\(\s*(?:"([^"]*)"|\'([^\']*)\'|([^)\s"\']*))\s*\)', re.I)
CSS_IMPORT = re.compile(r'@import\s+(?:"([^"]*)"|\'([^\']*)\')', re.I)
REFRESH_URL = re.compile(r'^\s*\d+\s*[;,]\s*url\s*=\s*[\'"]?([^\'"]+)', re.I)


@dataclass(frozen=True)
class Finding:
    path: str
    line: int
    rule: str
    message: str
    severity: str = 'error'

    def __str__(self):
        return '%s:%d: %s %s%s' % (self.path, self.line, self.rule, 'warning: ' if self.severity == 'warning' else '',
                                   self.message)


class _ExactCase:
    """Whether a site-relative path names a file, with every component spelled as the file system spells it.

    Windows and macOS open `Image.png` for `image.png`; Linux, and a web server on it, do not."""

    def __init__(self, root):
        self.root = root
        self.listings = {}

    def _listing(self, directory):
        if directory not in self.listings:
            try:
                self.listings[directory] = set(os.listdir(os.path.join(self.root, directory)))
            except OSError:
                self.listings[directory] = set()
        return self.listings[directory]

    def kind(self, relative):
        """'file', 'folder', 'case' (exists under another spelling) or None."""
        directory = ''
        parts = [part for part in relative.split('/') if part]
        for index, part in enumerate(parts):
            listing = self._listing(directory)
            if part not in listing:
                if any(name.lower() == part.lower() for name in listing):
                    return 'case'
                return None
            directory = posixpath.join(directory, part) if directory else part
            if index < len(parts) - 1 and not os.path.isdir(os.path.join(self.root, directory)):
                return None
        return 'folder' if os.path.isdir(os.path.join(self.root, directory)) else 'file'


def _line_of(text, offset):
    return text.count('\n', 0, offset) + 1


def _css_references(text):
    """(offset, url) for every url() and @import in a stylesheet, comments skipped."""
    text = CSS_COMMENT.sub(lambda match: re.sub(r'[^\n]', ' ', match.group(0)), text)
    for match in CSS_URL.finditer(text):
        yield match.start(), next(group for group in match.groups() if group is not None)
    for match in CSS_IMPORT.finditer(text):
        yield match.start(), next(group for group in match.groups() if group is not None)


def _srcset_urls(value):
    for candidate in value.split(','):
        candidate = candidate.strip()
        if candidate:
            yield candidate.split()[0]


class _Collector(html.parser.HTMLParser):
    """(line, what, url, loaded) for every reference of one HTML document."""

    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.references = []
        self._style_line = None
        self._style_text = []

    def _add(self, what, url, loaded, line=None):
        self.references.append((line or self.getpos()[0], what, url, loaded))

    def handle_starttag(self, tag, attrs):
        values = {name: (value or '') for name, value in attrs}
        for name in LOADED_ATTRIBUTES:
            if name in values:
                self._add('<%s %s>' % (tag, name), values[name], True)
        for name in SRCSET_ATTRIBUTES:
            if name in values:
                for url in _srcset_urls(values[name]):
                    self._add('<%s %s>' % (tag, name), url, True)
        for name in ('href', 'xlink:href'):
            if name not in values:
                continue
            if tag in FOLLOWED_TAGS:
                loaded = False
            elif tag == 'link':
                relations = set(values.get('rel', '').lower().split())
                loaded = bool(relations & LOADED_LINK_RELATIONS)
            else:
                loaded = True
            self._add('<%s %s>' % (tag, name), values[name], loaded)
        if 'style' in values:
            for _, url in _css_references(values['style']):
                self._add('<%s style>' % tag, url, True)
        if tag == 'meta' and values.get('http-equiv', '').lower() == 'refresh':
            match = REFRESH_URL.match(values.get('content', ''))
            if match:
                self._add('<meta refresh>', match.group(1).strip(), False)
        if tag == 'style':
            self._style_line = self.getpos()[0]
            self._style_text = []

    def handle_startendtag(self, tag, attrs):
        self.handle_starttag(tag, attrs)
        if tag == 'style':
            self._style_line = None

    def handle_data(self, data):
        if self._style_line is not None:
            self._style_text.append(data)

    def handle_endtag(self, tag):
        if tag == 'style' and self._style_line is not None:
            text = ''.join(self._style_text)
            for offset, url in _css_references(text):
                self._add('<style>', url, True, self._style_line + _line_of(text, offset) - 1)
            self._style_line = None


class _SiteCheck:
    def __init__(self, site, display):
        self.site = site
        self.display = display
        self.exact = _ExactCase(site)
        self.findings = []

    def _report(self, relative, line, message):
        self.findings.append(Finding(posixpath.join(self.display, relative), line, 'R1', message))

    def reference(self, relative, line, what, url, loaded):
        url = url.strip()
        if not url or url.startswith('#'):
            return
        scheme = SCHEME.match(url)
        if url.startswith('//') or (scheme and scheme.group(1).lower() in NETWORK_SCHEMES):
            if loaded:
                self._report(relative, line, '%s loads %s from the network' % (what, url))
            return
        if scheme:
            name = scheme.group(1).lower()
            if name == 'file':
                self._report(relative, line, '%s names %s, a file: URL that leads off the site' % (what, url))
            elif name not in INERT_SCHEMES and len(name) == 1:
                self._report(relative, line, '%s names %s, an absolute path that leads off the site' % (what, url))
            return
        path = urllib.parse.unquote(url.split('#', 1)[0].split('?', 1)[0])
        if not path:
            return
        if path.startswith('/') and relative in SERVED_AT_ANY_ADDRESS:
            resolved = posixpath.normpath(path.lstrip('/')) if path.strip('/') else 'index.html'
        elif path.startswith('/') or path.startswith('\\'):
            self._report(relative, line, '%s names %s, which is root-relative and breaks when the site is opened from '
                         'disk' % (what, url))
            return
        else:
            resolved = posixpath.normpath(posixpath.join(posixpath.dirname(relative), path))
        if resolved == '..' or resolved.startswith('../'):
            self._report(relative, line, '%s names %s, which leads outside the site' % (what, url))
            return
        kind = self.exact.kind(resolved)
        if kind == 'folder':
            self._report(relative, line, '%s names %s, a folder: a browser opened from disk lists it instead of '
                         'opening its index.html' % (what, url))
        elif kind == 'case':
            self._report(relative, line, '%s names %s, which exists only under another spelling of its case' %
                         (what, url))
        elif kind is None:
            self._report(relative, line, '%s names %s, which is not in the site' % (what, url))

    def html(self, relative, text):
        collector = _Collector()
        collector.feed(text)
        collector.close()
        for line, what, url, loaded in collector.references:
            self.reference(relative, line, what, url, loaded)
        return len(collector.references)

    def css(self, relative, text):
        count = 0
        for offset, url in _css_references(text):
            count += 1
            self.reference(relative, _line_of(text, offset), 'url()' if not text[offset] == '@' else '@import',
                           url, True)
        return count


def _read(path):
    with open(path, encoding='utf-8', errors='replace', newline='') as handle:
        return handle.read().replace('\r\n', '\n')


def check_site(site, display=None):
    """R1 over a built site: (findings, HTML documents read, stylesheets read, references read)."""
    site = os.path.abspath(site)
    check = _SiteCheck(site, display if display is not None else site.replace('\\', '/'))
    documents = stylesheets = references = 0
    for directory, folders, files in os.walk(site):
        folders.sort()
        for name in sorted(files):
            full = os.path.join(directory, name)
            relative = os.path.relpath(full, site).replace('\\', '/')
            if name.endswith('.html'):
                documents += 1
                references += check.html(relative, _read(full))
            elif name.endswith('.css'):
                stylesheets += 1
                references += check.css(relative, _read(full))
    return check.findings, documents, stylesheets, references


# An action's id, its label and its menus, as the shell core states them: `kOpen = "actionOpen"` in ActionIds.h, a
# catalogue entry `{.id = ids::kOpen, .text = "Open", ...}`, a menu's items `constexpr MenuItem kFileItems[] = {...};`
# and the menu `{"menuFile", "File", <varies>, <tear-off>, kFileItems}`.
_ACTION_ID = re.compile(r'\bconstexpr\s+std::string_view\s+(k[A-Za-z0-9_]+)\s*=\s*"(action[A-Za-z0-9_]+)"\s*;')
_ACTION_SPEC = re.compile(r'\{\s*\.id\s*=\s*ids::(k[A-Za-z0-9_]+)\s*,\s*\.text\s*=\s*"([^"]*)"')
_MENU_ITEMS = re.compile(r'(?s)\bconstexpr\s+MenuItem\s+(k[A-Za-z0-9_]+)\[\]\s*=\s*\{(.*?)\n\};')
_MENU_ITEM = re.compile(
    r'\{\s*MenuItemKind::(Action|Menu|Separator)\s*,\s*(?:ids::(k[A-Za-z0-9_]+)|"(menu[A-Za-z0-9_]+)"|\{\})\s*\}')
_MENU_NODE = re.compile(
    r'\{\s*"(menu[A-Za-z0-9_]+)"\s*,\s*"([^"]*)"\s*,\s*(?:true|false)\s*,\s*(?:true|false)\s*,\s*'
    r'(k[A-Za-z0-9_]+|\{\})\s*\}')
_REGISTRATION = re.compile(
    r'(?ms)^\s+AN_REGISTER_(PROCESS_(?:SINGLE|TOPLEVEL|NON_INTERACTIVE)|IMAGE_OPERATION)\((.*?)\);')
# The registry's walk over the table of channel and conversion commands, `for (... : channelActions())`, which registers
# a non-interactive command for each row; and a row's action, the first text of `extract("action...", ...)` or
# `convert("action...", ...)`, or a row's `.action = "action..."`.
_CHANNEL_WALK = re.compile(r'\bfor\s*\([^;{}()]*:\s*(?:\w+::)*channelActions\(\)\s*\)')
_CHANNEL_TABLE = re.compile(r'(?s)\bkActions\s*\{(.*?)\n\};')
_CHANNEL_ROW = re.compile(r'(?:\b(?:extract|convert)\(\s*|\.action\s*=\s*)"(action[A-Za-z0-9_]+)"')
_ACTION_NAME = re.compile(r'\b(action[A-Za-z0-9_]+)\b')
_HELP_TABLE = re.compile(r'(?s)\bkHelpPages\[\]\s*=\s*\{(.*?)\n\};')
_HELP_ROW = re.compile(r'\{\s*"(action[A-Za-z0-9_]+)"\s*,\s*"([^"]*)"\s*\}')
_HELP_DEFAULT = re.compile(r'\bkNonInteractiveHelpPage\s*=\s*"([^"]*)"')
_BUILT_PAGE = re.compile(r'(?:[A-Za-z0-9_-]+/)*[A-Za-z0-9_-]+\.html')
PROCESS_MENU = 'menuProcess'
NON_INTERACTIVE_CATEGORY = 'kCategoryNonInteractive'


class ProductMenus:
    """The application's menus as the shell core's menu tree and action catalogue declare them, and the actions its
    process registry registers.

    A menu path is the titles from the menu bar down, then the action's label, joined by " > ", the `&` of a mnemonic
    dropped: `Process > Intensity Transformations > Histogram Transformation`."""

    def __init__(self, repo):
        ids_text = _read(os.path.join(repo, ACTION_IDS))
        catalogue_text = _read(os.path.join(repo, ACTION_CATALOGUE))
        tree_text = _read(os.path.join(repo, MENU_TREE))
        registry_text = _read(os.path.join(repo, REGISTRY))
        names = {match.group(1): match.group(2) for match in _ACTION_ID.finditer(ids_text)}
        self.labels = {names[match.group(1)]: match.group(2).replace('&', '')
                       for match in _ACTION_SPEC.finditer(catalogue_text) if match.group(1) in names}
        # Each menu's items: (kind, the action's object name or the submenu's, where the item is written).
        items = {}
        for array in _MENU_ITEMS.finditer(tree_text):
            items[array.group(1)] = [
                (item.group(1), names.get(item.group(2)) if item.group(2) else item.group(3), array.start(2) + item.start())
                for item in _MENU_ITEM.finditer(array.group(2))]
        self.titles = {}
        self.placements = {}
        # A menu among another's items is its submenu; a menu among no menu's items is a menu of the menu bar.
        self.parents = {}
        for node in _MENU_NODE.finditer(tree_text):
            menu, title, array = node.groups()
            self.titles[menu] = title.replace('&', '')
            for kind, target, offset in items.get(array, []):
                if kind == 'Action' and target:
                    self.placements.setdefault(target, []).append((menu, _line_of(tree_text, offset)))
                elif kind == 'Menu' and target:
                    self.parents.setdefault(target, []).append(menu)
        # The actions registered in the non-interactive category: the channel and conversion commands, the image
        # operations, and a process registered under it by name.
        self.non_interactive = set()
        # What the sources state that cannot be read as registrations: (file, line, message).
        self.problems = []
        # (where the registry registers it, its place among the rows of one walk, action, the file declaring it, line)
        found = []
        for match in _REGISTRATION.finditer(registry_text):
            action = _ACTION_NAME.search(match.group(2))
            if action:
                found.append((match.start(), 0, action.group(1), REGISTRY, _line_of(registry_text, match.start(2))))
                if (not match.group(1).startswith('PROCESS_') or
                        match.group(2).split(',')[0].strip() == NON_INTERACTIVE_CATEGORY):
                    self.non_interactive.add(action.group(1))
        walk = _CHANNEL_WALK.search(registry_text)
        if walk:
            # Each row is registered where the registry walks the table, and is declared on its own line of the table.
            table_text = _read(os.path.join(repo, CHANNEL_ACTIONS))
            table = _CHANNEL_TABLE.search(table_text)
            rows = [(row.group(1), _line_of(table_text, table.start(1) + row.start()))
                    for row in _CHANNEL_ROW.finditer(table.group(1))] if table else []
            if not rows:
                self.problems.append((REGISTRY, _line_of(registry_text, walk.start()),
                                      'the registry registers a command for each row of `channelActions()`, and %s '
                                      'has no row the check reads (`kActions{...};`, a row '
                                      '`extract("action...", ...)`, `convert("action...", ...)` or '
                                      '`.action = "action..."`)' % CHANNEL_ACTIONS))
            for index, (action, line) in enumerate(rows):
                found.append((walk.start(), index, action, CHANNEL_ACTIONS, line))
                self.non_interactive.add(action)
        # The registered actions, in the order the registry registers them: (action, the file declaring it, its line).
        self.registered = [(action, path, line)
                           for _, _, action, path, line in sorted(found, key=lambda item: item[:2])]
        # The help table: (action, page, line) for each row, and (page, line) of the non-interactive operations' page.
        self.help_rows = None
        table = _HELP_TABLE.search(registry_text)
        if table:
            self.help_rows = [(row.group(1), row.group(2), _line_of(registry_text, table.start(1) + row.start()))
                              for row in _HELP_ROW.finditer(table.group(1))]
        default = _HELP_DEFAULT.search(registry_text)
        self.non_interactive_help = (default.group(1), _line_of(registry_text, default.start(1))) if default else None

    def _menu_trails(self, menu, seen=()):
        """Every list of menu ids from the menu bar down to a menu."""
        parents = [parent for parent in self.parents.get(menu, []) if parent not in seen]
        if not parents:
            return [[menu]]
        return [trail + [menu] for parent in parents for trail in self._menu_trails(parent, seen + (menu,))]

    def placements_of(self, action):
        """(menu path, the ids of the menus above it, menu tree line) for every place an action sits."""
        found = []
        for menu, line in self.placements.get(action, []):
            for trail in self._menu_trails(menu):
                titles = [self.titles.get(item, item) for item in trail]
                found.append((' > '.join(titles + [self.labels.get(action, action)]), trail, line))
        return found

    def existing_paths(self):
        """Every menu path an application menu or action has: each action's path and every menu above it."""
        paths = set()
        for action in self.placements:
            for path, _, _ in self.placements_of(action):
                parts = path.split(' > ')
                for end in range(1, len(parts) + 1):
                    paths.add(' > '.join(parts[:end]))
        return paths

    def process_menu_actions(self):
        """(action, menu tree line) for every action the Process menu holds, at any depth."""
        found = {}
        for action in self.placements:
            for _, trail, line in self.placements_of(action):
                if trail[0] == PROCESS_MENU:
                    found.setdefault(action, line)
        return sorted(found.items())


def _covered(path, page_paths):
    return any(path == menu or path.startswith(menu + ' > ') for menu in page_paths)


def windows_of(product, inventory, menus, every_pages_menus):
    """The inventories of the windows a page whose `menu` paths are `menus` describes, in the order the application
    registers them: the windows those paths reach that no page's paths name more exactly."""
    found = []
    for action, _, _ in product.registered:
        if action not in inventory:
            continue
        places = [place for place, _, _ in product.placements_of(action)]
        own = _closeness(places, menus)
        if own and own == max(_closeness(places, other) for other in every_pages_menus):
            found.append(inventory[action])
    return found


def guide_menus(model, docs, pages):
    """The `menu` paths every page of `pages` states, by page."""
    menus = {}
    for relative in pages:
        front = model.split_front_matter(model.read_text(os.path.join(docs, relative)))
        if front.meta:
            menus[relative] = model.menu_paths(front.meta)
    return menus


def _closeness(places, menus):
    """How exactly a page's `menu` paths name an action that sits at `places`: the length of the longest path that
    covers one of them, and 0 when none does."""
    return max((len(menu.split(' > ')) for menu in menus if _covered_by(places, menu)), default=0)


def _covered_by(places, menu):
    return any(_covered(place, (menu,)) for place in places)


def _article(kind):
    return ('an %s' if kind[:1] in 'aeiou' else 'a %s') % kind


def _count(count, singular, plural=None):
    return '%d %s' % (count, singular if count == 1 else plural or singular + 's')


def _meta_prose(meta):
    """(key, text) for every sentence a page's front matter puts on the page."""
    def texts(value):
        if isinstance(value, str):
            if '.md' not in value:     # a page the home page links, by its path
                yield value
        elif isinstance(value, list):
            for item in value:
                yield from texts(item)
        elif isinstance(value, dict):
            for item in value.values():
                yield from texts(item)

    for key in ('summary', 'external', 'glance', 'needs', 'starts', 'wants', 'more'):
        for text in texts(meta.get(key)):
            yield key, text


class _Writing:
    """One page held to the style guide: R7-R10, R12 and R14."""

    def __init__(self, check, relative, path, front):
        model = check.model
        self.check = check
        self.model = model
        self.limits = check.limits
        self.relative = relative
        self.path = path
        self.front = front
        self.meta = front.meta
        self.kind = front.meta['kind']
        self.lines = model.prose_lines(front.body, front.body_line)
        self.headings = model.headings(self.lines)
        self.sections = [heading for heading in self.headings if heading.level == 2]
        self.fences = model.fence_blocks(front.body, front.body_line)
        title = next((heading for heading in self.headings if heading.level == 1), None)
        self.top = title.line if title else front.body_line

    def report(self, rule, line, message):
        self.check.report(rule, self.path, line, message)

    def run(self):
        self.check_boxes()
        self.check_vocabulary()
        if self.kind in DATA_DRAWN_KINDS:
            self.check_nothing_below_the_title()
        elif self.model.is_older(self.meta):
            self.check_controls()
        else:
            self.check_shape()
            self.check_budget()
            self.check_pictures()
            self.check_process_keys()
            self.check_settings()

    # --- Reading the page ---

    def section(self, *titles):
        return next((heading for heading in self.sections if heading.title in titles), None)

    def under(self, heading):
        """The lines of a heading's section, its subsections included."""
        return self.model.section_lines(self.lines, self.headings, heading)

    def before_sections(self):
        """The lines between the title and the first `##`."""
        first = self.sections[0].line if self.sections else None
        return [(number, text) for number, text in self.lines
                if number > self.top and (first is None or number < first)]

    # --- R7: shape ---

    def check_boxes(self):
        for line, text in self.model.bullets(self.lines) + self.model.ordered_items(self.lines):
            if TASK_ITEM.match(text):
                self.report('R7', line, 'a box to tick (`[ ]`) keeps nothing a reader does; write the item without it')

    def check_nothing_below_the_title(self):
        visible = re.sub(r'(?s)<!--.*?-->', lambda match: re.sub(r'[^\n]', ' ', match.group(0)), self.front.body)
        for number, text in enumerate(visible.split('\n'), start=self.front.body_line):
            if number > self.top and text.strip():
                self.report('R7', number, 'the %s page is drawn from its front matter; it has nothing below its H1' %
                            ('home' if self.kind == 'home' else 'catalog'))
                return

    def check_shape(self):
        if not self.model.opening(self.front.body):
            self.report('R7', self.top, 'the page opens with a sentence that says what it is for, right under its title')
        fenced = [line for _, line, _ in self.fences]
        for heading in self.headings:
            if heading.level > 3:
                self.report('R7', heading.line, '"%s" is a heading of level %d; a page has `##` sections, and `###` '
                            'headings in them' % (heading.title, heading.level))
            elif heading.level > 1:
                lines = self.under(heading)
                if not any(text.strip() for _, text in lines) and not any(number in fenced for number, _ in lines):
                    self.report('R7', heading.line, '"%s" is an empty section; leave it out' % heading.title)
        for number, text in enumerate(self.front.body.split('\n'), start=self.front.body_line):
            if EQUATION.search(text) and not any(line <= number <= line + source.count('\n') + 2
                                                 for _, line, source in self.fences):
                self.report('R7', number, 'the page has an equation; say what the reader sees change instead')
        if self.kind == 'process':
            self._check_process_shape()

    def _check_process_shape(self):
        if not self.model.ordered_items(self.before_sections()):
            self.report('R7', self.top, 'the page has no steps; a process page has them in an ordered list before its '
                        'first section')
        met = []
        for heading in self.headings:
            if heading.level == 2:
                if heading.title not in PROCESS_SECTIONS:
                    self.report('R7', heading.line, '`## %s` is no section of a process page; it has `## %s` and '
                                '`## %s`' % ((heading.title,) + PROCESS_SECTIONS))
                elif heading.title in met or (heading.title == SETTINGS and GOOD_TO_KNOW in met):
                    self.report('R7', heading.line, 'a process page has `## %s` and then `## %s`, each once' %
                                PROCESS_SECTIONS)
                met.append(heading.title)
            elif heading.level == 3 and met and met[-1] == GOOD_TO_KNOW:
                self.report('R7', heading.line, '`### %s` is under `## %s`, which is a list' %
                            (heading.title, GOOD_TO_KNOW))
        good = self.section(GOOD_TO_KNOW)
        if good:
            found = len(self.model.bullets(self.under(good)))
            if not 1 <= found <= GOOD_TO_KNOW_MOST:
                self.report('R7', good.line, '`## %s` has %s; it is a list of at most %d' %
                            (GOOD_TO_KNOW, _count(found, 'bullet'), GOOD_TO_KNOW_MOST))

    # --- R8: budget ---

    def check_budget(self):
        model = self.model
        words = model.count_words('\n'.join(text for _, text in self.lines))
        for language, _, source in self.fences:
            words += model.count_words(source) if language != 'figure' else sum(
                model.count_words(text) for _, _, text in model.block_texts(source, ('caption', 'label')))
        limit = self.limits.of(self.relative)
        self.check.word_counts[self.relative] = (words, limit)
        if words > limit:
            self.report('R8', self.top, 'the page shows %d words, over its budget of %d' % (words, limit))

    # --- R9: vocabulary ---

    def check_vocabulary(self):
        model = self.model
        said = [(number, model.without_addresses(text)) for number, text in self.lines]
        said += [(self.front.key_lines.get(key, 1), text) for key, text in _meta_prose(self.meta)]
        for language, line, source in self.fences:
            said += [(line + offset, text) for offset, _, text in model.block_texts(source,
                                                                                    BLOCK_PROSE.get(language, ()))]
        # A comment says nothing to the reader: it is a note for the page's authors, which a page does not carry. The
        # lines of a fenced block are empty here, so a comment shown as code is not one.
        for (number, text), written in zip(self.lines, self.front.body.split('\n')):
            if '<!--' in written and text:
                self.report('R9', number, 'the page has an HTML comment; a page carries no note for its authors')
        allowances = [allowance for allowance in self.check.vocabulary.allow if allowance.page == self.relative]
        older = model.is_older(self.meta)
        for number, text in said:
            plain = model.without_code_spans(text)
            allowed = []
            for allowance in allowances:
                start = text.find(allowance.text)
                while start >= 0:
                    allowed.append((start, start + len(allowance.text)))
                    self.check.used_allowances.add(allowance)
                    start = text.find(allowance.text, start + 1)
            reported = []  # one finding for one word, whichever pattern finds it first
            for pattern in self.check.vocabulary.patterns:
                if older and pattern.group == SPELLING:
                    continue
                for match in pattern.regex.finditer(text if pattern.code else plain):
                    if any(start <= match.start() and match.end() <= end for start, end in allowed) \
                            or any(match.start() < end and start < match.end() for start, end in reported):
                        continue
                    reported.append((match.start(), match.end()))
                    self.report('R9', number, 'says "%s": %s' % (match.group(0), pattern.why))

    # --- R10: pictures ---

    def check_pictures(self):
        model = self.model
        for line, _ in model.inline_images(self.front.body, self.front.body_line):
            self.report('R10', line, 'the picture is not in a `figure` block, which lays it out at its size')
        figures = [(line, model.read_figure(source)) for name, line, source in self.fences if name == 'figure']
        figures = [(line, figure) for line, figure in figures if figure is not None]
        for line, figure in figures:
            if any(not image['alt'] for image in figure['images']):
                self.report('R10', line, 'the figure has a picture without `alt`; describe it for a reader who '
                            'cannot see it')
        if self.kind == 'process':
            first = self.sections[0].line if self.sections else None
            opening = [figure for line, figure in figures if first is None or line < first]
            if len(opening) != 1 or opening[0]['pair']:
                self.report('R10', self.top, 'a process page has one picture of its window before its first section; '
                            'this one has %s there' % ('a before-and-after pair' if len(opening) == 1 else
                                                       _count(len(opening), 'figure')))

    # --- R12: the keys of a process page ---

    def check_process_keys(self):
        if self.kind != 'process':
            return
        for key in PROCESS_KEYS:
            if key not in self.meta:
                self.report('R12', self.front.key_lines.get('kind', 1), 'a process page states `%s`' % key)
        glance = self.meta.get('glance')
        if isinstance(glance, dict) and 'state' not in glance:
            self.report('R12', self.front.key_lines.get('glance', 1), '`glance` states no `state`, the image the '
                        'process suits')

    # --- R14: the names of a page against its windows ---

    def _settings_rows(self):
        """(line, names cell, text cell, the `###` heading above or None) of each row of the tables of settings."""
        rows = []
        for line, header, body in self.model.tables(self.lines):
            if header[0] != SETTINGS_COLUMN or len(header) != 2:
                continue
            above = [heading for heading in self.headings if heading.line < line]
            group = above[-1].title if above and above[-1].level == 3 else None
            rows += [(number, cells[0], cells[1], group) for number, cells in body if len(cells) == 2]
        return rows

    def check_settings(self):
        if self.kind != 'process':
            if SETTINGS_PAGE_MENU in self.model.menu_paths(self.meta):
                self._check_settings_window()
            return
        windows = self.windows()
        if not windows:
            return  # a page of actions that open no window
        self.check.held_windows.update(window.id for window in windows)
        controls = [(window, control) for window in windows for control in window.controls]
        labels = {}
        for window, control in controls:
            labels.setdefault(_plain_label(control.label), []).append((window, control))
        # What a window shows a name of beside its controls: their choices and the titles of their tabs and groups.
        others = {option for _, control in controls for option in control.options or ()}
        others |= {group for _, control in controls for group in control.groups}
        names = ' and '.join('"%s"' % window.name for window in windows)
        named = set()
        for number, cell, text, group in self._settings_rows():
            found = []
            for name in _names(cell, labels):
                matches = labels.get(name, [])
                inside = [match for match in matches if any(_is_group(title, group) for title in match[1].groups)]
                found += inside or matches
                if not matches and not text.startswith('Shows '):
                    self.report('R14', number, '"%s" is no control of the window %s%s' %
                                (name, names, _near_name(name, labels)))
            named.update((window.id, control.index) for window, control in found)
            if found:
                self._check_row(number, text, [control for _, control in found], names, labels, others)
        bold = {_plain_label(name) for _, text in self.lines for name in BOLD.findall(text)}
        ignores = [dict(entry, used=False) for entry in self.meta.get('controls_ignore') or []
                   if isinstance(entry, dict)]
        listed = {control.label for window, control in controls if (window.id, control.index) in named} | bold
        for window, control in controls:
            if (window.id, control.index) in named or control.shared or _plain_label(control.label) in bold \
                    or control.label in self.limits.every_process or (control.groups and control.groups[-1] in listed):
                continue
            excuses = [entry for entry in ignores if entry.get('label') == control.label
                       and entry.get('object', control.object) == control.object]
            for entry in excuses:
                entry['used'] = True
            if not excuses:
                self.report('R14', self.top, 'the window "%s" has the %s "%s"%s, which the page does not name; name it, '
                            'or put it in `controls_ignore` with the reason' %
                            (window.name, _KIND_WORDS[control.kind], control.label, _whereabouts(window, control)))
        self._report_unused(ignores, 'the page\'s windows do not have it, or the page names it')

    def _check_row(self, number, text, controls, names, labels, others):
        """The names and the default a row's text states, against the controls the row is of."""
        for name in BOLD.findall(STATED_DEFAULT.sub('', self.model.without_links(text))):
            if ' > ' not in name and _plain_label(name) not in labels and name not in others \
                    and name not in self.limits.every_process:
                self.report('R14', number, 'the text names "%s", which is no control, choice or tab of the window %s%s' %
                            (name, names, _near_name(name, set(labels) | others)))
        for name in STATED_DEFAULT.findall(text) + STATED_SWITCH.findall(text):
            defaults = [control.default for control in controls if control.default is not None]
            if defaults and not any(name == default or _same_text_number(name, default) for default in defaults):
                self.report('R14', number, 'the text says the default is "%s", and the window opens with "%s"' %
                            (name, '", "'.join(defaults)))

    def _check_settings_window(self):
        """The names of the Settings page against the texts its window's sources hold."""
        texts = self.check.settings_texts()
        if not texts:
            return
        for number, cell, text, _ in self._settings_rows():
            stated = [re.sub(r' \([^()]*\)$', '', name) for name in _names(cell, texts)]
            for name in stated + BOLD.findall(self.model.without_links(text)):
                if name not in texts:
                    self.report('R14', number, '"%s" is no text of the Settings window (%s)%s' %
                                (name, SETTINGS_WINDOW, _near_name(name, texts)))

    def _report_unused(self, ignores, why):
        for entry in ignores:
            if not entry['used']:
                self.check.report('R14', self.path, self.front.key_lines.get('controls_ignore', 1), '`controls_ignore` '
                                  'names "%s", which excuses no control: %s; remove the entry' %
                                  (entry.get('label'), why), 'warning')

    # --- R14: the `controls` blocks of the older pages against the windows' inventory ---

    def windows(self):
        """The inventories of the windows the page describes, in the order the application registers them: the
        windows its `menu` reaches that no other page's `menu` names more exactly. A page that names a submenu has
        the windows under it that have no page of their own."""
        product, inventory = self.check.product, self.check.inventory
        if product is None or not inventory:
            return []
        return windows_of(product, inventory, self.model.menu_paths(self.meta), self.check.all_menus().values())

    def check_controls(self):
        if self.kind == 'interface':
            self.check_shell_controls()
            return
        if self.kind != 'process':
            return
        windows = self.windows()
        if not windows:
            return  # a page of actions that open no window
        heading = self.section('Controls')
        anchor = heading.line if heading else self.top
        blocks = []
        for name, line, source in self.fences:
            if name == 'controls':
                block = self.model.read_controls(source)
                if block is None:
                    self.report('R14', line, 'the `controls` block is not a list of controls, so the page cannot be '
                                'held to its window; the build says what is wrong with it')
                    return
                blocks.append((line, block))
        if not blocks:
            self.report('R14', anchor, 'the page has no `controls` block of its window')
            return
        self.check.held_windows.update(window.id for window in windows)
        matched = {window.id: {} for window in windows}   # the place of a control in its window -> (line, name)
        # The controls a finding about a block already speaks of, which are not then reported as unlisted too.
        spoken_of = {window.id: set() for window in windows}
        described = set()
        for line, block in blocks:
            if block['window'] is None and len(windows) > 1:
                self.report('R14', line, 'the page describes %d windows (%s); the block says which one it is of with '
                            '`window`' % (len(windows), ', '.join('"%s"' % window.name for window in windows)))
                continue
            target = _block_target(block['window'], windows)
            if target is None:
                continue  # a window the inventory does not have: a dialog one of the window's buttons opens
            window, group = target
            described.add(window.id)
            for entry in block['controls']:
                # A readout is what the window shows, not a control: the inventory has none to hold it to.
                if entry['name'] and entry['kind'] != 'readout':
                    self._check_control(window, group, entry, line + entry['line'], matched[window.id],
                                        spoken_of[window.id])
        ignores = [dict(entry, used=False) for entry in self.meta.get('controls_ignore') or []
                   if isinstance(entry, dict)]
        for window in windows:
            if window.id not in described:
                self.report('R14', anchor, 'no `controls` block is of the window "%s"; a block of it states no '
                            '`window`, or the window\'s title, or the title of a tab or a group in it' % window.name)
                continue
            for control in window.controls:
                if control.index in matched[window.id] or control.index in spoken_of[window.id] or control.shared:
                    continue
                excuses = [entry for entry in ignores if entry.get('label') == control.label
                           and entry.get('object', control.object) == control.object]
                for entry in excuses:
                    entry['used'] = True
                if not excuses:
                    self.report('R14', anchor, 'the window "%s" has the %s "%s"%s, which no `controls` block lists; '
                                'document it, or name it in `controls_ignore` with the reason' %
                                (window.name, _KIND_WORDS[control.kind], control.label, _whereabouts(window, control)))
            self._check_order(window, matched[window.id])
        self._report_unused(ignores, 'the page\'s windows do not have it, or its blocks list it')

    def check_shell_controls(self):
        """An interface page's blocks against the parts of the shell they name: each control a block lists is in its
        part as the block says it; which of a part's controls the page lists or excuses is kept, so that the whole
        guide can be held to every part once every page is read."""
        parts = list(self.check.shell.values())
        if not parts:
            return
        described = []
        matched = {part.id: {} for part in parts}
        spoken_of = {part.id: set() for part in parts}
        for name, line, source in self.fences:
            if name != 'controls':
                continue
            block = self.model.read_controls(source)
            if block is None or block['window'] is None:
                continue  # the build reports a block it cannot read; one that names no part is of another window
            target = _block_target(block['window'], parts)
            if target is None:
                continue  # a window the shell's record does not hold: a dialog, a page of the Settings
            part, group = target
            if part not in described:
                described.append(part)
            self.check.shell_described.setdefault(part.id, (self.path, line))
            for entry in block['controls']:
                if entry['name'] and entry['kind'] != 'readout':
                    self._check_control(part, group, entry, line + entry['line'], matched[part.id],
                                        spoken_of[part.id])
        ignores = [dict(entry, used=False) for entry in self.meta.get('controls_ignore') or []
                   if isinstance(entry, dict)]
        for part in described:
            listed = self.check.shell_listed.setdefault(part.id, set())
            listed.update(matched[part.id])
            listed.update(spoken_of[part.id])
            for control in part.controls:
                if control.index in matched[part.id]:
                    continue
                excuses = [entry for entry in ignores if entry.get('label') == control.label
                           and entry.get('object', control.object) == control.object]
                for entry in excuses:
                    entry['used'] = True
                if excuses:
                    listed.add(control.index)
            self._check_order(part, matched[part.id])
        self._report_unused(ignores, 'the parts of the shell the page describes do not have it, or its blocks list it')

    def _check_control(self, window, group, entry, line, matched, spoken_of):
        name = entry['name']
        if entry['object']:
            found = [control for control in window.controls if control.object == entry['object']]
            if not found:
                self.report('R14', line, '"%s" states `object: %s`, and the window "%s" has no control of that '
                            'object name' % (name, entry['object'], window.name))
                return
            control = next((control for control in found if control.index not in matched), found[0])
            # A control is called by its label; one the window gives no caption is the writer's to name.
            if control.label != name and control.label != control.object:
                self.report('R14', line, '"%s" states `object: %s`, which the window "%s" labels "%s"; a control is '
                            'called by its label' % (name, entry['object'], window.name, control.label))
                matched[control.index] = (line, name)
                return
        else:
            found = [control for control in window.controls
                     if control.label == name and (group is None or group in control.groups)]
            if not found:
                self.report('R14', line, '"%s" is no control of %s%s' %
                            (name, 'the window "%s"' % window.name if group is None else
                             '"%s" in the window "%s"' % (group, window.name), _near_miss(window, name, group)))
                spoken_of.update(control.index for control in window.controls
                                 if control.label.lower() == name.lower())
                return
            if len(found) > 1:
                spoken_of.update(control.index for control in found)
                objects = [control.object for control in found if control.object]
                self.report('R14', line, 'the window "%s" has %d controls labelled "%s"%s; %s' %
                            (window.name, len(found), name, ' under "%s"' % group if group else '',
                             'say which one this is with `object`: %s' % ', '.join(objects)
                             if len(objects) == len(found) else
                             'put each in a block of its own tab or group, or name the rest in `controls_ignore`'))
                return
            control = found[0]
        if control.index in matched:
            self.report('R14', line, '"%s" is the control "%s" of line %d again' %
                        (name, matched[control.index][1], matched[control.index][0]))
            return
        matched[control.index] = (line, name)
        if entry['kind'] and entry['kind'] != control.kind:
            self.report('R14', line, '"%s" is %s in the window%s, and the block says `kind: %s`' %
                        (name, _article(_KIND_WORDS[control.kind]),
                         ', which moves with a slider beside it' if control.slider else '', entry['kind']))
            return
        # A list the window opens empty is filled from what is installed or open: its choices are the writer's to say.
        empty_list = control.options is not None and not control.options
        if control.default is not None and entry['default'] is not None and entry['default'] != control.default \
                and not empty_list:
            self.report('R14', line, '"%s" opens with "%s" in the window, and the block says `default: "%s"`' %
                        (name, control.default, entry['default']))
        for key in self.model.UI_NUMBERS:
            if key not in control.numbers:
                continue
            stated = entry['widget'].get(key)
            if stated is None:
                self.report('R14', line, '"%s": the window has `%s` %s, and the block\'s `widget` does not state it' %
                            (name, key, _number_text(control.numbers[key])))
            elif not _same_number(stated, control.numbers[key]):
                self.report('R14', line, '"%s": `widget.%s` is %s, and the window has %s' %
                            (name, key, stated.strip(), _number_text(control.numbers[key])))
        if control.options and entry['options'] is not None and entry['options'] != list(control.options):
            self.report('R14', line, '"%s": its `options` are not the window\'s: %s' %
                        (name, _options_difference(entry['options'], list(control.options))))

    def _check_order(self, window, matched):
        """A warning for the first control the page lists before one the window shows earlier."""
        last = None
        for index, (line, name) in sorted(matched.items(), key=lambda item: item[1][0]):
            if last is not None and index < last[0]:
                self.check.report('R14', self.path, line, '"%s" comes before "%s" in the window "%s", and after it on '
                                  'the page; the blocks follow the window\'s order' % (name, last[1], window.name),
                                  'warning')
                return
            last = (index, name)


_KIND_WORDS = {
    'spinbox': 'spin box', 'slider': 'slider', 'combo': 'combo box', 'check': 'check box', 'radio': 'set of radio '
    'buttons', 'toolbutton': 'toolbar button', 'button': 'button', 'field': 'text field', 'action': 'menu action',
}


def _plain_label(label):
    """A control's label as a page writes it: a label before a box ends with a colon, and its name does not."""
    return label[:-1] if label.endswith(':') else label


def _names(cell, known):
    """The names a cell of the first column lists, parted by commas; a label that holds a comma is one name."""
    parts = [part.strip() for part in cell.replace('\\|', '|').split(', ')]
    names = []
    while parts:
        length = next((count for count in range(len(parts), 1, -1) if ', '.join(parts[:count]) in known), 1)
        names.append(', '.join(parts[:length]))
        parts = parts[length:]
    return names


def _is_group(title, heading):
    """Whether a `###` heading is the title of a tab or a group: a group that sums up its settings has them after a
    colon."""
    return heading is not None and (title == heading or title.startswith(heading + ':'))


def _near_name(name, known):
    """The name as the window writes it, when only its capitals differ."""
    spelled = sorted(other for other in known if other.lower() == name.lower() and other != name)
    return '; the window has "%s"' % spelled[0] if spelled else ''


def _same_text_number(one, other):
    try:
        return float(one) == float(other)
    except ValueError:
        return False


def _block_target(name, windows):
    """What a block named `name` is of: (window, None) for a window by its title or for the page's one window when
    the block has no name, (window, group) for the title of a tab or a group in a window; None for another window."""
    if name is None:
        return windows[0], None
    for window in windows:
        if name == window.name:
            return window, None
    for window in windows:
        if any(name in control.groups for control in window.controls):
            return window, name
    return None


def _whereabouts(window, control):
    """Where a control sits and how to name it, for a message: its group, and its object when its label repeats."""
    parts = []
    if control.group:
        parts.append('under "%s"' % control.group)
    if control.object and sum(1 for other in window.controls if other.label == control.label) > 1:
        parts.append('object `%s`' % control.object)
    return ' (%s)' % ', '.join(parts) if parts else ''


def _near_miss(window, name, group):
    """What a name the window lacks may have meant: the same label under another group, or in another case."""
    elsewhere = sorted({control.group for control in window.controls if control.label == name and control.group})
    if group is not None and elsewhere:
        return '; the window has it under %s' % ', '.join('"%s"' % place for place in elsewhere)
    spelled = sorted({control.label for control in window.controls if control.label.lower() == name.lower()})
    if spelled:
        return '; the window labels it "%s"' % spelled[0]
    return ''


def _number_text(number):
    return ('%d' % number) if float(number).is_integer() and abs(number) < 1e15 else ('%.12g' % number)


def _same_number(stated, number):
    try:
        value = float(stated.strip())
    except ValueError:
        return False
    return abs(value - number) <= 1e-9 * max(1.0, abs(number))


def _options_difference(stated, recorded):
    missing = [option for option in recorded if option not in stated]
    extra = [option for option in stated if option not in recorded]
    if missing:
        return 'the window also has %s' % ', '.join('"%s"' % option for option in missing)
    if extra:
        return 'the window has no %s' % ', '.join('"%s"' % option for option in extra)
    return 'the window lists them as %s' % ', '.join(recorded)


class _GuideCheck:
    def __init__(self, model, repo, guide, display):
        self.model = model
        self.repo = repo
        self.guide = guide
        self.display = display
        self.findings = []
        self.config = model.load_config(guide)
        self.docs = model.docs_dir(guide, self.config)
        self.limits = model.load_limits(guide)
        self.vocabulary = model.load_vocabulary(guide)
        self.searches = model.load_searches(guide)
        self.inventory = model.load_ui_inventory(guide)
        self.shell = model.load_shell_inventory(guide)
        self.shell_menus = model.load_shell_menus(guide)
        self.product = None            # the application's menus, once read
        self.held_windows = set()      # the ids of the windows whose inventory a page was held to
        self.shell_described = {}      # part id -> (path, line) of the first block of an interface page that names it
        self.shell_listed = {}         # part id -> the places of its controls some interface page lists or excuses
        self._menus = None
        self.nav = model.nav_entries(self.config)
        self.exact = _ExactCase(self.docs)
        self.pages = {}
        self.shown = {}                # image -> [the pages that show it]
        self.owed = []                 # (page, line, url) of every picture a figure block says is not yet taken
        self.refuse_owed = False       # a release asks for every picture: an owed one is then an R5 error
        self.used_allowances = set()
        self.word_counts = {}          # page -> (the words R8 counted, its budget)
        self._settings_texts = None
        self.help_summary = None       # what R15 read of the help table, once it has

    def report(self, rule, path, line, message, severity='error'):
        self.findings.append(Finding(self.display(path), line, rule, message, severity))

    def page_path(self, relative):
        return os.path.join(self.docs, relative)

    def all_menus(self):
        """The `menu` paths of every page of the guide, by page, whichever pages are being checked."""
        if self._menus is None:
            self._menus = guide_menus(self.model, self.docs, self.all_pages())
        return self._menus

    def all_pages(self):
        found = []
        for directory, folders, files in os.walk(self.docs):
            folders.sort()
            for name in sorted(files):
                if name.endswith('.md'):
                    found.append(os.path.relpath(os.path.join(directory, name), self.docs).replace('\\', '/'))
        return found

    def resolve_page(self, given):
        """A page named on the command line, as a path relative to the docs folder, or None."""
        for candidate in (os.path.join(self.docs, given), os.path.abspath(given)):
            try:
                relative = os.path.relpath(os.path.abspath(candidate), self.docs).replace('\\', '/')
            except ValueError:
                continue  # another drive than the docs folder's
            if not relative.startswith('../') and os.path.isfile(candidate):
                return relative
        return None

    def check_page(self, relative, product, product_paths):
        model = self.model
        path = self.page_path(relative)
        text = model.read_text(path)
        front = model.split_front_matter(text)
        self.pages[relative] = front
        nav_paths = {entry.path for entry in self.nav}
        # R2: front matter.
        if not front.present:
            self.report('R2', path, 1, 'the page has no front matter; it needs at least `kind`')
        elif front.error:
            self.report('R2', path, 1, front.error)
        else:
            for key, message in model.validate_meta(front.meta):
                self.report('R2', path, front.key_lines.get(key, 1) if key else 1, message)
        # R3: the nav and the H1.
        if relative not in nav_paths:
            self.report('R3', path, 1, 'the page is not in the nav of mkdocs.yml')
        headings = model.h1_lines(front.body, front.body_line)
        if not headings:
            self.report('R3', path, front.body_line, 'the page has no H1')
        elif len(headings) > 1:
            self.report('R3', path, headings[1], 'the page has %d H1 headings, at lines %s; it needs exactly one' %
                        (len(headings), ', '.join(str(line) for line in headings)))
        # R4: the menu paths it states exist.
        if front.meta and product is not None:
            for menu in model.menu_paths(front.meta):
                if menu not in product_paths:
                    self.report('R4', path, front.key_lines.get('menu', 1), '`menu` names %s, which is no menu or '
                                'action of the application' % menu)
        # R5: its images exist.
        referenced = set()
        shown = model.image_references(front.body, front.body_line)
        # A picture a figure block says is owed must not exist yet; it is counted, and refused only when a release asks
        # for every picture.
        for line, url in model.image_references(front.body, front.body_line, owed=True):
            target = urllib.parse.unquote(url.strip().split('#', 1)[0].split('?', 1)[0])
            resolved = posixpath.normpath(posixpath.join(posixpath.dirname(relative), target))
            if self.exact.kind(resolved) in ('file', 'case'):
                self.report('R5', path, line, 'image %s exists: remove `owed`, and the page shows it' % url)
                continue
            self.owed.append((relative, line, url))
            if self.refuse_owed:
                self.report('R5', path, line, 'image %s is owed: take it before a release' % url)
        for line, url in shown:
            resolved = self.check_image(path, relative, line, url)
            if resolved:
                referenced.add(resolved)
                self.shown.setdefault(resolved, []).append(relative)
        # R6: a derived page credits the work it is derived from.
        if front.meta and front.meta.get('derived') is True and not model.is_older(front.meta):
            if not CREDITS_LINE.search(front.body):
                self.report('R6', path, front.key_lines.get('derived', 1), 'the page states `derived: true` and has no '
                            'line that opens with `Credits:` and names the work, its authors and its licence')
        elif front.meta and front.meta.get('derived') is True:
            credits = model.section(front.body, CREDITS, front.body_line)
            if credits is None:
                self.report('R6', path, front.key_lines.get('derived', 1), 'the page states `derived: true` and has '
                            'no `## Credits` section; it credits the upstream work, its authors and its licence there')
            elif not credits[1]:
                self.report('R6', path, credits[0], 'the `## Credits` section is empty, and the page states '
                            '`derived: true`; it credits the upstream work, its authors and its licence there')
        # R7-R10, R12, R14: the page against the style guide and its windows.
        if front.meta and front.meta.get('kind') in model.KINDS:
            _Writing(self, relative, path, front).run()
        return referenced

    def settings_texts(self):
        """The texts of the sources of the Settings window, a label without its colon and a choice also without what it
        explains in parentheses; empty when the sources are not at hand."""
        if self._settings_texts is None:
            self._settings_texts = set()
            folder = os.path.join(self.repo, *SETTINGS_WINDOW.split('/'))
            for name in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
                if name.endswith('.cpp'):
                    for text in re.findall(r'"((?:[^"\\\n]|\\.)*)"', _read(os.path.join(folder, name))):
                        label = _plain_label(text.replace('&&', '&'))
                        self._settings_texts.update((label, re.sub(r' \(.*\)$', '', label)))
        return self._settings_texts

    def check_image_files(self):
        """R11: every picture a checked page shows, as a file."""
        model = self.model
        limits = self.limits
        provenance = os.path.join(self.guide, limits.provenance)
        recorded = set()
        if os.path.isfile(provenance):
            recorded = {posixpath.normpath(name) for name in re.findall(r'`([^`\s]+)`', model.read_text(provenance))}
        for image in sorted(self.shown):
            full = os.path.join(self.docs, image)
            problems = []
            try:
                size = model.image_size(full)
                weight = os.path.getsize(full)
            except OSError:
                continue  # R5 reports a picture that cannot be opened under the name the page gives it
            if size is None:
                problems.append('is not a PNG, WebP or JPEG file')
            elif max(size) > limits.image_longest_side:
                problems.append('is %d px on its longest side, over the limit of %d px' %
                                (max(size), limits.image_longest_side))
            if weight > limits.image_max_bytes:
                problems.append('weighs %d KB, over the limit of %d KB' %
                                ((weight + 1023) // 1024, limits.image_max_bytes // 1024))
            if image not in recorded:
                problems.append('has no row in docs/user-guide/%s' % limits.provenance)
            shown_by = sorted(set(self.shown[image]))
            for problem in problems:
                self.report('R11', full, 1, 'the picture %s (shown by %s)' % (problem, ', '.join(shown_by)))

    def check_allowances(self, pages, whole_guide):
        """R9: an allowance that allows nothing is stale."""
        vocabulary = os.path.join(self.guide, 'data', 'vocabulary.yml')
        for allowance in self.vocabulary.allow:
            if allowance.page in pages:
                if allowance not in self.used_allowances:
                    self.report('R9', vocabulary, allowance.line, 'the allow-list allows "%s" on %s, which does not '
                                'say it; remove the entry' % (allowance.text, allowance.page), 'warning')
            elif whole_guide:
                self.report('R9', vocabulary, allowance.line, 'the allow-list names %s, which is not a page' %
                            allowance.page, 'warning')

    def check_image(self, path, relative, line, url):
        url = url.strip()
        if not url or SCHEME.match(url) or url.startswith('//'):
            return None
        target = urllib.parse.unquote(url.split('#', 1)[0].split('?', 1)[0])
        if target.startswith('/'):
            self.report('R5', path, line, 'image %s is root-relative; name it relative to the page' % url)
            return None
        resolved = posixpath.normpath(posixpath.join(posixpath.dirname(relative), target))
        if resolved == '..' or resolved.startswith('../'):
            self.report('R5', path, line, 'image %s lies outside the docs folder' % url)
            return None
        kind = self.exact.kind(resolved)
        if kind == 'case':
            self.report('R5', path, line, 'image %s exists only under another spelling of its case' % url)
        elif kind != 'file':
            self.report('R5', path, line, 'image %s does not exist' % url)
            return None
        return resolved

    def check_nav(self):
        config_path = os.path.join(self.guide, 'mkdocs.yml')
        config_lines = _read(config_path).split('\n')
        for entry in self.nav:
            if not os.path.isfile(self.page_path(entry.path)):
                line = next((number for number, text in enumerate(config_lines, start=1) if entry.path in text), 1)
                self.report('R3', config_path, line, 'the nav names %s, which is not a page' % entry.path)
        for relative, front in self.pages.items():
            if front.meta and front.meta.get('kind') == 'process':
                self._check_process_place(relative, front)

    def _check_process_place(self, relative, front):
        """R3: a process page is in the nav groups of its menus, under its menu entry's name."""
        entries = [entry for entry in self.nav if entry.path == relative]
        menus = [path.split(' > ') for path in self.model.menu_paths(front.meta)]
        line = front.key_lines.get('menu', 1)
        wanted = {menu[1] if menu[0] == 'Process' and len(menu) > 1 else menu[0] + ' menu' for menu in menus}
        found = {entry.groups[-1] for entry in entries if entry.groups}
        if entries and wanted and found != wanted:
            self.report('R3', self.page_path(relative), line, 'the nav has the page in %s, and its `menu` puts it in %s' %
                        (', '.join(sorted(found)) or 'no group', ', '.join(sorted(wanted))))
        names = {menu[-1] for menu in menus}
        for entry in entries:
            if len(names) == 1 and entry.label not in names:
                self.report('R3', self.page_path(relative), line, 'the nav calls the page "%s", and its menu entry is '
                            '"%s"' % (entry.label, next(iter(names))))

    def check_coverage(self, product):
        page_paths = [menu for front in self.pages.values() if front.meta
                      for menu in self.model.menu_paths(front.meta)]
        menu_tree = os.path.join(self.repo, MENU_TREE)
        for path, line, message in product.problems:
            self.report('R4', os.path.join(self.repo, path), line, message)
        registered = set()
        covered = 0
        for action, path, line in product.registered:
            registered.add(action)
            declared = os.path.join(self.repo, path)
            places = product.placements_of(action)
            if action not in product.labels:
                self.report('R4', declared, line, 'registered action %s has no label in %s' %
                            (action, ACTION_CATALOGUE))
            if not places:
                self.report('R4', declared, line, 'registered action %s is in no menu of %s' % (action, MENU_TREE))
            elif not any(_covered(place, page_paths) for place, _, _ in places):
                self.report('R4', declared, line, 'registered action %s (%s) is on no page\'s `menu`' %
                            (action, '; '.join(place for place, _, _ in places)))
            else:
                covered += 1
        unregistered = [(action, line) for action, line in product.process_menu_actions() if action not in registered]
        for action, line in unregistered:
            places = [place for place, trail, _ in product.placements_of(action) if trail[0] == PROCESS_MENU]
            if not any(_covered(place, page_paths) for place in places):
                self.report('R4', menu_tree, line, 'Process menu action %s (%s) is on no page\'s `menu`' %
                            (action, '; '.join(places)))
            else:
                covered += 1
        return len(product.registered), len(unregistered), covered

    def check_help(self, product):
        """R15: the help table against the registered actions and the guide's pages."""
        registry = os.path.join(self.repo, REGISTRY)
        if product.help_rows is None:
            self.report('R15', registry, 1, '%s has no help table (`kHelpPages[] = {...};`), so Help opens no '
                        'process\'s page' % REGISTRY)
            return
        pages = set(self.all_pages())
        menus = self.all_menus()

        def named(page, action, line):
            """The source of the page a path names, or None once the path is reported."""
            if not _BUILT_PAGE.fullmatch(page):
                self.report('R15', registry, line, 'the help table names "%s" for %s, which is not the path of a '
                            'built page (`<folder>/<page>.html`, from the guide\'s root)' % (page, action))
                return None
            source = page[:-len('.html')] + '.md'
            if source not in pages:
                self.report('R15', registry, line, 'the help table names %s for %s, and the guide has no page %s' %
                            (page, action, source))
                return None
            return source

        def reaches(source, page, action, path, line):
            places = [place for place, _, _ in product.placements_of(action)]
            if places and not _closeness(places, menus.get(source, [])):
                self.report('R15', path, line, 'the help table names %s for %s (%s), and that page\'s `menu` '
                            'does not reach it' % (page, action, '; '.join(places)))

        registered = {action for action, _, _ in product.registered}
        rows = {}
        for action, page, line in product.help_rows:
            if action in rows:
                self.report('R15', registry, line, 'the help table has a row for %s again; its first is on line %d' %
                            (action, rows[action]))
                continue
            rows[action] = line
            if action not in registered:
                self.report('R15', registry, line, 'the help table has a row for %s, which is no registered action' %
                            action)
                continue
            source = named(page, action, line)
            if source:
                reaches(source, page, action, registry, line)

        default = product.non_interactive_help
        default_source = named(default[0], 'the non-interactive operations', default[1]) if default else None
        shared = 0
        for action, path, line in product.registered:
            if action in rows:
                continue
            declared = os.path.join(self.repo, path)
            if action not in product.non_interactive:
                self.report('R15', declared, line, 'registered action %s has no row in the help table, so Help opens '
                            'no page from its window' % action)
            elif default is None:
                self.report('R15', declared, line, 'registered action %s is a non-interactive operation, and the '
                            'registry states no page for those (`kNonInteractiveHelpPage`)' % action)
            else:
                shared += 1
                if default_source:
                    reaches(default_source, default[0], action, declared, line)
        own = sum(1 for action in registered if action in rows)
        self.help_summary = ('help: %d of %d registered actions open a page of their own, %d the page of the '
                             'non-interactive operations' % (own, len(registered), shared))

    def check_unused_images(self, referenced):
        images = os.path.join(self.docs, 'assets', 'images')
        theme = self.config.get('theme') if isinstance(self.config.get('theme'), dict) else {}
        for key in ('logo', 'favicon'):
            if isinstance(theme.get(key), str):
                referenced.add(posixpath.normpath(theme[key]))
        readme = os.path.join(self.repo, 'README.md')
        if os.path.isfile(readme):
            for _, url in self.model.image_references(self.model.read_text(readme)):
                target = os.path.normpath(os.path.join(self.repo, urllib.parse.unquote(url.split('#', 1)[0])))
                relative = os.path.relpath(target, self.docs).replace('\\', '/')
                if not relative.startswith('../'):
                    referenced.add(relative)
        for directory, folders, files in os.walk(images):
            folders.sort()
            for name in sorted(files):
                if not name.lower().endswith(IMAGE_EXTENSIONS):
                    continue
                full = os.path.join(directory, name)
                relative = os.path.relpath(full, self.docs).replace('\\', '/')
                if relative not in referenced:
                    self.report('R5', full, 1, 'no page, README.md, logo or favicon shows this image', 'warning')

    def check_shell_coverage(self):
        """R14 over the whole guide: every part of the shell is named by an interface page's block, and every
        control of it listed or excused by one."""
        for part in self.shell.values():
            if part.id not in self.shell_described:
                self.report('R14', part.path, 1, 'the shell\'s "%s" is described by no interface page; a `controls` '
                            'block of the page that describes it names it with `window: %s`' % (part.name, part.name))
                continue
            path, line = self.shell_described[part.id]
            listed = self.shell_listed.get(part.id, set())
            for control in part.controls:
                if control.index in listed or control.shared:
                    continue
                self.report('R14', path, line, 'the shell\'s "%s" has the %s "%s"%s, which no `controls` block of an '
                            'interface page lists; document it, or name it in `controls_ignore` with the reason' %
                            (part.name, _KIND_WORDS[control.kind], control.label, _whereabouts(part, control)))

    def run(self, selected=None):
        """R2-R15 over every page, or R2-R14 over the pages selected; returns what the summary reports."""
        try:
            product = ProductMenus(self.repo)
            # A path is the menu tree's, or one of the menu bar the window has once it is built - the menu tree's and
            # the entries the window adds to it - which its record under data/ui/shell holds.
            product_paths = product.existing_paths() | self.model.shell_menu_paths(self.shell_menus)
        except OSError as error:
            product, product_paths = None, set()
            self.report('R4', os.path.join(self.repo, REGISTRY), 1, 'the application sources cannot be read: %s' %
                        error)
        self.product = product
        pages = selected if selected is not None else self.all_pages()
        referenced = set()
        for relative in pages:
            referenced |= self.check_page(relative, product, product_paths)
        self.check_image_files()
        self.check_allowances(set(pages), selected is None)
        coverage = None
        if selected is None:
            self.check_shell_coverage()
            self.check_nav()
            if product is not None:
                coverage = self.check_coverage(product)
                self.check_help(product)
            self.check_unused_images(referenced)
        return pages, coverage


def _guide_summary(check, pages, coverage):
    kinds = {}
    derived = 0
    for relative in pages:
        meta = check.pages[relative].meta or {}
        kinds[meta.get('kind')] = kinds.get(meta.get('kind'), 0) + 1
        derived += meta.get('derived') is True
    lines = ['%d pages: %s; %d derived' % (
        len(pages), ', '.join('%d %s' % (kinds[kind], kind) for kind in list(check.model.KINDS) + [None]
                              if kinds.get(kind)), derived)]
    if check.inventory:
        lines.append('controls: %d of the %d windows of the inventory described' %
                     (len(check.held_windows), len(check.inventory)))
    if check.shell:
        lines.append('shell: %d of the %d parts of the shell described' %
                     (len(check.shell_described), len(check.shell)))
    if coverage:
        registered, unregistered, covered = coverage
        lines.append('menus: %d of %d registered actions and other Process menu actions on a page\'s `menu`' %
                     (covered, registered + unregistered))
    if check.help_summary:
        lines.append(check.help_summary)
    return lines


def _load_model():
    sys.path.insert(0, os.path.join(REPO_ROOT, 'docs', 'user-guide', 'hooks'))
    import guide_model  # noqa: E402 - found beside the guide's hooks, needs PyYAML
    return guide_model


def _display(path):
    """The path as the user gave it, relative to the working directory when it lies under it."""
    absolute = os.path.abspath(path)
    try:
        relative = os.path.relpath(absolute)
    except ValueError:
        return absolute.replace('\\', '/')
    return (absolute if relative.startswith('..') else relative).replace('\\', '/')


def main(argv=None, stream=None):
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--repo', default=REPO_ROOT, help='the repository whose application sources R4 reads')
    parser.add_argument('--guide', help='the guide folder that holds mkdocs.yml; default <repo>/docs/user-guide')
    parser.add_argument('--page', action='append', help='hold only this page to R2-R14; may be repeated')
    parser.add_argument('--site', help='a built site to hold to R1, such as docs/user-guide/site')
    parser.add_argument('--tokens', help='the website\'s assets/css/tokens.css, to hold the theme\'s copy to (R16)')
    parser.add_argument('--owed', action='store_true', help='list every picture a figure block says is not yet taken')
    parser.add_argument('--no-owed', action='store_true', help='refuse every picture not yet taken (R5), for a build '
                        'that must show every picture')
    arguments = parser.parse_args(argv)
    stream = stream or sys.stdout
    guide = arguments.guide or os.path.join(arguments.repo, 'docs', 'user-guide')

    findings = []
    summary = []
    try:
        model = _load_model()
    except ImportError as error:
        print('check_user_guide.py needs PyYAML (%s): run it with the documentation toolchain\'s Python, '
              'docs/user-guide/.venv, which the guide\'s build helper makes' % error, file=stream)
        return 2
    try:
        check = _GuideCheck(model, arguments.repo, guide, _display)
    except model.GuideDataError as error:
        print('the guide\'s data cannot be read: %s' % error, file=stream)
        return 2
    check.refuse_owed = arguments.no_owed
    selected = None
    if arguments.page:
        selected = []
        for given in arguments.page:
            relative = check.resolve_page(given)
            if relative is None:
                print('%s is not a page of %s' % (given, _display(check.docs)), file=stream)
                return 2
            selected.append(relative)
    pages, coverage = check.run(selected)
    findings.extend(check.findings)
    summary.extend(_guide_summary(check, pages, coverage))
    if check.owed:
        owing = len({page for page, _, _ in check.owed})
        summary.append('%d picture%s owed, on %d page%s%s' % (
            len(check.owed), '' if len(check.owed) == 1 else 's', owing, '' if owing == 1 else 's',
            '' if arguments.owed else '; --owed lists them'))
    if arguments.owed:
        for page, line, url in check.owed:
            print('owed: %s:%d: %s' % (page, line, url), file=stream)
    # A page checked by name is being written: its count against its budget, which R8 states only once it is over.
    for relative in selected or []:
        if relative in check.word_counts:
            words, limit = check.word_counts[relative]
            summary.append('%s: %d words, of a budget of %d' % (relative, words, limit))
    if arguments.site:
        if not os.path.isfile(os.path.join(arguments.site, 'index.html')):
            print('%s holds no index.html; build the guide first' % arguments.site, file=stream)
            return 2
        site_findings, documents, stylesheets, references = check_site(arguments.site, _display(arguments.site))
        findings.extend(site_findings)
        summary.append('%d references in %d HTML documents and %d stylesheets of %s' %
                       (references, documents, stylesheets, _display(arguments.site)))
        search_findings, searched = check_searches(check.searches, guide, arguments.site, _display)
        findings.extend(search_findings)
        summary.append(searched)
    else:
        summary.append('R1 and R17 not run: no --site')
    if arguments.tokens:
        findings.extend(check_tokens(guide, arguments.tokens, _display))
    else:
        summary.append('R16 not run: no --tokens')

    for finding in findings:
        print(finding, file=stream)
    errors = 0
    ran = {'R1': bool(arguments.site), 'R16': bool(arguments.tokens), 'R17': bool(arguments.site)}
    for rule, name in RULES.items():
        ruled = [finding for finding in findings if finding.rule == rule]
        rule_errors = sum(1 for finding in ruled if finding.severity == 'error')
        errors += rule_errors
        if ran.get(rule, True):
            print('%s %s: %d error(s), %d warning(s)' % (rule, name, rule_errors, len(ruled) - rule_errors),
                  file=stream)
    for line in summary:
        print(line, file=stream)
    return 1 if errors else 0


if __name__ == '__main__':
    sys.exit(main())
