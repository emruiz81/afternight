# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for guide_search.

Run with the documentation toolchain's Python:
    python -m unittest discover -s docs/user-guide/hooks -p "*_test.py"
"""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import guide_search  # noqa: E402

CONTENT = (
    '<p>The <b>opening</b> of the page.</p>\n'
    '<h2 id="steps">Steps<a class="headerlink" href="#steps" title="Permanent link">&para;</a></h2>\n'
    '<p>Raise Shadows. <span class="arithmatex">\\(x^2\\)</span></p>\n'
    '<div class="highlight"><pre tabindex="0"><code>code is not searched</code></pre></div>\n'
    '<h3 id="by-hand">By hand</h3>\n<p>Move the handle.</p>\n'
    '<h3>No id</h3>\n<p>Still part of By hand? No: a heading without an id ends it.</p>\n'
    '<h2 id="empty">Empty</h2>\n'
)


SEARCH_SCRIPT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'theme', 'assets', 'guide', 'js',
                             'search.js')

# Runs the theme's search script against a stand-in page and prints what it did: the scripts it added to the page,
# the note it showed, and the links of the results it listed. The page states its addresses as attributes of its
# root element; `linking` gives the script an index of its own, so it loads nothing and lists a result.
SEARCH_HARNESS = r'''
"use strict";
const fs = require("fs");
const vm = require("vm");
const source = fs.readFileSync(process.argv[2], "utf8");
const scenario = JSON.parse(process.argv[3]);

function element(tag) {
  const made = {
    tag: tag, children: [], attributes: {}, handlers: {}, hidden: true, value: "",
    setAttribute(name, value) { this.attributes[name] = String(value); },
    removeAttribute(name) { delete this.attributes[name]; },
    getAttribute(name) { return name in this.attributes ? this.attributes[name] : null; },
    appendChild(child) { this.children.push(child); return child; },
    addEventListener(name, handler) { this.handlers[name] = handler; },
    focus() {}, blur() {}, closest() { return null; },
  };
  Object.defineProperty(made, "innerHTML", { set() { made.children = []; }, get() { return ""; } });
  return made;
}

const root = element("html");
Object.keys(scenario.page).forEach(function (name) { root.setAttribute(name, scenario.page[name]); });
const input = element("input");
const list = element("div");
const head = element("head");
const document = {
  documentElement: root,
  head: head,
  getElementById(id) { return id === "guide-search" ? input : id === "guide-search-results" ? list : null; },
  querySelector() { return null; },
  createElement: element,
  addEventListener() {},
};
const sandbox = { document: document, Promise: Promise, location: { href: "" },
                  setTimeout(run) { run(); return 0; }, clearTimeout() {} };
sandbox.window = sandbox;
if (scenario.linking) {
  sandbox.__guideSearchIndex = { entries: [{ t: "Curves", x: "A curve.", l: "processes/curves.html" }] };
}
vm.createContext(sandbox);
vm.runInContext(source, sandbox);

input.value = "curves";
if (scenario.linking) { input.handlers.input(); } else { input.handlers.focus(); }

setTimeout(function () {
  const links = [];
  let note = "";
  list.children.forEach(function (child) {
    if (child.className === "note") { note = child.textContent; }
    if (child.tag === "a") { links.push(child.href); }
  });
  process.stdout.write(JSON.stringify({
    scripts: head.children.filter(function (child) { return child.tag === "script"; })
                          .map(function (child) { return child.src; }),
    note: note,
    links: links,
  }));
}, 50);
'''


@unittest.skipUnless(shutil.which('node'), 'the search script is run under Node, which is not installed')
class SearchScriptTests(unittest.TestCase):
    """The page states where the guide's own files are, and the search script holds each address to that.

    The theme writes the addresses itself, as paths within the site. The script still takes none on trust: an
    address with a scheme or a host of its own names another place, so no script is loaded from it and no result
    links to it. An address taken as written would run whatever a page that was altered named.
    """

    INDEX = '../search/search_index.js'

    def run_script(self, page, linking=False):
        with tempfile.TemporaryDirectory() as folder:
            harness = os.path.join(folder, 'harness.cjs')
            with open(harness, 'w', encoding='utf-8', newline='\n') as handle:
                handle.write(SEARCH_HARNESS)
            done = subprocess.run(['node', harness, SEARCH_SCRIPT, json.dumps({'page': page, 'linking': linking})],
                                  capture_output=True, text=True, encoding='utf-8', timeout=60, check=False)
        self.assertEqual(done.returncode, 0, done.stderr)
        return json.loads(done.stdout)

    def test_the_index_is_loaded_from_the_path_the_page_states(self):
        for base, index in (('..', self.INDEX), ('.', 'search/search_index.js'), ('/', '/search/search_index.js')):
            with self.subTest(base=base):
                did = self.run_script({'data-base': base, 'data-search-index': index})
                self.assertEqual(did['scripts'], [index])
                self.assertEqual(did['note'], 'Preparing search\u2026')

    def test_no_script_is_loaded_from_an_address_of_another_place(self):
        for elsewhere in ('javascript:alert(1)', 'https://elsewhere.example/index.js', '//elsewhere.example/index.js',
                          'data:text/javascript,alert(1)', '..\\..\\elsewhere.js', ''):
            with self.subTest(index=elsewhere):
                did = self.run_script({'data-base': '..', 'data-search-index': elsewhere})
                self.assertEqual(did['scripts'], [])
                self.assertIn('could not load', did['note'])

    def test_a_result_links_into_the_guide_whatever_the_page_states_as_its_base(self):
        for base, link in (('..', '../processes/curves.html'), ('.', './processes/curves.html'),
                           ('/', '/processes/curves.html'), ('../..', '../../processes/curves.html'),
                           ('javascript:alert(1)//', './processes/curves.html'),
                           ('https://elsewhere.example', './processes/curves.html'),
                           ('//elsewhere.example', './processes/curves.html')):
            with self.subTest(base=base):
                did = self.run_script({'data-base': base, 'data-search-index': self.INDEX}, linking=True)
                self.assertEqual(did['scripts'], [], 'an index that is there is not loaded again')
                self.assertEqual(did['links'], [link])


# Ranks a list of searches over a list of entries with the theme's search script.
RANKING = r'''
const search = require(process.argv[1]);
const given = JSON.parse(require("fs").readFileSync(0, "utf8"));
const pages = search.prepare(given.entries);
process.stdout.write(JSON.stringify(given.searches.map((query) => search.rank(pages, query).map((entry) => entry.t))));
'''

PAGES = [
    {'t': 'Curves', 'x': 'Stars and stars and stars. Contrast of the stars.', 'k': ['contrast']},
    {'t': 'Starnet++', 'x': 'Runs the network.', 's': 'Makes a starless image.', 'k': ['remove stars', 'star removal']},
    {'t': 'Star Reduction', 'x': 'Shrinks each star.'},
    {'t': 'Image Stacking', 'x': 'Stacks frames.', 'h': ['Rejection']},
    {'t': 'Stacking', 'x': 'What it is.'},
    {'t': 'One-click commands', 'a': ['Non-interactive processes'], 'x': 'Negative, and the rest.'},
    {'t': 'Gr\u00e1ficos', 'x': 'How to do it.'},
]


@unittest.skipUnless(shutil.which('node'), 'the search script is run under Node, which is not installed')
class RankingTests(unittest.TestCase):
    def ranked(self, *searches):
        done = subprocess.run(['node', '-e', RANKING, os.path.abspath(SEARCH_SCRIPT)], capture_output=True, text=True,
                              input=json.dumps({'entries': PAGES, 'searches': searches}), encoding='utf-8',
                              timeout=60, check=False)
        self.assertEqual(done.returncode, 0, done.stderr)
        return json.loads(done.stdout)

    def test_a_page_named_what_was_typed_comes_first(self):
        stacking, reduction, second_title = self.ranked('stacking', 'star reduction', 'non-interactive processes')
        self.assertEqual(stacking[:2], ['Stacking', 'Image Stacking'])
        self.assertEqual(reduction[0], 'Star Reduction')
        self.assertEqual(second_title, ['One-click commands'])

    def test_a_pages_plain_words_find_it_before_a_page_that_only_speaks_of_them(self):
        remove, removal = self.ranked('remove stars', 'star removal')
        self.assertEqual((remove[0], removal[0]), ('Starnet++', 'Starnet++'))

    def test_a_word_is_found_in_its_other_forms_and_without_its_accents(self):
        for found in self.ranked('stacks', 'stacked', 'STACK'):
            self.assertEqual(found[0], 'Stacking')
        self.assertEqual(self.ranked('graficos'), [['Gr\u00e1ficos']])

    def test_a_word_still_being_typed_finds_its_page(self):
        self.assertEqual(self.ranked('starn', 'curv', 'networ'), [['Starnet++'], ['Curves'], ['Starnet++']])

    def test_small_words_count_only_when_nothing_else_was_typed(self):
        with_small, without, alone = self.ranked('how to remove the stars', 'remove stars', 'how to')
        self.assertEqual(with_small, without)
        self.assertEqual(alone, ['Gr\u00e1ficos'])

    def test_a_search_of_unknown_or_no_words_finds_nothing(self):
        self.assertEqual(self.ranked('zzz', '', ' - '), [[], [], []])


class EntryTests(unittest.TestCase):
    def test_a_page_is_one_entry_without_its_code_and_equations(self):
        entry = guide_search.page_entry(
            CONTENT, 'processes/ht.html', 'Histogram Transformation', 'Histogram Transformation',
            ['Process > Intensity Transformations > Histogram Transformation'], 'Stretches the image.',
            ['stretch', 'brighten'])
        self.assertEqual(entry['l'], 'processes/ht.html')
        self.assertEqual(entry['t'], 'Histogram Transformation')
        self.assertNotIn('a', entry)
        self.assertEqual(entry['m'], 'Process > Intensity Transformations > Histogram Transformation')
        self.assertEqual(entry['s'], 'Stretches the image.')
        self.assertEqual(entry['k'], ['stretch', 'brighten'])
        self.assertEqual(entry['h'], ['Steps', 'By hand', 'No id', 'Empty'])
        self.assertTrue(entry['x'].startswith('The opening of the page. Steps Raise Shadows.'), entry['x'])
        self.assertNotIn('code is not searched', entry['x'])
        self.assertNotIn('x^2', entry['x'])

    def test_a_title_other_than_the_name_in_the_menu_is_kept(self):
        entry = guide_search.page_entry('<p>Text.</p>', 'a.html', 'Installation', 'Install AfterNight')
        self.assertEqual(entry, {'l': 'a.html', 't': 'Installation', 'a': ['Install AfterNight'], 'x': 'Text.'})

    def test_every_menu_of_a_page_is_stated(self):
        entry = guide_search.page_entry('<p>Text.</p>', 'a.html', 'Crop', menu=['Process > Geometry > Crop', 'Image'])
        self.assertEqual(entry['m'], 'Process > Geometry > Crop, Image')


class ScriptTests(unittest.TestCase):
    def test_the_index_is_a_script_of_ascii_json(self):
        script = guide_search.index_script([{'l': 'a.html', 't': 'Gr\u00e1fico', 'x': '\u2014'}])
        self.assertTrue(script.startswith('window.__guideSearchIndex='))
        self.assertTrue(script.rstrip().endswith(';'))
        script.encode('ascii')
        payload = json.loads(script[len('window.__guideSearchIndex='):script.rindex(';')])
        self.assertEqual(payload['version'], 2)
        self.assertEqual(payload['entries'][0]['t'], 'Gr\u00e1fico')


if __name__ == '__main__':
    unittest.main()
