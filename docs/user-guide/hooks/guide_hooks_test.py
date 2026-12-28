# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for guide_hooks: fixture sites built by MkDocs with the guide's theme and hooks.

Run with the documentation toolchain's Python, which has MkDocs:
    python -m unittest discover -s docs/user-guide/hooks -p "*_test.py"
"""

from __future__ import annotations

import json
import logging
import os
import pathlib
import re
import shutil
import struct
import tempfile
import unittest

from mkdocs.commands.build import build
from mkdocs.config import load_config
from mkdocs.exceptions import Abort

import guide_model

HOOKS = pathlib.Path(__file__).resolve().parent
GUIDE = HOOKS.parent
COMPONENTS = HOOKS / 'fixtures' / 'components'

CONFIG = """\
site_name: Fixture guide
docs_dir: docs
site_dir: site
use_directory_urls: false
copyright: Copyright fixture
repo_url: https://github.com/example/example
edit_uri: edit/main/docs/
theme:
  name: null
  custom_dir: {theme}
  static_templates: [404.html]
  locale: en
  logo: logo.png
  favicon: logo.png
hooks:
  - {hooks}
plugins: []
markdown_extensions:
  - tables
  - toc:
      permalink: true
  - pymdownx.superfences
nav:
  - Home: index.md
  - Processes:
      - Overview: processes/index.md
      - Stretching:
          - Histogram Transformation: processes/ht.md
  - Reference:
      - Glossary: reference/glossary.md
