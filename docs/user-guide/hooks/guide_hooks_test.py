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
    'index.md': '''---
kind: home
lead: From frames to a picture.
sky: {picture: logo.png, text: A nebula}
starts:
  - {title: Read the terms, text: Every word., icon: book, page: reference/glossary.md}
tasks:
  - title: Stretch
    picture: logo.png
    alt: Before and after.
    wants:
      - {want: Stretch an image, page: processes/ht.md}
      - {want: Know what it is, label: What linear is, page: "reference/glossary.md#linear"}
projects:
  - {title: Mosaic, text: Several panels., picture: logo.png, alt: Four panels., page: reference/glossary.md}
window:
  title: Find your way
  text: One window.
  picture: logo.png
  alt: The window.
  wants:
    - {want: See them all, page: processes/index.md}
more:
  - {title: All processes, text: By menu., icon: grid, page: processes/index.md}
---
# The guide

Welcome.
''',
    'processes/index.md': '---\nkind: catalog\nsummary: Every process.\n---\n# Processes\n\nAll of them.\n',
    'processes/ht.md': ('---\nkind: process\nmenu: Process > Intensity Transformations > Histogram '
                        'Transformation\nsearch: [brighten]\n---\n# Histogram Transformation\n\nStretches the '
                        'image.\n\n## Steps\n\n| A | B |\n| --- | --- |\n| 1 | 2 |\n'),
    'reference/glossary.md': '---\nkind: reference\n---\n# Glossary\n\nThe terms.\n\n## Linear\n\nData.\n',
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

    INSTALL = ('---\nkind: reference\n---\n# Install\n\nVersion <version>. Free.\n\n'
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
    CROP = ('---\nkind: process\nmenu: [Process > Geometry > Crop, Image > Crop]\n---\n# Crop an image\n\nCuts the '
            'borders off.\n')
    GROUPS = ('          - Histogram Transformation: processes/ht.md\n',
              '          - Histogram Transformation: processes/ht.md\n          - Terms: reference/terms.md\n'
              '      - Geometry & more:\n          - Crop: processes/crop.md\n'
              '      - Image menu:\n          - Crop: processes/crop.md\n')

    def add_groups(self):
        self.page('processes/crop.md', self.CROP)
        self.page('reference/terms.md', '---\nkind: reference\n---\n# Terms\n\nMore.\n')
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

    TRIM = ('---\nkind: process\nmenu: Edit > Trim...\nglance: {state: Any image.}\n---\n# Trim\n\n'
             'Cuts the **borders** off. It keeps the rest.\n\n1. Open it.\n\n## Settings\n\n'
             '| Setting | What it does |\n| --- | --- |\n| Width | The size. |\n\n## Good to know\n\n- Once.\n')

    def test_a_page_opens_with_what_it_is_for(self):
        self.page('processes/ht.md', self.TRIM)
        self.build()
        html = self.site('processes/ht.html')
        self.assertEqual(html.count('Cuts the <strong>borders</strong> off.'), 1)
        self.assertIn('<p class="summary">Cuts the <strong>borders</strong> off. It keeps the rest. Find it in '
                      '<strong>Edit &gt; Trim...</strong></p>', html)
        self.assertIn('<meta name="description" content="Cuts the borders off.">', html)
        self.assertIn('<div class="lead">', html)
        self.assertNotIn('as in every process', html)
        self.assertIn('"s":"Cuts the borders off."', self.site('search/search_index.js').replace('": "', '":"'))
        self.assertIn('Cuts the borders off.', self.site('processes/index.html'))

    def test_the_settings_of_a_process_lead_to_what_every_process_shares(self):
        self.page('processes/ht.md', self.TRIM)
        self.configure(('plugins: []\n', 'plugins: []\nextra:\n  guide_every_process: reference/glossary.md\n'))
        self.build()
        self.assertIn('<p class="shared">Everything else in the window works <a href="../reference/glossary.html">as in '
                      'every process</a>.</p>', self.site('processes/ht.html'))

    def test_the_home_page_draws_what_its_front_matter_names(self):
        self.build()
        html = self.site('index.html')
        self.assertNotIn('Welcome.', html)
        self.assertIn('<h1 id="the-guide">The guide</h1>', html)
        self.assertIn('<p class="lead">From frames to a picture.</p>', html)
        self.assertRegex(html, r'<li><a href="reference/glossary\.html"><i><svg.*?</svg></i><b>Read the terms</b> '
                               r'<span>Every word\.</span></a></li>')
        self.assertIn('<li><a href="processes/ht.html"><b>Stretch an image</b> <span>Histogram Transformation</span>'
                      '</a></li>', html)
        self.assertIn('<li><a href="reference/glossary.html#linear"><b>Know what it is</b> <span>What linear is</span>'
                      '</a></li>', html)
        self.assertIn('<img src="logo.png" alt="Before and after." width="128" height="128" loading="lazy">', html)
        self.assertIn('alt="Four panels." width="128" height="128" loading="lazy"><b>Mosaic</b>', html)
        self.assertIn('<b>See them all</b> <span>Overview</span>', html)
        self.assertIn('<b>All processes</b> <span>By menu.</span>', html)
        self.assertEqual(html.count('<svg viewBox="0 0 24 24" aria-hidden="true"></svg>'), 0)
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

    def test_a_process_page_shows_its_picture_its_steps_and_its_settings(self):
        html = self.site('processes/stretching/levels.html')
        places = [html.index(part) for part in (
            '<p class="summary">Sets where black', '<figure class="an-figure an-wide"><div class="shotwrap"><a '
            'class="glightbox" href="../../assets/window.png"', '<ol>', '<h2 id="settings">', '<table class="settings">',
            '<figure class="an-figure an-pair">', '<p class="shared">', '<h2 id="good-to-know">', '<p class="credits">')]
        self.assertEqual(places, sorted(places))
        self.assertEqual(html.count('<table class="settings">'), 2)
        self.assertNotIn('fence-error', html)

    def test_a_process_page_without_a_picture_or_settings_builds(self):
        html = self.site('processes/stretching/soft-stretch.html')
        self.assertIn('<p class="summary">Bends the range gently.', html)
        self.assertNotIn('<figure', html)
        self.assertNotIn('class="shared"', html)

    def test_the_catalog_and_the_home_page(self):
        catalog = self.site('processes/index.html')
        self.assertEqual(re.findall(r'<h2 id="([^"]*)">', catalog), ['calibration', 'stretching', 'geometry'])
        self.assertEqual(catalog.count('<dt><a href='), 4)
        home = self.site('index.html')
        self.assertIn('Finish your pictures</h1>', home)
        self.assertIn('<a href="start/first-stack.html#add-the-frames"><b>Add frames</b> <span>Its step in First Stack'
                      '</span></a>', home)
        self.assertIn('<b>Every process</b> <span>By its group</span>', home)
        self.assertNotIn('this body is not shown', home)

    def test_every_other_kind_and_plain_markdown(self):
        for relative, kind in (('start/first-stack.html', 'tutorial'), ('workflows/deep-sky.html', 'workflow'),
                               ('interface/viewer.html', 'interface'), ('reference/markdown.html', 'reference')):
            with self.subTest(relative):
                html = self.site(relative)
                self.assertIn('kind-' + kind, html)
                self.assertIn('<p class="summary">', html)
        self.assertIn('<figure class="an-figure an-wide">', self.site('start/first-stack.html'))
        self.assertIn('<kbd class="key-control">', self.site('interface/viewer.html'))
        markdown = self.site('reference/markdown.html')
        self.assertEqual(markdown.count('<div class="table-wrap" tabindex="0"><table>'), 1)
        self.assertIn('<div class="admonition warning">', markdown)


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
        self.page('reference/glossary.md', '---\nkind: component\n---\n# Glossary\n\nThe terms.\n')
        handler = self.capture()
        self.build(strict=False)
        self.assertTrue(any("`kind` is 'component'" in message for message in handler.messages), handler.messages)
        self.assertIn('kind-reference', self.site('reference/glossary.html'))

    def figure(self, source):
        self.page('processes/ht.md', PAGES['processes/ht.md'] + '\n```figure\n%s```\n' % source)

    def test_a_figure_with_a_missing_image_fails(self):
        self.figure('image: ../absent.png\nalt: A.\n')
        self.assertBuildWarns('processes/ht.md:17: figure block: image ../absent.png does not exist')

    def test_a_figure_that_is_not_yaml_fails_naming_the_page_and_the_line(self):
        self.figure('image: ../logo.png\nalt: [unclosed\n')
        self.assertBuildWarns('processes/ht.md:18: figure block: the block is not valid YAML')

    def test_a_broken_figure_shows_an_error_box_in_a_preview(self):
        self.figure('image: ../logo.png\n')
        self.capture()
        self.build(strict=False)
        self.assertIn('<div class="fence-error" role="alert">', self.site('processes/ht.html'))

    def test_a_home_page_that_names_no_page_or_no_heading_fails(self):
        self.page('index.md', PAGES['index.md'].replace('icon: book, page: reference/glossary.md', 'icon: book, page: gone.md')
                  .replace('page: processes/ht.md', 'page: reference/missing.md').replace('#linear', '#nonlinear')
                  .replace('icon: grid, page: processes/index.md', 'icon: grid, page: other.md'))
        self.assertBuildWarns('index.md: `starts` names gone.md, which is no page of the nav',
                              'index.md: `tasks` names reference/missing.md, which is no page of the nav',
                              'index.md: `tasks` names reference/glossary.md#nonlinear, and the page has no such heading',
                              'index.md: `more` names other.md, which is no page of the nav')

    def test_a_home_page_that_shows_no_picture_of_the_guide_fails(self):
        self.page('index.md', PAGES['index.md'].replace('sky: {picture: logo.png', 'sky: {picture: gone.webp'))
        self.assertBuildWarns('index.md: `sky` shows gone.webp, which is no picture of the docs folder')

    def test_a_download_page_the_guide_does_not_have_fails(self):
        path = self.root / 'mkdocs.yml'
        path.write_text(path.read_text(encoding='utf-8') + 'extra:\n  guide_download: gone.md\n', encoding='utf-8')
        self.assertBuildWarns('`extra.guide_download` names gone.md, which is no page of the nav')

    def test_a_logo_far_wider_than_the_header_draws_it_fails(self):
        # Only the header of a PNG file is read: its signature and the size its IHDR chunk states.
        (self.root / 'docs' / 'logo.png').write_bytes(
            b'\x89PNG\r\n\x1a\n' + struct.pack('>I', 13) + b'IHDR' + struct.pack('>II', 512, 512) + b'\x08\x06\0\0\0')
        self.assertBuildWarns('`theme.logo` (logo.png) is 512 px wide', 'within 128 px')


class GuideConfigurationTests(unittest.TestCase):
    """The guide's own configuration."""

    def test_the_guide_loads_no_script_beside_its_themes(self):
        self.assertEqual(list(load_config(config_file=str(GUIDE / 'mkdocs.yml')).extra_javascript), [])


if __name__ == '__main__':
    unittest.main()