"""

PAGES = {
    'index.md': ('---\nkind: home\nstarts:\n  - {title: Read the terms, text: Every word., page: '
                 'reference/glossary.md}\nwants:\n  - {want: Stretch an image, pages: [processes/ht.md, {label: '
                 'What linear is, page: reference/glossary.md#linear}]}\nmore: [processes/index.md]\n---\n'
                 '# The guide\n\nWelcome.\n'),
    'processes/index.md': '---\nkind: catalog\nsummary: Every process.\n---\n# Processes\n\nAll of them.\n',
    'processes/ht.md': ('---\nkind: process\nmenu: Process > Intensity Transformations > Histogram '
                        'Transformation\nsummary: Stretches the image.\nsearch: [brighten]\n---\n# Histogram '
                        'Transformation\n\nOpening.\n\n## Steps\n\n| A | B |\n| --- | --- |\n| 1 | 2 |\n'),
    'reference/glossary.md': '---\nkind: reference\nsummary: The terms.\n---\n# Glossary\n\n## Linear\n\nData.\n',
}


class FixtureCase(unittest.TestCase):
    def setUp(self):
        self.root = pathlib.Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.root, True)
        for relative, text in PAGES.items():
            self.page(relative, text)
        shutil.copyfile(GUIDE / 'docs' / 'en' / 'assets' / 'images' / 'interface' / 'logo.png',
                        self.root / 'docs' / 'logo.png')
        (self.root / 'mkdocs.yml').write_text(CONFIG.format(theme=(GUIDE / 'theme').as_posix(),
                                                            hooks=(HOOKS / 'guide_hooks.py').as_posix()),
                                              encoding='utf-8')
        self.previous_version = os.environ.pop('AFTERNIGHT_GUIDE_VERSION', None)
        self.addCleanup(self.restore_version)

    def restore_version(self):
        os.environ.pop('AFTERNIGHT_GUIDE_VERSION', None)
        if self.previous_version is not None:
            os.environ['AFTERNIGHT_GUIDE_VERSION'] = self.previous_version

    def page(self, relative, text):
        path = self.root / 'docs' / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding='utf-8')

    def build(self, strict=True):
        config = load_config(config_file=str(self.root / 'mkdocs.yml'), strict=strict)
        build(config)

    def site(self, relative):
        return (self.root / 'site' / relative).read_text(encoding='utf-8')

    def capture(self):
        handler = _Capture()
        logger = logging.getLogger('mkdocs.plugins.guide')
        logger.addHandler(handler)
        self.addCleanup(logger.removeHandler, handler)
        return handler

    def assertBuildWarns(self, *fragments):
        handler = self.capture()
        with self.assertRaises(Abort):
            self.build()
        text = '\n'.join(handler.messages)
        for fragment in fragments:
            self.assertIn(fragment, text)


class CleanBuildTests(FixtureCase):
    def test_a_valid_guide_builds_strictly_in_the_theme(self):
        self.build()
        html = self.site('processes/ht.html')
        self.assertEqual(html.count('<h1'), 1)
        self.assertIn('<h1 id="histogram-transformation">Histogram Transformation</h1>', html)
        self.assertIn('class="wrap layout"', html)
        self.assertNotIn('search/main.js', html)
        self.assertIn('Find it in <strong>Process &gt; Intensity Transformations &gt; Histogram Transformation</strong>.'
                      '</p>', html)
        self.assertIn('<div class="table-wrap" tabindex="0"><table>', html)
        self.assertIn('development build', html)
        self.assertIn('../assets/guide/css/tokens.css', html)

    def test_each_kind_gets_its_layout(self):
        self.build()
        self.assertIn('kind-home', self.site('index.html'))
        self.assertIn('kind-catalog', self.site('processes/index.html'))
        self.assertIn('kind-reference', self.site('reference/glossary.html'))

    def test_the_search_index_has_an_entry_per_page_but_the_home_page(self):
        self.build()
        script = self.site('search/search_index.js')
        payload = json.loads(script[len('window.__guideSearchIndex='):script.rindex(';')])
        entries = {entry['l']: entry for entry in payload['entries']}
        self.assertEqual(sorted(entries), ['processes/ht.html', 'processes/index.html', 'reference/glossary.html'])
        self.assertEqual(len(payload['entries']), 3)
        ht = entries['processes/ht.html']
        self.assertEqual((ht['t'], ht['s'], ht['h']), ('Histogram Transformation', 'Stretches the image.', ['Steps']))
        self.assertEqual(ht['m'], 'Process > Intensity Transformations > Histogram Transformation')
        self.assertEqual(ht['k'], ['brighten'])
        # The catalog shows no body, so nothing in its body is found.
        self.assertEqual(entries['processes/index.html']['x'], '')

    def test_the_404_page_is_built(self):
        self.build()
        html = self.site('404.html')
        self.assertIn('Page not found', html)
        self.assertIn('/assets/guide/css/tokens.css', html)

    def test_the_version_comes_from_the_environment(self):
        os.environ['AFTERNIGHT_GUIDE_VERSION'] = '1.1.0'
        self.build()
        self.assertIn('AfterNight 1.1.0 user guide', self.site('index.html'))

    INSTALL = ('---\nkind: reference\nsummary: Version <version>. Free.\n---\n# Install\n\n'
               '[Get it](https://github.com/a/b/releases/download/v<version>/AfterNight-<version>-x86_64.AppImage)\n\n'
               '`chmod +x AfterNight-<version>-x86_64.AppImage`\n\n## Linear\n')

    def test_a_release_build_links_its_own_files(self):
        self.page('reference/glossary.md', self.INSTALL)
        os.environ['AFTERNIGHT_GUIDE_VERSION'] = '2.0.0'
        self.build()
        html = self.site('reference/glossary.html')
        self.assertIn('<p class="summary">Version 2.0.0. Free.</p>', html)
        self.assertIn('href="https://github.com/a/b/releases/download/v2.0.0/AfterNight-2.0.0-x86_64.AppImage"', html)
        self.assertIn('<code>chmod +x AfterNight-2.0.0-x86_64.AppImage</code>', html)

    def test_a_development_build_links_the_latest_release(self):
        self.page('reference/glossary.md', self.INSTALL)
        self.build()
        html = self.site('reference/glossary.html')
        self.assertIn('<p class="summary">Free.</p>', html)
        self.assertIn('href="https://github.com/a/b/releases/latest"', html)
        self.assertIn('<code>chmod +x AfterNight-&lt;version&gt;-x86_64.AppImage</code>', html)


class InstallationPageTests(unittest.TestCase):
    """The Installation page links the files the packagers write, under the names they give them."""

    PAGE = GUIDE / 'docs' / 'en' / 'getting-started' / 'installation.md'
    INSTALLER = GUIDE.parent.parent / 'installer'

    def test_the_page_links_every_package_by_the_name_its_packager_gives_it(self):
        windows = (self.INSTALLER / 'win_installer.iss').read_text(encoding='utf-8-sig')
        linux = (self.INSTALLER / 'linux_packager.sh').read_text(encoding='utf-8')
        written = [name.replace('{#MyAppVersion}', '<version>') + '.exe'
                   for name in re.findall(r'^OutputBaseFilename=(\S+)', windows, re.MULTILINE)]
        name = re.search(r'^APPIMAGE_OUTPUT="\$SCRIPT_DIR/(\S+)"', linux, re.MULTILINE).group(1)
        application = re.search(r'^APP_NAME="(\S+)"', linux, re.MULTILINE).group(1)
        written.append(name.replace('$APP_NAME', application).replace('$APP_VERSION', '<version>'))
        linked = re.findall(r'https://github\.com/emruiz81/afternight/releases/download/v<version>/([^)\s]+)',
                            self.PAGE.read_text(encoding='utf-8'))
        self.assertEqual(sorted(linked), sorted(written))


class DataDrawnTests(FixtureCase):
    def configure(self, *changes):
        path = self.root / 'mkdocs.yml'
        text = path.read_text(encoding='utf-8')
        for old, new in changes:
            self.assertEqual(text.count(old), 1, old)
            text = text.replace(old, new)
        path.write_text(text, encoding='utf-8')

    # Crop is in two menus, and so in two groups; a reference page beside a process is no process.
    CROP = ('---\nkind: process\nmenu: [Process > Geometry > Crop, Image > Crop]\nsummary: Cuts the borders off.\n---\n'
            '# Crop an image\n')
    GROUPS = ('          - Histogram Transformation: processes/ht.md\n',
              '          - Histogram Transformation: processes/ht.md\n          - Terms: reference/terms.md\n'
              '      - Geometry & more:\n          - Crop: processes/crop.md\n'
              '      - Image menu:\n          - Crop: processes/crop.md\n')

    def add_groups(self):
        self.page('processes/crop.md', self.CROP)
        self.page('reference/terms.md', '---\nkind: reference\nsummary: More.\n---\n# Terms\n')
        self.configure(self.GROUPS)

    def test_the_catalog_lists_the_processes_of_each_group_under_their_names_in_the_menu(self):
        self.add_groups()
        self.build()
        html = self.site('processes/index.html')
        self.assertNotIn('All of them.', html)
        catalog = html[html.index('<article class="prose catalog">'):html.index('</article>')]
        self.assertEqual(re.findall(r'<h2 id="([^"]*)">([^<]*)</h2>', catalog),
                         [('stretching', 'Stretching'), ('geometry-more', 'Geometry &amp; more'),
                          ('image-menu', 'Image menu')])
        self.assertEqual(re.findall(r'<dt><a href="([^"]*)">([^<]*)</a></dt>', catalog),
                         [('ht.html', 'Histogram Transformation'), ('crop.html', 'Crop'), ('crop.html', 'Crop')])
        self.assertEqual(catalog.count('<dd>Cuts the borders off.</dd>'), 2)
        self.assertNotIn('Terms', catalog)

    def test_a_link_to_a_group_of_the_catalog_is_valid(self):
        self.page('reference/glossary.md', PAGES['reference/glossary.md'] +
                  '\nSee [them](../processes/index.md#stretching).\n')
        self.build()
        self.assertIn('href="../processes/index.html#stretching"', self.site('reference/glossary.html'))

    def test_the_menu_is_the_same_on_every_page_and_open_where_the_page_is(self):
        self.add_groups()
        self.build()

        def menu(relative):
            html = self.site(relative)
            return html[html.index('<nav class="site-menu"'):html.index('</nav>', html.index('<nav class="site-menu"'))]

        def opened(relative):
            return re.findall(r'<details open>\s*<summary>([^<]*)</summary>', menu(relative))

        def entries(relative):
            return re.findall(r'<a [^>]*>([^<]*)</a>', menu(relative))

        self.assertEqual(entries('index.html'), ['Overview', 'Histogram Transformation', 'Terms', 'Crop', 'Crop',
                                                 'Glossary'])
        for relative in ('processes/index.html', 'processes/ht.html', 'reference/glossary.html', '404.html'):
            self.assertEqual(entries(relative), entries('index.html'), relative)
        self.assertEqual(opened('index.html'), [])
        self.assertEqual(opened('404.html'), [])
        self.assertEqual(opened('processes/ht.html'), ['Processes', 'Stretching'])
        self.assertEqual(opened('reference/glossary.html'), ['Reference'])
        self.assertEqual(opened('processes/crop.html'), ['Processes', 'Geometry &amp; more', 'Image menu'])
        self.assertIn('<a href="ht.html" aria-current="page">Histogram Transformation</a>', menu('processes/ht.html'))

    def test_a_page_of_two_groups_is_one_page(self):
        self.add_groups()
        self.build()
        self.assertEqual(self.site('search/search_index.js').count('"l":"processes/crop.html"'), 1)
        self.assertIn('Find it in <strong>Process &gt; Geometry &gt; Crop</strong> or <strong>Image &gt; Crop</strong>.',
                      self.site('processes/crop.html'))

    def test_a_page_of_more_menus_than_a_sentence_holds_names_none(self):
        self.page('processes/ht.md', PAGES['processes/ht.md'].replace(
            'menu: Process > Intensity Transformations > Histogram Transformation', 'menu: [A, B, C, D]'))
        self.build()
        self.assertNotIn('Find it in', self.site('processes/ht.html'))

    def test_a_page_lists_its_sections_when_it_has_enough_to_choose_from(self):
        self.page('reference/glossary.md', PAGES['reference/glossary.md'] + '\n## B\n\n### Inside B\n\n## C\n')
        self.build()
        self.assertNotIn('On this page', self.site('reference/glossary.html'))
        self.page('reference/glossary.md', PAGES['reference/glossary.md'] +
                  '\n## B\n\n### Inside B\n\n## C\n\n## D & E\n')
        self.build()
        html = self.site('reference/glossary.html')
        listed = html[html.index('<nav class="on-page"'):html.index('</nav>', html.index('<nav class="on-page"'))]
        self.assertEqual(re.findall(r'<a href="([^"]*)">([^<]*)</a>', listed),
                         [('#linear', 'Linear'), ('#b', 'B'), ('#c', 'C'), ('#d-e', 'D &amp; E')])

    # A page written to the style guide states no summary: its first sentence is one.
    SHORT = ('---\nkind: process\nmenu: Edit > Trim...\nglance: {state: Any image.}\n---\n# Trim\n\n'
             'Cuts the **borders** off. It keeps the rest.\n\n1. Open it.\n\n## Settings\n\n'
             '| Setting | What it does |\n| --- | --- |\n| Width | The size. |\n\n## Good to know\n\n- Once.\n')

    def test_a_short_page_opens_with_what_it_is_for(self):
        self.page('processes/ht.md', self.SHORT)
        self.build()
        html = self.site('processes/ht.html')
        self.assertEqual(html.count('Cuts the <strong>borders</strong> off.'), 1)
        self.assertIn('<p class="summary">Cuts the <strong>borders</strong> off. It keeps the rest. Find it in '
                      '<strong>Edit &gt; Trim...</strong></p>', html)
        self.assertIn('<meta name="description" content="Cuts the borders off.">', html)
        self.assertIn('<div class="lead short">', html)
        self.assertNotIn('id="at-a-glance"', html)
        self.assertNotIn('as in every process', html)
        self.assertIn('"s":"Cuts the borders off."', self.site('search/search_index.js').replace('": "', '":"'))
        self.assertIn('Cuts the borders off.', self.site('processes/index.html'))

    def test_the_settings_of_a_short_page_lead_to_what_every_process_shares(self):
        self.page('processes/ht.md', self.SHORT)
        self.configure(('plugins: []\n', 'plugins: []\nextra:\n  guide_every_process: reference/glossary.md\n'))
        self.build()
        self.assertIn('<p class="shared">Everything else in the window works <a href="../reference/glossary.html">as in '
                      'every process</a>.</p>', self.site('processes/ht.html'))

    def test_the_home_page_draws_what_its_front_matter_names(self):
        self.build()
        html = self.site('index.html')
        self.assertNotIn('Welcome.', html)
        self.assertIn('<h1 id="the-guide">The guide</h1>', html)
        self.assertIn('<li><a href="reference/glossary.html"><b>Read the terms</b> <span>Every word.</span></a></li>',
                      html)
        self.assertIn('Stretch an image <span aria-hidden="true">-</span> <a href="processes/ht.html">Histogram '
                      'Transformation</a>, <a href="reference/glossary.html#linear">What linear is</a></li>', html)
        self.assertIn('<li><a href="processes/index.html">Overview</a></li>', html)
        self.assertEqual(html.count('id="guide-search"'), 1)

    def test_the_header_of_every_page_leads_to_the_downloads_and_searches_the_guide(self):
        self.build()
        self.assertNotIn('>Download</a>', self.site('processes/ht.html'))
        self.configure(('plugins: []\n', 'plugins: []\nextra:\n  guide_download: reference/glossary.md\n'))
        self.build()
        for relative, link in (('index.html', 'reference/glossary.html'),
                               ('processes/ht.html', '../reference/glossary.html'),
                               ('404.html', '/reference/glossary.html')):
            with self.subTest(relative):
                html = self.site(relative)
                self.assertIn('<a class="btn btn-primary download" href="%s">Download</a>' % link, html)
                self.assertEqual(html.count('id="guide-search"'), 1)

    def test_a_process_page_shows_no_glance_until_it_states_one(self):
        self.build()
        self.assertNotIn('id="at-a-glance"', self.site('processes/ht.html'))


class ComponentSiteTests(unittest.TestCase):
    """The fixture site under fixtures/components: every page kind and component, built strictly as it stands."""

    @classmethod
    def setUpClass(cls):
        cls.out = pathlib.Path(tempfile.mkdtemp())
        cls.addClassCleanup(shutil.rmtree, cls.out, True)
        previous = os.environ.pop('AFTERNIGHT_GUIDE_VERSION', None)
        try:
            build(load_config(config_file=str(COMPONENTS / 'mkdocs.yml'), strict=True, site_dir=str(cls.out)))
        finally:
            if previous is not None:
                os.environ['AFTERNIGHT_GUIDE_VERSION'] = previous

    def site(self, relative):
        return (self.out / relative).read_text(encoding='utf-8')

    def test_a_process_page_shows_its_facts_controls_and_pictures(self):
        html = self.site('processes/stretching/levels.html')
        self.assertIn('<figure class="an-figure an-wide"><div class="shotwrap"><a class="glightbox" '
                      'href="../../assets/window.png"', html)
        self.assertLess(html.index('<figure class="an-figure an-wide">'), html.index('id="at-a-glance"'))
        self.assertLess(html.index('id="at-a-glance"'), html.index('id="before-you-start"'))
        self.assertIn('<dt>Enabled when</dt>', html)
        self.assertIn('<dd>Linear data in, nonlinear out</dd>', html)
        self.assertIn('<ol class="steps">', html)
        self.assertEqual(html.count('<section class="ctls"'), 2)
        self.assertIn('id="ctl-channel"', html)
        self.assertIn('id="ctl-levels-options-channel"', html)
        self.assertIn('<figure class="an-figure an-pair">', html)
        self.assertIn('<dl class="tsc">', html)
        self.assertNotIn('fence-error', html)

    def test_a_process_page_without_a_glance_has_none(self):
        html = self.site('processes/stretching/soft-stretch.html')
        self.assertNotIn('id="at-a-glance"', html)
        self.assertIn('<dl class="tsc">', html)

    def test_the_catalog_and_the_home_page(self):
        catalog = self.site('processes/index.html')
        self.assertEqual(re.findall(r'<h2 id="([^"]*)">', catalog), ['calibration', 'stretching', 'geometry'])
        self.assertEqual(catalog.count('<dt><a href='), 4)
        home = self.site('index.html')
        self.assertIn('Finish your pictures</h1>', home)
        self.assertIn('<a href="start/first-stack.html#add-the-frames">Its step in First Stack</a>', home)
        self.assertIn('<a href="processes/index.html">Every process</a>', home)
        self.assertNotIn('this body is not shown', home)

    def test_a_tutorial_and_a_workflow(self):
        tutorial = self.site('start/first-stack.html')
        self.assertIn('<ul class="branches">', tutorial)
        # A wide picture stands above the steps rather than beside them.
        self.assertIn('<div class="tut tut-wide"><figure class="fig an-figure an-wide">', tutorial)
        self.assertIn('<li class="nopin"><h3 id="open-the-master">', tutorial)
        self.assertIn('<div class="admonition see">', tutorial)
        self.assertIn('<details class="wrong">', tutorial)
        self.assertIn('<div class="result">', tutorial)
        self.assertIn('<ul class="nextg">', tutorial)
        self.assertIn('<div class="tut nofig">', self.site('workflows/deep-sky.html'))

    def test_an_interface_page_and_plain_markdown(self):
        viewer = self.site('interface/viewer.html')
        self.assertIn('<figure class="an-figure an-wide">', viewer)
        self.assertIn('<dl class="tsc">', viewer)
        self.assertNotIn('class="steps"', viewer)
        markdown = self.site('reference/markdown.html')
        self.assertEqual(markdown.count('<div class="table-wrap" tabindex="0"><table>'), 1)
        self.assertIn('<div class="admonition see">', markdown)
        self.assertIn('<details class="wrong">', markdown)
        self.assertIn('<dl>', markdown)


class RedirectSiteTests(FixtureCase):
    def redirects(self, text):
        path = self.root / 'data' / 'redirects.yml'
        path.parent.mkdir(exist_ok=True)
        path.write_text(text, encoding='utf-8')

    def test_an_old_address_leads_to_the_page_that_took_its_place(self):
        self.redirects('processes/old/ht-reference.html: processes/ht.html#steps\n')
        self.build()
        page = self.site('processes/old/ht-reference.html')
        self.assertIn('url=../ht.html#steps"', page)
        self.assertIn('>Histogram Transformation</a>', page)

    def test_an_old_address_that_leads_nowhere_fails_naming_it(self):
        self.redirects('processes/old.html: processes/gone.html\n')
        self.assertBuildWarns('data/redirects.yml', 'processes/old.html', 'processes/gone.html')


class _Capture(logging.Handler):
    """Collects the guide's warnings while they still propagate to MkDocs, whose strict mode counts them; assertLogs
    would stop the propagation."""

    def __init__(self):
        super().__init__(logging.WARNING)
        self.messages = []

    def emit(self, record):
        self.messages.append(record.getMessage())


class WarningTests(FixtureCase):
    def test_front_matter_that_does_not_fit_fails_the_strict_build_naming_the_page(self):
        self.page('processes/ht.md', PAGES['processes/ht.md'].replace('kind: process\n', 'kind: process\nmasks: all\n'))
        self.assertBuildWarns('processes/ht.md', "`masks` is 'all'")

    def test_a_page_without_front_matter_fails_naming_the_page(self):
        self.page('reference/glossary.md', '# Glossary\n')
        self.assertBuildWarns('reference/glossary.md', 'no front matter')

    def test_an_unknown_kind_still_renders_as_a_reference_page(self):
        self.page('reference/glossary.md', '---\nkind: component\nsummary: The terms.\n---\n# Glossary\n')
        handler = self.capture()
        self.build(strict=False)
        self.assertTrue(any("`kind` is 'component'" in message for message in handler.messages), handler.messages)
        self.assertIn('kind-reference', self.site('reference/glossary.html'))

    CONTROLS = ('---\nkind: process\nmenu: Process > Intensity Transformations > Histogram '
                'Transformation\nsummary: Stretches the image.\n---\n# Histogram Transformation\n\n## Controls\n\n'
                '```controls\n%s```\n')
    COMBO = '- name: Channel\n  kind: combo\n  default: RGB\n  options: [RGB, Red]\n  effect: Chooses.\n'

    def test_a_valid_controls_block_builds(self):
        self.page('processes/ht.md', self.CONTROLS % self.COMBO)
        self.build()
        html = self.site('processes/ht.html')
        self.assertIn('<div class="ctl" id="ctl-channel">', html)

    def test_a_controls_block_that_is_not_yaml_fails_naming_the_page_and_the_line(self):
        self.page('processes/ht.md', self.CONTROLS % 'window: Levels\ncontrols:\n  - name: [unclosed\n')
        self.assertBuildWarns('processes/ht.md:13: controls block: the block is not valid YAML')

    def test_an_unknown_kind_fails_naming_the_control(self):
        self.page('processes/ht.md', self.CONTROLS % self.COMBO.replace('kind: combo', 'kind: dial'))
        self.assertBuildWarns('processes/ht.md:11: controls block: control "Channel": unknown kind `dial`')

    def test_a_combo_without_options_fails_naming_the_control(self):
        self.page('processes/ht.md', self.CONTROLS % self.COMBO.replace('  options: [RGB, Red]\n', ''))
        self.assertBuildWarns('processes/ht.md:11: controls block: control "Channel": a combo needs `options`')

    def test_a_combo_default_outside_its_options_fails(self):
        self.page('processes/ht.md', self.CONTROLS % self.COMBO.replace('default: RGB', 'default: Luminance'))
        self.assertBuildWarns('processes/ht.md', 'control "Channel": the default "Luminance" is not among its options')

    def test_a_figure_with_a_missing_image_fails(self):
        self.page('processes/ht.md', PAGES['processes/ht.md'] +
                  '\n```figure\nimage: ../absent.png\nalt: A.\ncaption: C.\n```\n')
        self.assertBuildWarns('processes/ht.md:18: figure block: image ../absent.png does not exist')

    def test_a_broken_block_shows_an_error_box_in_a_preview(self):
        self.page('processes/ht.md', self.CONTROLS % self.COMBO.replace('kind: combo', 'kind: dial'))
        self.capture()
        self.build(strict=False)
        self.assertIn('<div class="fence-error" role="alert">', self.site('processes/ht.html'))

    def test_a_home_page_that_names_no_page_or_no_heading_fails(self):
        self.page('index.md', '---\nkind: home\nstarts:\n  - {title: Gone, text: Gone., page: gone.md}\nwants:\n  - '
                  '{want: Read, pages: [reference/missing.md, reference/glossary.md#nonlinear]}\nmore: [other.md]\n---\n'
                  '# The guide\n')
        self.assertBuildWarns('index.md: `starts` names gone.md, which is no page of the nav',
                              'index.md: `wants` names reference/missing.md, which is no page of the nav',
                              'index.md: `wants` names reference/glossary.md#nonlinear, and the page has no such heading',
                              'index.md: `more` names other.md, which is no page of the nav')

    def test_a_download_page_the_guide_does_not_have_fails(self):
        path = self.root / 'mkdocs.yml'
        path.write_text(path.read_text(encoding='utf-8') + 'extra:\n  guide_download: gone.md\n', encoding='utf-8')
        self.assertBuildWarns('`extra.guide_download` names gone.md, which is no page of the nav')

    def test_a_logo_far_wider_than_the_header_draws_it_fails(self):
        # Only the header of a PNG file is read: its signature and the size its IHDR chunk states.
        (self.root / 'docs' / 'logo.png').write_bytes(
            b'\x89PNG\r\n\x1a\n' + struct.pack('>I', 13) + b'IHDR' + struct.pack('>II', 512, 512) + b'\x08\x06\0\0\0')
        self.assertBuildWarns('`theme.logo` (logo.png) is 512 px wide', 'within 128 px')


FENCES = """\
  - pymdownx.arithmatex:
      generic: true
  - pymdownx.superfences:
      custom_fences:
        - name: mermaid
          class: an-mermaid
          format: !!python/name:pymdownx.superfences.fence_code_format
"""

RUNTIMES = """\
extra:
  guide_runtimes:
    - class: an-mermaid
      scripts: [runtime/diagram.js, runtime/diagram-init.js]
    - class: arithmatex
      scripts: [runtime/math-config.js, runtime/math.js]
"""

DIAGRAM = '\n```mermaid\ngraph LR\n  A --> B\n```\n'


class RuntimeTests(FixtureCase):
    """The runtimes of `extra.guide_runtimes`: a page loads one only when its content has an element of its class."""

    def setUp(self):
        super().setUp()
        self.configure(RUNTIMES)
        for name in ('diagram', 'diagram-init', 'math-config', 'math'):
            self.page('runtime/%s.js' % name, '// %s\n' % name)

    def configure(self, runtimes):
        config = CONFIG.format(theme=(GUIDE / 'theme').as_posix(), hooks=(HOOKS / 'guide_hooks.py').as_posix())
        (self.root / 'mkdocs.yml').write_text(config.replace('  - pymdownx.superfences\n', FENCES) + runtimes,
                                              encoding='utf-8')

    def scripts(self, relative):
        return [source for source in re.findall(r'<script src="([^"]*)"', self.site(relative)) if 'runtime/' in source]

    def test_a_page_loads_a_runtime_only_when_its_content_uses_it(self):
        self.page('processes/ht.md', PAGES['processes/ht.md'] + DIAGRAM)
        self.page('reference/glossary.md', PAGES['reference/glossary.md'] + '\nInline $x^2$ and\n\n$$\ny = x\n$$\n')
        self.page('reference/both.md', '---\nkind: reference\nsummary: Both.\n---\n# Both\n\n$$\ny = x\n$$\n' + DIAGRAM)
        config = (self.root / 'mkdocs.yml').read_text(encoding='utf-8')
        (self.root / 'mkdocs.yml').write_text(config.replace(
            '      - Glossary: reference/glossary.md\n',
            '      - Glossary: reference/glossary.md\n      - Both: reference/both.md\n'), encoding='utf-8')
        self.build()
        self.assertIn(' class="an-mermaid">', self.site('processes/ht.html'))
        self.assertEqual(self.scripts('processes/ht.html'), ['../runtime/diagram.js', '../runtime/diagram-init.js'])
        self.assertEqual(self.scripts('reference/glossary.html'), ['../runtime/math-config.js', '../runtime/math.js'])
        self.assertEqual(self.scripts('reference/both.html'), ['../runtime/diagram.js', '../runtime/diagram-init.js',
                                                               '../runtime/math-config.js', '../runtime/math.js'])
        for plain in ('index.html', 'processes/index.html', '404.html'):
            self.assertEqual(self.scripts(plain), [], plain)
        # The runtimes come after the theme's own scripts, which they may rely on.
        html = self.site('processes/ht.html')
        self.assertLess(html.index('assets/guide/js/theme.js'), html.index('../runtime/diagram.js'))

    def test_a_class_the_page_only_writes_about_loads_nothing(self):
        self.page('reference/glossary.md', PAGES['reference/glossary.md'] + '\nThe class `an-mermaid` and the word '
                  'arithmatex.\n\n```html\n<pre class="an-mermaid">x</pre>\n```\n')
        self.build()
        self.assertEqual(self.scripts('reference/glossary.html'), [])

    def test_a_page_drawn_from_data_loads_no_runtime_for_a_body_it_does_not_show(self):
        self.page('index.md', PAGES['index.md'] + DIAGRAM)
        self.build()
        self.assertNotIn('an-mermaid', self.site('index.html'))
        self.assertEqual(self.scripts('index.html'), [])

    def test_a_runtime_that_names_a_script_the_docs_do_not_have_fails(self):
        (self.root / 'docs' / 'runtime' / 'math.js').unlink()
        self.assertBuildWarns('`extra.guide_runtimes`: the runtime of `arithmatex` names runtime/math.js, which is no '
                              'file of the docs folder')

    def test_runtimes_that_are_not_stated_as_the_hooks_read_them_fail(self):
        for runtimes in ('extra:\n  guide_runtimes:\n    - class: an-mermaid\n',
                         'extra:\n  guide_runtimes:\n    - {class: an-mermaid, scripts: []}\n',
                         'extra:\n  guide_runtimes:\n    - {class: an mermaid, scripts: [runtime/diagram.js]}\n',
                         'extra:\n  guide_runtimes:\n    - {class: an-mermaid, scripts: [/runtime/diagram.js]}\n',
                         'extra:\n  guide_runtimes:\n    - {class: a, scripts: [runtime/math.js]}\n'
                         '    - {class: a, scripts: [runtime/diagram.js]}\n',
                         'extra:\n  guide_runtimes: runtime/diagram.js\n'):
            with self.subTest(runtimes=runtimes):
                self.configure(runtimes)
                self.assertBuildWarns('`extra.guide_runtimes` must be a list of {class, scripts}')


class GuideConfigurationTests(unittest.TestCase):
    """The guide's own configuration."""

    def test_the_guide_brings_its_heavy_runtimes_by_page_and_none_with_every_page(self):
        config = load_config(config_file=str(GUIDE / 'mkdocs.yml'))
        self.assertEqual(list(config.extra_javascript), [])
        runtimes, problem = guide_model.page_runtimes(config.extra.get('guide_runtimes'))
        self.assertIsNone(problem)
        self.assertEqual([runtime.marker for runtime in runtimes], ['an-mermaid', 'arithmatex'])
        for runtime in runtimes:
            for script in runtime.scripts:
                self.assertTrue((pathlib.Path(config.docs_dir) / script).is_file(), script)


if __name__ == '__main__':
    unittest.main()
