# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for check_user_guide.

Run with:
    python build/scripts/tools/check_user_guide_test.py

Every rule has a site, or a page, that passes and one that fails; the cases plant them in a temporary directory.
The rules of the writing system have a guide with a page on each template, and a copy of it broken for each rule.
"""

from __future__ import annotations

import io
import json
import os
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import unittest.mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import check_user_guide as guide  # noqa: E402


class SiteCase(unittest.TestCase):
    """A small built site: a home page, a page in a folder, a stylesheet, a script, an image and a font."""

    def setUp(self):
        self.site = pathlib.Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.site, True)
        self.write('index.html', '<html><body><a href="guide/page.html">Page</a></body></html>\n')
        self.write('guide/page.html', '<html><body><a href="../index.html">Home</a></body></html>\n')
        self.write('assets/site.css', 'body { color: black; }\n')
        self.write('assets/site.js', '"use strict";\n')
        self.write('assets/images/logo.png', 'png')
        self.write('assets/images/logo@2x.png', 'png')
        self.write('assets/fonts/face.woff2', 'woff2')
        self.write('assets/images/a b.png', 'png')

    def write(self, relative, text):
        path = self.site / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding='utf-8', newline='')

    def findings(self):
        return guide.check_site(str(self.site), 'site')[0]

    def assertClean(self):
        self.assertEqual([str(finding) for finding in self.findings()], [])

    def assertFinding(self, path, line, *fragments):
        findings = self.findings()
        self.assertEqual(len(findings), 1, [str(finding) for finding in findings])
        finding = findings[0]
        self.assertEqual((finding.path, finding.line, finding.rule, finding.severity), ('site/' + path, line, 'R1',
                                                                                         'error'))
        for fragment in fragments:
            self.assertIn(fragment, finding.message)


class PassingSiteTests(SiteCase):
    def test_the_base_site_is_clean(self):
        self.assertClean()

    def test_every_kind_of_local_reference_resolves(self):
        self.write('guide/page.html', '\n'.join([
            '<html><head>',
            '<link rel="stylesheet" href="../assets/site.css">',
            '<link rel="icon" href="../assets/images/logo.png">',
            '<link rel="canonical" href="https://docs.example.org/guide/page.html">',
            '<link rel="alternate" href="https://example.org/feed.xml">',
            '<script src="../assets/site.js?v=3"></script>',
            '<style>@font-face { src: url("../assets/fonts/face.woff2") format("woff2"); }</style>',
            '</head><body>',
            '<a href="#top">Top</a> <a href="../index.html#start">Home</a> <a href="">Here</a>',
            '<a href="https://github.com/example/example">Source</a> <a href="mailto:a@example.org">Mail</a>',
            '<img src="../assets/images/logo.png"',
            ' srcset="../assets/images/logo.png 1x, ../assets/images/logo@2x.png 2x">',
            '<img src="../assets/images/a%20b.png" alt="">',
            '<img src="data:image/png;base64,AAAA" alt="">',
            '<div style="background: url(\'../assets/images/logo.png\')"></div>',
            '<svg><use href="#icon"></use></svg>',
            '</body></html>',
        ]) + '\n')
        self.assertClean()

    def test_stylesheet_references_resolve_from_the_stylesheet(self):
        self.write('assets/site.css', '@import "more.css";\n@font-face { src: url(fonts/face.woff2); }\n'
                   '/* url(missing.woff2) in a comment is not a reference */\n'
                   '.icon { background: url("data:image/svg+xml;utf8,<svg/>"); mask: url(#shape); }\n')
        self.write('assets/more.css', 'a { color: blue; }\n')
        self.assertClean()

    def test_the_404_page_names_files_from_the_site_root(self):
        self.write('404.html', '<html><head><link rel="stylesheet" href="/assets/site.css"></head>\n'
                   '<body><a href="/guide/page.html">Page</a> <a href="/">Home</a></body></html>\n')
        self.assertClean()


class FailingSiteTests(SiteCase):
    def test_a_missing_page_is_reported_with_its_line(self):
        self.write('guide/page.html', '<html><body>\n<p>Intro</p>\n<a href="gone.html">Gone</a>\n</body></html>\n')
        self.assertFinding('guide/page.html', 3, '<a href>', 'gone.html', 'not in the site')

    def test_a_remote_script_is_refused(self):
        self.write('index.html', '<script src="https://cdn.example.org/lib.js"></script>\n')
        self.assertFinding('index.html', 1, '<script src>', 'from the network')

    def test_a_remote_stylesheet_is_refused(self):
        self.write('index.html', '<link rel="stylesheet" href="https://fonts.example.org/css">\n')
        self.assertFinding('index.html', 1, '<link href>', 'from the network')

    def test_a_preconnect_counts_as_loading(self):
        self.write('index.html', '<link rel="preconnect" href="https://fonts.example.org">\n')
        self.assertFinding('index.html', 1, 'from the network')

    def test_a_protocol_relative_image_is_refused(self):
        self.write('index.html', '<img src="//img.example.org/badge.svg" alt="">\n')
        self.assertFinding('index.html', 1, '<img src>', 'from the network')

    def test_a_remote_srcset_candidate_is_refused(self):
        self.write('index.html', '<img src="assets/images/logo.png" '
                   'srcset="assets/images/logo.png 1x, https://img.example.org/logo.png 2x">\n')
        self.assertFinding('index.html', 1, '<img srcset>', 'https://img.example.org/logo.png')

    def test_a_remote_url_in_a_style_attribute_is_refused(self):
        self.write('index.html', '<div style="background: url(https://img.example.org/sky.png)"></div>\n')
        self.assertFinding('index.html', 1, '<div style>', 'from the network')

    def test_a_remote_font_in_a_style_element_is_refused_on_its_own_line(self):
        self.write('index.html', '<html><head>\n<style>\nbody { margin: 0; }\n'
                   '@font-face { src: url("https://fonts.example.org/f.woff2"); }\n</style>\n</head></html>\n')
        self.assertFinding('index.html', 4, '<style>', 'from the network')

    def test_a_remote_url_in_a_stylesheet_is_refused(self):
        self.write('assets/site.css',
                   'body { margin: 0; }\n@font-face { src: url(https://fonts.example.org/f.woff2); }\n')
        self.assertFinding('assets/site.css', 2, 'url()', 'from the network')

    def test_a_remote_import_in_a_stylesheet_is_refused(self):
        self.write('assets/site.css', '@import url("https://fonts.example.org/css");\n')
        self.assertFinding('assets/site.css', 1, 'from the network')

    def test_a_missing_stylesheet_import_is_reported(self):
        self.write('assets/site.css', '\n@import "missing.css";\n')
        self.assertFinding('assets/site.css', 2, '@import', 'missing.css', 'not in the site')

    def test_a_root_relative_reference_is_refused(self):
        self.write('guide/page.html', '<img src="/assets/images/logo.png" alt="">\n')
        self.assertFinding('guide/page.html', 1, 'root-relative')

    def test_a_folder_is_refused(self):
        self.write('index.html', '<a href="guide/">Guide</a>\n')
        self.assertFinding('index.html', 1, 'a folder')

    def test_a_reference_outside_the_site_is_refused(self):
        self.write('index.html', '<a href="../outside.html">Out</a>\n')
        self.assertFinding('index.html', 1, 'outside the site')

    def test_a_file_url_is_refused(self):
        self.write('index.html', '<img src="file:///C:/guide/logo.png" alt="">\n')
        self.assertFinding('index.html', 1, 'file: URL')

    def test_a_drive_path_is_refused(self):
        self.write('index.html', '<img src="C:/guide/logo.png" alt="">\n')
        self.assertFinding('index.html', 1, 'absolute path')

    def test_a_reference_in_another_case_is_refused(self):
        self.write('index.html', '<img src="assets/images/Logo.png" alt="">\n')
        self.assertFinding('index.html', 1, 'another spelling of its case')

    def test_a_missing_local_link_relation_is_reported(self):
        self.write('index.html', '<link rel="next" href="guide/next.html">\n')
        self.assertFinding('index.html', 1, '<link href>', 'not in the site')

    def test_a_404_page_still_refuses_what_is_missing_and_what_is_remote(self):
        self.write('404.html', '<link rel="stylesheet" href="/assets/gone.css">\n'
                   '<script src="https://cdn.example.org/lib.js"></script>\n')
        findings = self.findings()
        self.assertEqual([(finding.path, finding.line) for finding in findings],
                         [('site/404.html', 1), ('site/404.html', 2)], [str(finding) for finding in findings])

    def test_only_the_root_404_page_may_be_root_relative(self):
        self.write('guide/404.html', '<a href="/index.html">Home</a>\n')
        self.assertFinding('guide/404.html', 1, 'root-relative')


REAL_DATA = {name: (pathlib.Path(guide.REPO_ROOT) / 'docs' / 'user-guide' / 'data' / name).read_text(
    encoding='utf-8') for name in ('limits.yml', 'vocabulary.yml')}
# The guide's own allowances name its pages, which a test's guide does not have: a test starts from none.
REAL_DATA['vocabulary.yml'] = re.sub(r'(?ms)^allow:.*\Z', 'allow: []\n', REAL_DATA['vocabulary.yml'])
# And the searches the guide answers.
REAL_DATA['searches.yml'] = 'first: 1\nsearches:\n  terms: [reference/glossary.md]\n'


ACTION_IDS = '''\
namespace an::ui::shell::ids
{
inline constexpr std::string_view kHT = "actionHT";
inline constexpr std::string_view kCurves = "actionCurves";
inline constexpr std::string_view kNegative = "actionNegative";
inline constexpr std::string_view kZoom = "actionZoom";
} // namespace an::ui::shell::ids
'''

ACTION_CATALOGUE = '''\
constexpr ActionSpec kSpecs[] = {
    {.id = ids::kHT, .text = "Histogram Transformation", .group = ActionGroup::Process},
    {.id = ids::kCurves, .text = "Curves Transformation", .group = ActionGroup::Process},
    {.id = ids::kNegative, .text = "Negative Transformation", .group = ActionGroup::Process},
    {.id = ids::kZoom, .text = "Zoom &In", .group = ActionGroup::Image, .shortcut = "Ctrl++"},
};
'''

# The Negative item is on line 15, where a finding about it is reported.
MENU_TREE = '''\
namespace an::ui::shell
{
constexpr MenuItem kProcessItems[] = {
    {MenuItemKind::Menu, "menuStretch"},
    {MenuItemKind::Menu, "menuAdjustments"},
};

constexpr MenuItem kStretchItems[] = {
    {MenuItemKind::Action, ids::kHT},
    {MenuItemKind::Action, ids::kCurves},
};

constexpr MenuItem kAdjustmentsItems[] = {
    {MenuItemKind::Separator, {}},
    {MenuItemKind::Action, ids::kNegative},
};

constexpr MenuItem kImageItems[] = {
    {MenuItemKind::Action, ids::kZoom},
};

constexpr MenuNode kMenus[] = {
    {"menuProcess", "&Process", false, true, kProcessItems},
    {"menuStretch", "Intensity Transformations", false, true, kStretchItems},
    {"menuAdjustments", "Adjustments", false, true, kAdjustmentsItems},
    {"menuRecent", "Recent", true, false, {}},
    {"menuImage", "Image", false, true, kImageItems},
};

constexpr std::string_view kTopLevel[] = {"menuProcess", "menuImage"};
} // namespace an::ui::shell
'''

REGISTRY = '''\
void registerBuiltins()
{
    AN_REGISTER_PROCESS_SINGLE(kCategoryToneBrightness, actionHT, histogramTransformation,
                               facts);
    AN_REGISTER_PROCESS_SINGLE(kCategoryToneBrightness, actionCurves, curvesTransformation, facts);
}

constexpr std::string_view kNonInteractiveHelpPage = "processes/adjustments.html";

constexpr HelpPage kHelpPages[] = {
    {"actionHT", "processes/ht.html"},
    {"actionCurves", "processes/curves.html"},
};
'''

# The channel and conversion commands are the rows of a table, which the registry registers a command for each of by
# walking it.
CHANNEL_WALK = '''\
    for (const process_utils::ChannelAction& action : process_utils::channelActions())
    {
        registerChannelActionDescriptor(kCategoryNonInteractive, action);
    }
'''


def channel_table(*rows):
    """The table of channel and conversion commands, a row a line from line 4."""
    return ('namespace\n{\nconstexpr std::array<ChannelAction, %du> kActions{\n' % len(rows) +
            ''.join('    %s,\n' % row for row in rows) + '};\n} // namespace\n')


# A row of each form the table writes: an extraction, a conversion and one spelled field by field.
RED_ROW = 'extract("actionExtract_Red", {kRed}, 1u, "Extracting red channel from sequence ")'
CONVERT_ROW = 'convert("actionConvert_to_8_bit", an::SampleType::UInt8, " - CONV_8_UINT", "8 bits", " to 8 bits")'
NEGATIVE_ROW = 'extract("actionNegative", {kRed}, 1u, "Extracting red channel from sequence ")'
ZOOM_ROW = 'ChannelAction{.action = "actionZoom",\n                  .kind = ChannelActionKind::ChromaView}'

MKDOCS = '''\
site_name: Test guide
docs_dir: docs/en
theme:
  name: null
  logo: assets/images/logo.png
markdown_extensions:
  - pymdownx.superfences:
      format: !!python/name:pymdownx.superfences.fence_code_format
nav:
  - Home: index.md
  - Processes:
      - Intensity Transformations:
          - Histogram Transformation: processes/ht.md
          - Curves Transformation: processes/curves.md
      - Adjustments:
          - Adjustments: processes/adjustments.md
  - Glossary: reference/glossary.md
  - File Formats: reference/formats.md
'''

def small_process(title, menu, opening, picture, shown=''):
    """A small process page: `shown` goes under its steps."""
    return '''\
---
kind: process
menu: %s
preview: real-time
sequences: true
masks: post-blend
external: none
glance: {state: Any image.}
derived: false
---
# %s

%s

```figure
image: ../assets/images/%s
alt: The window.
```

1. Open the process from the menu.
2. Choose **Apply**.
%s
## Good to know

- Run it once.
''' % (menu, title, opening, picture, shown)


HOME = '''---
kind: home
lead: From frames to a picture.
sky: {picture: assets/images/ht.png, text: A nebula}
starts:
  - {title: Terms, text: What a word means., icon: book, page: reference/glossary.md}
tasks:
  - title: Stretch
    picture: assets/images/ht.png
    alt: An image before and after.
    wants:
      - {want: Stretch an image, page: processes/ht.md}
projects:
  - {title: Formats, text: One night., picture: assets/images/ht.png, alt: A galaxy., page: reference/formats.md}
window:
  title: Find your way
  text: One window.
  picture: assets/images/ht.png
  alt: The window.
  wants:
    - {want: Name a word, label: Terms, page: reference/glossary.md}
more:
  - {title: Formats, text: The files., icon: grid, page: reference/formats.md}
---
# The guide
'''

PAGES = {
    'index.md': HOME,
    'processes/ht.md': small_process('Histogram Transformation', 'Process > Intensity Transformations > '
                                     'Histogram Transformation', 'Stretches the image.', 'ht.png'),
    'processes/curves.md': small_process('Curves Transformation', 'Process > Intensity Transformations > '
                                         'Curves Transformation', 'Reshapes tone.', 'window.png'),
    'processes/adjustments.md': small_process('Adjustments', 'Process > Adjustments', 'Immediate actions.',
                                              'window.png', '\n```bash\n# not a heading\n![x](missing.png)\n```\n'),
    'reference/glossary.md': '---\nkind: reference\n---\n# Glossary\n\nThe terms.\n',
    'reference/formats.md': '---\nkind: reference\n---\n# File Formats\n\nThe files.\n',
}
# The record of where each picture comes from: beside the guide's pages, not one of them.
LEDGER = 'docs/user-guide/MEDIA_PROVENANCE.md'
PICTURES = ('# Media Provenance\n\n| Picture | Source |\n| --- | --- |\n| `assets/images/ht.png` | Captured |\n'
            '| `assets/images/window.png` | Captured |\n')
# The line of a small process page that says whether it is derived.
DERIVED_LINE = 9


def png(width, height, weight=0):
    """The bytes of a file that opens as a PNG image of this size, padded to `weight` bytes."""
    data = b'\x89PNG\r\n\x1a\n' + b'\x00\x00\x00\rIHDR' + struct.pack('>II', width, height)
    return data + b'\0' * max(0, weight - len(data))


class GuideCase(unittest.TestCase):
    """A repository with the application sources R4 reads and a guide of six pages that passes every rule: a home
    page, three process pages, the glossary and a reference page."""

    def setUp(self):
        self.root = pathlib.Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.root, True)
        self.write('src/AfterNightShellCore/actions/ActionIds.h', ACTION_IDS)
        self.write('src/AfterNightShellCore/actions/ActionCatalogue.cpp', ACTION_CATALOGUE)
        self.write('src/AfterNightShellCore/actions/MenuTree.cpp', MENU_TREE)
        self.write('src/AfterNightProcesses/app/ProcessRegistryBuiltins.cpp', REGISTRY)
        self.write('README.md', '# Repository\n')
        self.write('docs/user-guide/mkdocs.yml', MKDOCS)
        for name, text in REAL_DATA.items():
            self.write('docs/user-guide/data/' + name, text)
        for relative, text in PAGES.items():
            self.page(relative, text)
        self.write(LEDGER, PICTURES)
        self.write('docs/user-guide/docs/en/assets/images/logo.png', 'png')
        self.image('assets/images/ht.png', png(800, 600))
        self.image('assets/images/window.png', png(800, 600))

    def write(self, relative, text):
        path = self.root / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding='utf-8', newline='')
        return path

    def page(self, relative, text):
        return self.write('docs/user-guide/docs/en/' + relative, text)

    def image(self, relative, data):
        path = self.root / 'docs/user-guide/docs/en' / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        return path

    def channel_rows(self, *rows, walked=True):
        """Writes the table of channel and conversion commands with `rows`, and the registry walking it as its last
        registration - or, `walked` false, not walking it."""
        self.write('src/AfterNightProcesses/processes/ChannelActions.cpp', channel_table(*rows))
        if walked:
            path = self.root / 'src/AfterNightProcesses/app/ProcessRegistryBuiltins.cpp'
            self.write('src/AfterNightProcesses/app/ProcessRegistryBuiltins.cpp',
                       path.read_text(encoding='utf-8').replace('}\n', CHANNEL_WALK + '}\n', 1))

    def image_menu(self):
        """Puts the Adjustments page in the Image menu as well, in its `menu` and in the nav."""
        entry = '          - Adjustments: processes/adjustments.md\n'
        self.assertEqual(MKDOCS.count(entry), 1)
        self.page('processes/adjustments.md', PAGES['processes/adjustments.md'].replace(
            'menu: Process > Adjustments', 'menu:\n  - Process > Adjustments\n  - Image'))
        self.write('docs/user-guide/mkdocs.yml', MKDOCS.replace(entry, entry + '      - Image menu:\n' + entry))

    def picture(self, relative):
        """Plants a picture a page may show: a PNG file with its row in the media provenance."""
        self.image(relative, png(800, 600))
        self.write(LEDGER, PICTURES + '| `%s` | Captured |\n' % relative)

    def run_main(self, *arguments):
        stream = io.StringIO()
        code = guide.main(['--repo', str(self.root)] + list(arguments), stream)
        return code, stream.getvalue()

    def findings(self, rule, *arguments):
        code, output = self.run_main(*arguments)
        return code, [line for line in output.splitlines() if ': %s ' % rule in line]

    def assertOneFinding(self, rule, path, line, *fragments):
        code, found = self.findings(rule)
        self.assertEqual(len(found), 1, found)
        self.assertIn('%s:%d: %s ' % (path, line, rule), found[0].replace('\\', '/'))
        for fragment in fragments:
            self.assertIn(fragment, found[0])
        return code


class CleanGuideTests(GuideCase):
    def test_a_complete_guide_passes_and_reports_what_it_read(self):
        code, output = self.run_main()
        self.assertEqual(code, 0, output)
        for rule in ('R2 front matter', 'R3 nav and H1', 'R4 menu parity', 'R5 images',
                     'R6 credits of derived pages', 'R15 help pages') + WRITING_RULES:
            self.assertIn('%s: 0 error(s), 0 warning(s)' % rule, output)
        self.assertNotRegex(output, r':\d+: R\d+ ')
        self.assertIn('6 pages: 1 home, 3 process, 2 reference; 0 derived', output)
        self.assertIn('help: 2 of 2 registered actions open a page of their own, 0 the page of the non-interactive '
                      'operations', output)
        self.assertIn("menus: 3 of 3 registered actions and other Process menu actions on a page's `menu`", output)
        self.assertIn('R1 and R17 not run', output)


class FrontMatterRuleTests(GuideCase):
    def test_a_page_without_front_matter_fails(self):
        self.page('reference/glossary.md', '# Glossary\n')
        self.assertEqual(self.assertOneFinding('R2', 'reference/glossary.md', 1, 'no front matter'), 1)

    def test_invalid_yaml_fails(self):
        self.page('reference/glossary.md', '---\nkind: [open\n---\n# Glossary\n')
        self.assertOneFinding('R2', 'reference/glossary.md', 1, 'not valid YAML')

    def test_an_unknown_value_is_reported_on_its_line(self):
        self.page('processes/curves.md', PAGES['processes/curves.md'].replace('masks: post-blend', 'masks: all'))
        self.assertOneFinding('R2', 'processes/curves.md', 6, "`masks` is 'all'")

    def test_a_key_of_another_kind_fails(self):
        self.page('reference/glossary.md', '---\nkind: reference\nmasks: none\n---\n# Glossary\n\nThe terms.\n')
        self.assertOneFinding('R2', 'reference/glossary.md', 3, '`masks` does not apply to a reference page')

    def test_a_missing_required_key_fails(self):
        self.page('processes/curves.md', PAGES['processes/curves.md'].replace(
            'menu: Process > Intensity Transformations > Curves Transformation\n', ''))
        code, found = self.findings('R2')
        self.assertEqual((code, len(found)), (1, 1), found)
        self.assertIn('a process page needs `menu`', found[0])


class NavRuleTests(GuideCase):
    def test_a_page_outside_the_nav_fails(self):
        self.page('reference/extra.md', '---\nkind: reference\n---\n# Extra\n\nMore.\n')
        self.assertOneFinding('R3', 'reference/extra.md', 1, 'not in the nav')

    def test_a_nav_entry_without_a_page_fails_on_its_line(self):
        (self.root / 'docs/user-guide/docs/en/reference/glossary.md').unlink()
        self.assertOneFinding('R3', 'mkdocs.yml', 17, 'reference/glossary.md, which is not a page')

    def test_two_h1_headings_fail_on_the_second(self):
        self.page('reference/glossary.md', '---\nkind: reference\n---\n# Glossary\n\nThe terms.\n\n# Again\n')
        self.assertOneFinding('R3', 'reference/glossary.md', 8, '2 H1 headings, at lines 4, 8')

    def test_a_page_without_an_h1_fails(self):
        self.page('reference/glossary.md', '---\nkind: reference\n---\n## Terms\n')
        self.assertOneFinding('R3', 'reference/glossary.md', 4, 'no H1')

    def navigate(self, old, new):
        self.assertEqual(MKDOCS.count(old), 1, old)
        self.write('docs/user-guide/mkdocs.yml', MKDOCS.replace(old, new))

    def test_a_process_in_another_group_than_its_menu_fails(self):
        self.navigate('      - Adjustments:\n', '      - Small Changes:\n')
        self.assertOneFinding('R3', 'processes/adjustments.md', 3, 'the nav has the page in Small Changes, and its '
                              '`menu` puts it in Adjustments')

    def test_a_process_under_another_name_than_its_menu_entry_fails(self):
        self.navigate('- Curves Transformation:', '- Curves:')
        self.assertOneFinding('R3', 'processes/curves.md', 3, 'the nav calls the page "Curves", and its menu entry is '
                              '"Curves Transformation"')

    def test_a_process_of_the_image_menu_is_in_its_group_as_well(self):
        self.image_menu()
        code, output = self.run_main()
        self.assertEqual(code, 0, output)
        self.assertIn('R3 nav and H1: 0 error(s)', output)
        self.write('docs/user-guide/mkdocs.yml', MKDOCS)
        self.assertOneFinding('R3', 'processes/adjustments.md', 3, 'the nav has the page in Adjustments, and its '
                              '`menu` puts it in Adjustments, Image menu')


class MenuRuleTests(GuideCase):
    def test_a_menu_path_the_application_lacks_fails_on_its_line(self):
        self.page('processes/curves.md', PAGES['processes/curves.md'].replace('Curves Transformation\npreview',
                                                                              'Curves\npreview'))
        code, found = self.findings('R4')
        messages = '\n'.join(found)
        self.assertIn('processes/curves.md:3: R4 `menu` names Process > Intensity Transformations > Curves, which',
                      messages.replace('\\', '/'))
        self.assertIn('registered action actionCurves (Process > Intensity Transformations > Curves Transformation) '
                      "is on no page's `menu`", messages)
        self.assertEqual(code, 1)

    def test_an_uncovered_registered_action_is_reported_at_its_registration(self):
        self.page('processes/ht.md', PAGES['processes/ht.md'].replace(
            'menu: Process > Intensity Transformations > Histogram Transformation', 'menu: Process > Adjustments'))
        self.assertOneFinding('R4', 'ProcessRegistryBuiltins.cpp', 3, 'actionHT')

    def test_an_uncovered_process_menu_action_is_reported_at_its_menu_line(self):
        self.page('processes/adjustments.md', PAGES['processes/adjustments.md'].replace(
            'menu: Process > Adjustments', 'menu: Process > Intensity Transformations > Curves Transformation'))
        self.assertOneFinding('R4', 'MenuTree.cpp', 15, 'Process menu action actionNegative')

    def test_a_submenu_covers_every_action_under_it(self):
        self.page('processes/ht.md', PAGES['processes/ht.md'].replace(
            'menu: Process > Intensity Transformations > Histogram Transformation',
            'menu: Process > Intensity Transformations'))
        self.page('processes/curves.md', PAGES['processes/curves.md'].replace(
            'menu: Process > Intensity Transformations > Curves Transformation', 'menu: Process > Adjustments'))
        # Help opens the page that covers the action, which is now the Histogram Transformation page for both.
        self.write('src/AfterNightProcesses/app/ProcessRegistryBuiltins.cpp',
                   REGISTRY.replace('"processes/curves.html"', '"processes/ht.html"'))
        self.assertEqual(self.findings('R4')[1], [])

    def shell_menu_page(self, menu):
        """The glossary, naming a menu entry the window adds to the menu bar as it is built."""
        self.page('reference/glossary.md', '---\nkind: reference\nmenu: %s\n---\n# Glossary\n\nThe terms.\n' % menu)

    def shell_menu_bar(self, *menus):
        self.write('docs/user-guide/data/ui/shell/shell.menu-bar.json',
                   json.dumps({'id': 'shell.menu-bar', 'menus': list(menus)}) + '\n')

    def test_a_menu_path_of_the_window_passes_when_the_menu_bar_record_has_it(self):
        self.shell_menu_page('[View > Command Palette..., View > Density > Compact, File > New Project...]')
        self.shell_menu_bar({'menu': 'File', 'entries': ['Open', 'New Project...']},
                            {'menu': 'View', 'entries': ['Command Palette...', 'Density']},
                            {'menu': 'View > Density', 'entries': ['Compact', 'Comfortable']})
        code, found = self.findings('R4')
        self.assertEqual((code, found), (0, []))

    def test_a_menu_path_of_the_window_fails_when_the_menu_bar_record_lacks_it(self):
        self.shell_menu_page('View > Command Palette...')
        code, found = self.findings('R4')
        self.assertEqual(len(found), 1, found)
        self.assertIn('reference/glossary.md:3: R4 `menu` names View > Command Palette..., which is no menu or action '
                      'of the application', found[0].replace('\\', '/'))
        self.shell_menu_bar({'menu': 'View', 'entries': ['Command Palette', 'Night']})
        code, found = self.findings('R4')
        self.assertEqual(len(found), 1, found)
        self.assertIn('`menu` names View > Command Palette...', found[0])
        self.assertEqual(code, 1)

    def test_a_row_of_the_table_without_a_label_or_a_menu_fails_on_its_row(self):
        self.channel_rows(RED_ROW, CONVERT_ROW)
        code, found = self.findings('R4')
        found = [line.replace('\\', '/') for line in found]
        self.assertEqual(len(found), 4, found)
        self.assertIn('ChannelActions.cpp:4: R4 registered action actionExtract_Red has no label', found[0])
        self.assertIn('ChannelActions.cpp:4: R4 registered action actionExtract_Red is in no menu', found[1])
        self.assertIn('ChannelActions.cpp:5: R4 registered action actionConvert_to_8_bit has no label', found[2])
        self.assertIn('ChannelActions.cpp:5: R4 registered action actionConvert_to_8_bit is in no menu', found[3])
        self.assertEqual(code, 1)

    def test_a_row_of_the_table_on_no_page_fails_on_its_row(self):
        self.channel_rows(NEGATIVE_ROW, ZOOM_ROW)
        self.assertOneFinding('R4', 'ChannelActions.cpp', 5, 'registered action actionZoom (Image > Zoom In) is on no '
                              "page's `menu`")
        self.image_menu()
        code, output = self.run_main()
        self.assertEqual(code, 0, output)
        # The table's rows are registered actions: the Negative item is no longer an unregistered Process menu action.
        self.assertIn("menus: 4 of 4 registered actions and other Process menu actions on a page's `menu`", output)

    def test_a_table_the_registry_does_not_walk_registers_nothing(self):
        self.channel_rows(RED_ROW, walked=False)
        code, found = self.findings('R4')
        self.assertEqual((code, found), (0, []))

    def test_a_walk_over_a_table_with_no_row_fails(self):
        self.channel_rows()
        self.write('src/AfterNightProcesses/processes/ChannelActions.cpp', '// The rows moved.\n')
        self.assertOneFinding('R4', 'ProcessRegistryBuiltins.cpp', 6, 'channelActions()', 'ChannelActions.cpp',
                              'no row')


class HelpRuleTests(GuideCase):
    """R15: the pages Help opens, read from the registry's help table."""

    def registry(self, old, new):
        self.assertIn(old, REGISTRY)
        self.write('src/AfterNightProcesses/app/ProcessRegistryBuiltins.cpp', REGISTRY.replace(old, new))

    def test_a_path_that_names_no_page_fails_on_its_row(self):
        self.registry('"processes/curves.html"', '"processes/curve.html"')
        self.assertEqual(self.assertOneFinding('R15', 'ProcessRegistryBuiltins.cpp', 12, 'processes/curve.html',
                                               'actionCurves', 'the guide has no page processes/curve.md'), 1)

    def test_a_page_is_named_with_its_own_case(self):
        self.registry('"processes/curves.html"', '"processes/Curves.html"')
        self.assertOneFinding('R15', 'ProcessRegistryBuiltins.cpp', 12, 'the guide has no page processes/Curves.md')

    def test_a_path_that_is_not_a_built_page_fails(self):
        for path in ('processes/curves.md', '/processes/curves.html', '../en/processes/curves.html', ''):
            with self.subTest(path=path):
                self.write('src/AfterNightProcesses/app/ProcessRegistryBuiltins.cpp',
                           REGISTRY.replace('"processes/curves.html"', '"%s"' % path))
                self.assertOneFinding('R15', 'ProcessRegistryBuiltins.cpp', 12, 'is not the path of a built page')

    def test_a_row_for_an_action_that_is_not_registered_fails(self):
        self.registry('    {"actionCurves"', '    {"actionGone", "processes/ht.html"},\n    {"actionCurves"')
        self.assertOneFinding('R15', 'ProcessRegistryBuiltins.cpp', 12, 'actionGone, which is no registered action')

    def test_a_second_row_for_an_action_fails(self):
        self.registry('    {"actionCurves"', '    {"actionHT", "processes/ht.html"},\n    {"actionCurves"')
        self.assertOneFinding('R15', 'ProcessRegistryBuiltins.cpp', 12, 'actionHT again', 'line 11')

    def test_a_registered_action_without_a_row_fails_at_its_registration(self):
        self.registry('    {"actionCurves", "processes/curves.html"},\n', '')
        self.assertOneFinding('R15', 'ProcessRegistryBuiltins.cpp', 5, 'actionCurves has no row in the help table')

    def test_a_page_whose_menu_does_not_reach_the_action_fails(self):
        self.registry('{"actionCurves", "processes/curves.html"}', '{"actionCurves", "processes/adjustments.html"}')
        self.assertOneFinding('R15', 'ProcessRegistryBuiltins.cpp', 12, 'processes/adjustments.html', 'actionCurves',
                              'Process > Intensity Transformations > Curves Transformation',
                              'does not reach it')

    def test_a_non_interactive_action_opens_the_page_of_the_non_interactive_operations(self):
        self.registry('}\n\nconstexpr std::string_view',
                      '    AN_REGISTER_PROCESS_SINGLE(kCategoryNonInteractive, actionZoom, zoom, facts);\n'
                      '}\n\nconstexpr std::string_view')
        self.channel_rows(NEGATIVE_ROW)
        # The Adjustments page reaches the row, and no page the process registered under the category.
        self.assertOneFinding('R15', 'ProcessRegistryBuiltins.cpp', 6, 'processes/adjustments.html', 'actionZoom',
                              'does not reach it')
        self.image_menu()
        code, output = self.run_main()
        self.assertEqual(code, 0, output)
        self.assertIn('help: 2 of 4 registered actions open a page of their own, 2 the page of the non-interactive '
                      'operations', output)

    def test_a_row_takes_a_non_interactive_action_to_a_page_of_its_own(self):
        self.registry('    {"actionCurves"', '    {"actionNegative", "processes/ht.html"},\n    {"actionCurves"')
        self.channel_rows(NEGATIVE_ROW)
        self.assertOneFinding('R15', 'ProcessRegistryBuiltins.cpp', 16, 'processes/ht.html', 'actionNegative',
                              'does not reach it')

    def test_non_interactive_actions_need_the_page_the_registry_states_for_them(self):
        self.registry('constexpr std::string_view kNonInteractiveHelpPage = "processes/adjustments.html";\n', '')
        code, found = self.findings('R15')
        self.assertEqual((code, found), (0, []))
        self.channel_rows(NEGATIVE_ROW)
        self.assertOneFinding('R15', 'ChannelActions.cpp', 4, 'actionNegative', 'the registry states no page for those')

    def test_the_page_of_the_non_interactive_operations_is_a_page(self):
        self.registry('"processes/adjustments.html";', '"processes/gone.html";')
        self.assertOneFinding('R15', 'ProcessRegistryBuiltins.cpp', 8, 'processes/gone.html',
                              'the guide has no page processes/gone.md')

    def test_a_registry_without_a_help_table_fails(self):
        self.write('src/AfterNightProcesses/app/ProcessRegistryBuiltins.cpp', REGISTRY.split('\nconstexpr')[0])
        code, found = self.findings('R15')
        self.assertEqual(code, 1)
        self.assertEqual(len(found), 1, found)
        self.assertIn('has no help table', found[0])

    def test_the_table_is_not_read_for_a_page_checked_by_name(self):
        self.registry('"processes/curves.html"', '"processes/curve.html"')
        code, found = self.findings('R15', '--page', 'processes/ht.md')
        self.assertEqual((code, found), (0, []))


class ImageRuleTests(GuideCase):
    def test_a_missing_image_fails_on_its_line(self):
        self.page('reference/glossary.md', '---\nkind: reference\n---\n# Glossary\n\nThe terms.\n\n'
                  '![Gone](../assets/images/gone.png)\n')
        self.assertOneFinding('R5', 'reference/glossary.md', 8, 'gone.png does not exist')

    def test_an_image_in_another_case_fails(self):
        self.page('index.md', HOME.replace('ht.png', 'window.png'))
        self.page('processes/ht.md', PAGES['processes/ht.md'].replace('ht.png', 'HT.png'))
        code, found = self.findings('R5')
        self.assertEqual(len(found), 2, found)
        self.assertIn('another spelling of its case', found[0])
        self.assertIn('no page, README.md, logo or favicon shows this image', found[1])

    def test_a_root_relative_image_fails(self):
        self.page('reference/glossary.md', '---\nkind: reference\n---\n# Glossary\n\nThe terms.\n\n'
                  '<img src="/assets/images/ht.png" alt="">\n')
        self.assertOneFinding('R5', 'reference/glossary.md', 8, 'root-relative')

    def test_a_figure_blocks_image_is_held_and_counts_as_shown(self):
        self.picture('assets/images/spare.png')
        page = ('---\nkind: reference\n---\n# Glossary\n\nThe terms.\n\n```figure\n'
                'image: ../assets/images/%s\nalt: A.\n```\n')
        self.page('reference/glossary.md', page % 'spare.png')
        code, output = self.run_main()
        self.assertEqual(code, 0, output)
        self.assertIn('R5 images: 0 error(s), 0 warning(s)', output)
        (self.root / 'docs/user-guide/docs/en/assets/images/spare.png').unlink()
        self.page('reference/glossary.md', page % 'gone.png')
        self.assertOneFinding('R5', 'reference/glossary.md', 9, 'gone.png does not exist')

    def test_an_unused_image_is_a_warning(self):
        self.write('docs/user-guide/docs/en/assets/images/spare.webp', 'webp')
        code, output = self.run_main()
        self.assertEqual(code, 0, output)
        self.assertIn('R5 images: 0 error(s), 1 warning(s)', output)
        self.assertIn('spare.webp:1: R5 warning: no page, README.md, logo or favicon shows this image',
                      output.replace('\\', '/'))

    def test_an_image_the_readme_shows_is_used(self):
        self.write('docs/user-guide/docs/en/assets/images/spare.webp', 'webp')
        self.write('README.md', '# Repository\n\n![Spare](docs/user-guide/docs/en/assets/images/spare.webp)\n')
        code, output = self.run_main()
        self.assertIn('R5 images: 0 error(s), 0 warning(s)', output)


class CreditsRuleTests(GuideCase):
    DERIVED = PAGES['processes/curves.md'].replace('derived: false\n', 'derived: true\n')

    def test_a_derived_page_that_names_whose_work_it_is_passes(self):
        self.page('processes/curves.md', self.DERIVED + '\nCredits: [the upstream work](https://example.org/), by its '
                  'authors, under GPL-3.0-or-later.\n')
        code, output = self.run_main()
        self.assertEqual(code, 0, output)
        self.assertIn('R6 credits of derived pages: 0 error(s), 0 warning(s)', output)
        self.assertIn('2 reference; 1 derived', output)

    def test_a_derived_page_without_credits_fails_where_it_says_it_is_derived(self):
        self.page('processes/curves.md', self.DERIVED)
        self.assertEqual(self.assertOneFinding('R6', 'processes/curves.md', DERIVED_LINE, '`derived: true`',
                                               'no line that opens with `Credits:`'), 1)

    def test_a_page_that_is_not_derived_needs_no_credits(self):
        code, found = self.findings('R6')
        self.assertEqual((code, found), (0, []))

    def test_page_holds_the_rule_on_the_page_named(self):
        self.page('processes/curves.md', self.DERIVED)
        code, found = self.findings('R6', '--page', 'processes/curves.md')
        self.assertEqual((code, len(found)), (1, 1), found)


class SelectionTests(GuideCase):
    def test_page_holds_only_the_pages_named_and_skips_the_guide_wide_parts(self):
        self.page('reference/glossary.md', '# Glossary\n')
        self.page('processes/ht.md', PAGES['processes/ht.md'].replace('menu: Process > Intensity Transformations > '
                                                                      'Histogram Transformation\n', ''))
        code, output = self.run_main('--page', 'processes/curves.md')
        self.assertEqual(code, 0, output)
        self.assertIn('1 pages: 1 process', output)
        self.assertNotIn('menus:', output)

    def test_page_names_a_page_relative_to_the_working_directory_too(self):
        page = self.root / 'docs/user-guide/docs/en/reference/glossary.md'
        self.page('reference/glossary.md', '# Glossary\n')
        code, found = self.findings('R2', '--page', str(page))
        self.assertEqual(code, 1)
        self.assertEqual(len(found), 1, found)

    def test_an_unknown_page_is_a_usage_error(self):
        code, output = self.run_main('--page', 'processes/none.md')
        self.assertEqual(code, 2)
        self.assertIn('is not a page', output)

    def test_broken_guide_data_is_reported_and_stops_the_check(self):
        self.write('docs/user-guide/data/searches.yml', 'searches: []\n')
        code, output = self.run_main()
        self.assertEqual(code, 2)
        self.assertIn("the guide's data cannot be read", output)


def search_index(*pages):
    """A built site's search index of these (address, name, text) pages."""
    return 'window.__guideSearchIndex=%s;\n' % json.dumps(
        {'version': 2, 'entries': [{'l': address, 't': name, 'x': text} for address, name, text in pages]})


SEARCHED = (('reference/glossary.html', 'Glossary', 'The terms.'), ('processes/ht.html', 'Histogram', 'The image.'))
SEARCH_SCRIPT = pathlib.Path(guide.REPO_ROOT) / 'docs/user-guide/theme/assets/guide/js/search.js'


class SiteAtHandCase(GuideCase):
    """The small guide with a site of two pages built from it, and its search box."""

    def setUp(self):
        super().setUp()
        self.site = self.root / 'site'
        self.write('site/assets/guide/js/search.js', SEARCH_SCRIPT.read_text(encoding='utf-8'))
        self.write('site/search/search_index.js', search_index(*SEARCHED))
        self.write('site/index.html', '<a href="page.html">Page</a>\n<link rel="stylesheet" href="site.css">\n')
        self.write('site/page.html', '<a href="index.html">Home</a>\n')
        self.write('site/site.css', 'body { margin: 0; }\n')


class MainTests(SiteAtHandCase):
    def test_a_clean_site_exits_zero_and_counts_what_it_read(self):
        code, output = self.run_main('--site', str(self.site))
        self.assertEqual(code, 0, output)
        self.assertIn('R1 built-site references: 0 error(s)', output)
        self.assertIn('2 HTML documents and 1 stylesheets', output)

    def test_a_finding_prints_as_path_line_rule_message_and_exits_one(self):
        self.write('site/index.html', '<a href="gone.html">Gone</a>\n')
        code, output = self.run_main('--site', str(self.site))
        self.assertEqual(code, 1, output)
        self.assertRegex(output, r'(?m)^.*index\.html:1: R1 <a href> names gone\.html, which is not in the site$')
        self.assertIn('R1 built-site references: 1 error(s), 0 warning(s)', output)

    def test_a_folder_without_a_built_site_is_a_usage_error(self):
        empty = pathlib.Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, empty, True)
        code, output = self.run_main('--site', str(empty))
        self.assertEqual(code, 2)
        self.assertIn('build the guide first', output)

    def test_without_a_site_the_site_rule_does_not_run(self):
        code, output = self.run_main()
        self.assertEqual(code, 0)
        self.assertIn('R1 and R17 not run: no --site', output)
        self.assertNotIn('R1 built-site references', output)
        self.assertNotIn('R17 search:', output)

    def test_it_runs_as_a_script(self):
        self.write('site/index.html', '<script src="https://cdn.example.org/lib.js"></script>\n')
        script = pathlib.Path(guide.__file__).resolve()
        ran = subprocess.run([sys.executable, '-I', str(script), '--repo', str(self.root), '--site', str(self.site)],
                             capture_output=True, text=True)
        self.assertEqual(ran.returncode, 1, ran.stderr + ran.stdout)
        self.assertIn(': R1 <script src> loads https://cdn.example.org/lib.js from the network', ran.stdout)


@unittest.skipUnless(shutil.which('node'), 'the searches are run under Node, which is not installed')
class SearchRuleTests(SiteAtHandCase):
    def searches(self, text):
        self.write('docs/user-guide/data/searches.yml', text)
        return self.findings('R17', '--site', str(self.site))

    def test_searches_that_find_their_pages_pass_and_are_counted(self):
        code, output = self.run_main('--site', str(self.site))
        self.assertEqual(code, 0, output)
        self.assertIn('R17 search: 0 error(s), 0 warning(s)', output)
        self.assertIn('searches: 1 of 1 find their page first', output)

    def test_a_search_that_does_not_find_its_page_fails_on_its_line(self):
        code, found = self.searches('first: 1\nsearches:\n  terms: [reference/glossary.md]\n  image: '
                                    '[reference/glossary.md]\n')
        self.assertEqual((code, len(found)), (1, 1), found)
        self.assertIn('searches.yml:4: R17 "image" finds none of its pages among the first 3 results (it finds none at '
                      'all); it lists processes/ht.html first', found[0])

    def test_a_page_below_the_third_result_fails(self):
        self.write('site/search/search_index.js', search_index(
            *(('p%d.html' % number, 'Term %d' % number, 'Text.') for number in range(3)), SEARCHED[0]))
        code, found = self.searches('first: 1\nsearches:\n  terms: [reference/glossary.md]\n  text: [p0.md]\n')
        self.assertEqual((code, len(found)), (1, 1), found)
        self.assertIn('the best is number 4', found[0])

    def test_too_few_searches_with_their_page_first_fail(self):
        code, found = self.searches('first: 2\nsearches:\n  terms: [reference/glossary.md]\n  the: '
                                    '[processes/ht.md]\n')
        self.assertEqual((code, len(found)), (1, 1), found)
        self.assertIn('searches.yml:1: R17 1 of the 2 searches have one of their pages first, and `first` asks for 2',
                      found[0])

    def test_a_site_without_its_search_fails(self):
        (self.site / 'search/search_index.js').unlink()
        code, found = self.findings('R17', '--site', str(self.site))
        self.assertEqual((code, len(found)), (1, 1), found)
        self.assertIn('search_index.js:1: R17 the site does not have it', found[0])

    def test_without_node_the_searches_do_not_run(self):
        found, summary = [], ''
        with unittest.mock.patch.object(guide.shutil, 'which', return_value=None):
            found, summary = guide.check_searches(None, str(self.root), str(self.site), str)
        self.assertEqual((found, summary), ([], 'R17 not run: Node.js is not installed'))


class TokenRuleTests(GuideCase):
    def setUp(self):
        super().setUp()
        self.write('docs/user-guide/theme/assets/guide/css/tokens.css', ':root {\r\n    --bg: #0B0F1A;\r\n}\r\n')

    def test_a_copy_equal_but_for_line_endings_passes(self):
        website = self.write('website/tokens.css', ':root {\n    --bg: #0B0F1A;\n}\n')
        code, output = self.run_main('--tokens', str(website))
        self.assertEqual(code, 0, output)
        self.assertIn('R16 token parity: 0 error(s), 0 warning(s)', output)

    def test_a_copy_that_drifted_fails_on_the_first_line_that_differs(self):
        website = self.write('website/tokens.css', ':root {\n    --bg: #0A0E19;\n}\n')
        code, output = self.run_main('--tokens', str(website))
        self.assertEqual(code, 1, output)
        self.assertRegex(output.replace('\\', '/'), r'theme/assets/guide/css/tokens\.css:2: R16 differs from ')

    def test_a_missing_website_file_is_an_error(self):
        code, output = self.run_main('--tokens', str(self.root / 'website' / 'none.css'))
        self.assertEqual(code, 1, output)
        self.assertIn("the website's tokens cannot be read", output)

    def test_without_the_website_file_the_rule_does_not_run(self):
        code, output = self.run_main()
        self.assertIn('R16 not run', output)
        self.assertNotIn('R16 token parity', output)


WRITING_NAV = '''\
nav:
  - Home: index.md
  - Getting Started:
      - First Stack: start/first.md
  - Interface:
      - Image Viewer: interface/viewer.md
  - Processes:
      - Intensity Transformations:
          - Histogram Transformation: processes/ht.md
      - Adjustments:
          - Histogram Transformation: processes/ht.md
  - Workflows:
      - Deep Sky: workflows/deep.md
  - Reference:
      - Glossary: reference/glossary.md
      - File Formats: reference/formats.md
'''

PROCESS = '''\
---
kind: process
menu:
  - Process > Intensity Transformations
  - Process > Adjustments
preview: real-time
sequences: true
masks: post-blend
external: none
glance: {state: A dark image.}
derived: false
---
# Histogram Transformation

Stretches a dark image.

```figure
image: ../assets/images/ht.png
alt: The window with its histogram.
```

1. Open the process.
2. Lower **Midtones**.
3. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Midtones | Lower is brighter. Default **0.50**. |
| Channel | **RGB** takes every color. |

### Clipping

| Setting | What it does |
| --- | --- |
| Shadows, Highlights | What becomes black or white. |
| Show the clipped samples | Off by default. |
| Clipped | Shows how many samples are lost. |

```figure
images:
  - image: ../assets/images/before.png
    alt: The master before.
    label: Before
  - image: ../assets/images/after.png
    alt: The master after.
    label: After
```

## Good to know

- Stretch once.
'''

INTERFACE = '''\
---
kind: interface
---
# Image Viewer

Shows one image.

```figure
image: ../assets/images/viewer.png
alt: The viewer with its toolbar.
```

## Zoom

- Turn the wheel.
'''

TUTORIAL = '''\
---
kind: tutorial
---
# First Stack

Stack a first set of frames into one master.

You need the light frames of one target.

## Add the frames

```figure
image: ../assets/images/first.png
alt: The window with its frame list.
pins:
  - {n: 1, x: 10, y: 10}
  - {n: 2, x: 60, y: 60}
```

1. Drop the folder on the list (1).
2. Press **Run** (2).

[Histogram Transformation](../processes/ht.md) makes the master visible.
'''

WORKFLOW = '''\
---
kind: workflow
---
# Deep Sky

Take one target from its frames to a finished picture.

1. Follow [First Stack](../start/first.md).
2. Use [Histogram Transformation](../processes/ht.md).

A finished picture.
'''

GLOSSARY = '''\
---
kind: reference
---
# Glossary

The terms, by letter.

## L

### Linear

Data whose values are proportional to the light that made them.

## M

### MAD

The median absolute deviation.
'''

FORMATS = '''\
---
kind: reference
---
# File Formats

The files the application opens and writes.

| Format | Extension | Use |
| --- | --- | --- |
| FITS | `.fits` | Every stage |
'''

PROVENANCE = '''\
# Media Provenance

| Picture | Source | Date |
| --- | --- | --- |
| `assets/images/ht.png` | Captured by the maintainer | 2026-11-09 |
| `assets/images/before.png` | Captured by the maintainer | 2026-11-09 |
| `assets/images/after.png` | Captured by the maintainer | 2026-11-09 |
| `assets/images/viewer.png` | Captured by the maintainer | 2026-11-09 |
| `assets/images/first.png` | Captured by the maintainer | 2026-11-09 |
'''

WRITING_PAGES = {
    'index.md': HOME,
    'processes/ht.md': PROCESS,
    'interface/viewer.md': INTERFACE,
    'start/first.md': TUTORIAL,
    'workflows/deep.md': WORKFLOW,
    'reference/glossary.md': GLOSSARY,
    'reference/formats.md': FORMATS,
}
WRITING_RULES = ('R7 shape', 'R8 budget', 'R9 vocabulary', 'R10 pictures', 'R11 image files', 'R12 process keys',
                 'R14 settings of the windows')


def ui_control(label, kind, obj, group='', **stated):
    """One control of a window's inventory, as the application's test records it."""
    record = {'label': label, 'kind': kind, 'object': obj, 'group': group, 'visible': True, 'default': ''}
    record.update(stated)
    for key in record.get('varies', ()):
        record.pop(key, None)
    return record


# The window the process page of the writing cases describes: a button of the toolbar every real-time preview has, its
# own controls, three of them in a group, and a button every process window has.
HT_WINDOW = [
    ui_control('Zoom in', 'toolbutton', 'zoomIn', shared='rt-preview'),
    ui_control('Midtones', 'spinbox', 'midtonesValue', default='0.50', min=0, max=1),
    ui_control('Apply', 'button', '', shared='process-window'),
    ui_control('Channel', 'combo', 'channelSelector', default='RGB', options=['RGB', 'Red']),
    ui_control('Shadows', 'spinbox', 'shadowsValue', 'Clipping: shadows, highlights', default='0.00', min=0, max=1),
    ui_control('Highlights', 'spinbox', 'highlightsValue', 'Clipping', default='1.00', min=0, max=1),
    ui_control('Show the clipped samples', 'check', 'showClipped', 'Clipping', default='Off'),
]


class WritingCase(GuideCase):
    """A guide of seven pages, of every kind but the catalog, that passes every rule."""

    PAGES = WRITING_PAGES

    def setUp(self):
        super().setUp()
        for relative in list(PAGES) + ['assets/images/window.png']:
            (self.root / 'docs/user-guide/docs/en' / relative).unlink()
        # Help opens the one process page of this guide from every action.
        self.write('src/AfterNightProcesses/app/ProcessRegistryBuiltins.cpp',
                   re.sub(r'processes/(curves|adjustments)\.html', 'processes/ht.html', REGISTRY))
        self.write('docs/user-guide/mkdocs.yml', MKDOCS[:MKDOCS.index('nav:')] + WRITING_NAV)
        self.restore()
        self.write(LEDGER, PROVENANCE)
        for name in ('ht', 'before', 'after', 'viewer', 'first'):
            self.image('assets/images/%s.png' % name, png(800, 600))
        self.inventory('tone_brightness.actionHT', 'Histogram Transformation <{image}>', HT_WINDOW)

    def inventory(self, identifier, title, controls):
        """Plants the inventory of a window: the file the application's test writes for it."""
        return self.write('docs/user-guide/data/ui/%s.json' % identifier,
                          json.dumps({'id': identifier, 'window': title, 'controls': controls}, indent=2) + '\n')

    def change(self, relative, old, new):
        """The page with `old` replaced by `new`; `old` must be in it once."""
        text = self.PAGES[relative]
        self.assertEqual(text.count(old), 1, old)
        self.page(relative, text.replace(old, new))

    def restore(self):
        for relative, text in self.PAGES.items():
            self.page(relative, text)

    def assertFails(self, rule, *fragments, count=1):
        """The check fails, with `count` findings of the rule and none of another, all errors."""
        code, output = self.run_main()
        found = [line for line in output.splitlines() if re.search(r':\d+: R\d+ ', line)]
        self.assertEqual(len(found), count, output)
        for line in found:
            self.assertIn(': %s ' % rule, line)
            self.assertNotIn('warning: ', line)
        for fragment in fragments:
            self.assertIn(fragment, '\n'.join(found))
        self.assertEqual(code, 1, output)

    def assertWarns(self, rule, *fragments):
        """The check passes, with one finding, a warning of the rule."""
        code, output = self.run_main()
        found = [line for line in output.splitlines() if re.search(r':\d+: R\d+ ', line)]
        self.assertEqual(len(found), 1, output)
        self.assertIn(': %s warning: ' % rule, found[0])
        for fragment in fragments:
            self.assertIn(fragment, found[0])
        self.assertEqual(code, 0, output)

    def assertPasses(self):
        code, output = self.run_main()
        self.assertEqual(code, 0, output)
        for rule in WRITING_RULES:
            self.assertIn('%s: 0 error(s), 0 warning(s)' % rule, output)

    def cases(self, rule, cases):
        """Each case - (what it shows, page, old, new, a fragment of the message) - fails with one finding of the
        rule."""
        for name, relative, old, new, fragment in cases:
            with self.subTest(name):
                self.restore()
                self.change(relative, old, new)
                self.assertFails(rule, fragment)


class ShapeRuleTests(WritingCase):
    def test_the_pages_pass_every_rule(self):
        self.assertPasses()
        self.assertNotRegex(self.run_main()[1], r':\d+: R\d+ ')

    def test_each_break_of_the_shape_fails(self):
        self.cases('R7', (
            ('a page that opens with its steps', 'interface/viewer.md', 'Shows one image.\n\n', '',
             'viewer.md:4: R7 the page opens with a sentence that says what it is for'),
            ('a section a process page does not have', 'processes/ht.md', '## Good to know', '## How it works',
             'ht.md:51: R7 `## How it works` is no section of a process page; it has `## Settings` and '
             '`## Good to know`'),
            ('an empty section', 'interface/viewer.md', '## Zoom\n\n- Turn the wheel.\n', '## Zoom\n',
             '"Zoom" is an empty section; leave it out'),
            ('a heading of level four', 'interface/viewer.md', '## Zoom\n', '## Zoom\n\n#### Fast\n',
             '"Fast" is a heading of level 4'),
            ('a heading among what is good to know', 'processes/ht.md', '- Stretch once.', '### Order\n\n- Stretch once.',
             '`### Order` is under `## Good to know`, which is a list'),
            ('six things that are good to know', 'processes/ht.md', '- Stretch once.', '- Stretch once.\n' * 6,
             '`## Good to know` has 6 bullets; it is a list of at most 5'),
            ('no list of what is good to know', 'processes/ht.md', '- Stretch once.', 'Stretch once.',
             '`## Good to know` has 0 bullets'),
            ('an equation', 'interface/viewer.md', 'Turn the wheel.', 'It is \\( x^2 \\).',
             'viewer.md:15: R7 the page has an equation'),
            ('a box to tick', 'interface/viewer.md', '- Turn the wheel.', '- [ ] Turn the wheel.',
             'a box to tick'),
        ))

    def test_a_process_page_without_steps_fails(self):
        self.change('processes/ht.md', '1. Open the process.\n2. Lower **Midtones**.\n3. Choose **Apply**.\n',
                    'Lower **Midtones**.\n')
        self.assertFails('R7', 'ht.md:13: R7 the page has no steps')

    def test_the_sections_come_in_their_order_and_once(self):
        text = self.PAGES['processes/ht.md']
        start, end = text.index('## Settings'), text.index('## Good to know')
        self.page('processes/ht.md', text[:start] + '## Good to know\n\n- Stretch once.\n\n' + text[start:end])
        self.assertFails('R7', 'a process page has `## Settings` and then `## Good to know`, each once')

    def test_a_dollar_in_code_is_no_equation(self):
        self.change('interface/viewer.md', '- Turn the wheel.', '- Turn the wheel.\n\n```bash\necho $$\n```')
        self.assertPasses()

    def test_the_home_page_has_nothing_below_its_title(self):
        self.page('index.md', HOME + '\nWelcome.\n')
        self.assertFails('R7', 'the home page is drawn from its front matter')

    def test_the_words_of_the_home_page_are_held_to_the_vocabulary(self):
        self.change('index.md', 'text: A nebula}', 'text: A nebula in colour}')
        self.assertFails('R9', 'index.md:')


class BudgetRuleTests(WritingCase):
    def shown(self):
        code, output = self.run_main('--page', 'interface/viewer.md')
        self.assertEqual(code, 0, output)
        return int(re.search(r'viewer\.md: (\d+) words, of a budget of 250', output).group(1))

    def test_a_page_over_its_budget_fails(self):
        self.change('interface/viewer.md', 'Turn the wheel.', 'word ' * 251)
        self.assertFails('R8', 'viewer.md:4: R8 the page shows ', 'over its budget of 250')
        self.write('docs/user-guide/data/limits.yml', re.sub(
            r'(?m)^pages:\n', 'pages:\n  interface/viewer.md: 300\n', REAL_DATA['limits.yml']))
        self.assertPasses()

    def test_everything_the_page_shows_is_counted(self):
        before = self.shown()
        for name, added, count in (
                ('text', 'Two words.', 2), ('a heading', '## Two words\n\nOne.', 3),
                ('a table', '| One | Two |\n| --- | --- |\n| three | four five |', 5),
                ('code', '```text\nthree more words\n```', 3),
                ('the labels of a pair and no description', '```figure\nimages:\n'
                 '  - {image: ../assets/images/viewer.png, alt: Not counted., label: Before}\n'
                 '  - {image: ../assets/images/viewer.png, alt: Not counted., label: After}\n```', 2)):
            with self.subTest(name):
                self.change('interface/viewer.md', '- Turn the wheel.', '- Turn the wheel.\n\n' + added)
                self.assertEqual(self.shown() - before, count)


class VocabularyRuleTests(WritingCase):
    def test_a_forbidden_word_fails_wherever_the_page_says_it(self):
        self.cases('R9', (
            ('in the prose', 'processes/ht.md', 'Stretch once.', 'Verify it once.', 'ht.md:53: R9 says "Verify": what '
             'proves a sentence belongs in the repository'),
            ('in a table', 'processes/ht.md', 'What becomes black or white.', 'As the current build has it.',
             'ht.md:37: R9 says "current build"'),
            ('in a heading', 'reference/formats.md', '# File Formats', '# File Evidence', 'says "Evidence"'),
            ('in the front matter', 'processes/ht.md', '{state: A dark image.}', '{state: A validated image.}',
             'ht.md:10: R9 says "validated"'),
            ('in the description of a picture', 'processes/ht.md', 'alt: The window with its histogram.',
             'alt: The window, checked 2026-11-09.', 'ht.md:19: R9 says "checked 2026-11-09"'),
            ('in the label of a picture', 'processes/ht.md', 'label: Before', 'label: Source-derived',
             'says "Source-derived"'),
            ('a function in the prose', 'processes/ht.md', 'Stretch once.', 'See what applyStretch() does.',
             'says "applyStretch()": a reader cannot use the name of a function'),
            ('a source file in a code span', 'processes/ht.md', 'Stretch once.', 'Read `HistogramProcess.cpp`.',
             'says "HistogramProcess.cpp"'),
            ('a scoped name in a code span', 'processes/ht.md', 'Stretch once.', 'It is `an::ui::Stretch`.',
             'says "an::ui::Stretch"'),
            ('a test in a code span', 'processes/ht.md', 'Stretch once.', 'See `Test_ProcessesTone`.',
             'says "Test_ProcessesTone"'),
            ('a comment for the authors', 'processes/ht.md', '## Good to know',
             '<!-- to be completed -->\n\n## Good to know', 'the page has an HTML comment'),
        ))

    def test_one_word_is_one_finding(self):
        self.change('processes/ht.md', 'Stretch once.', 'See `test_stretch.cpp` of `Test_Stretch`.')
        self.assertFails('R9', 'says "test_stretch.cpp"', 'says "Test_Stretch"', count=2)

    def test_code_and_addresses_are_not_what_the_page_says(self):
        self.change('processes/ht.md', 'Stretch once.', 'Type `mtf()` or read [the paper]'
                    '(https://example.org/verified/evidence.html) and <https://example.org/validation>.\n\n'
                    '    ```text\n    verify() and validate\n    ```')
        self.assertPasses()

    def test_the_allow_list_allows_a_text_on_its_page_only(self):
        allow = ('allow:\n  - page: processes/ht.md\n    text: "**Validate masters**"\n    reason: The button\'s '
                 'label.\n')
        self.write('docs/user-guide/data/vocabulary.yml', REAL_DATA['vocabulary.yml'].replace('allow: []\n', allow))
        self.change('processes/ht.md', 'Stretch once.', 'Press **Validate masters**.')
        self.assertPasses()
        self.change('processes/ht.md', 'Stretch once.', 'Press **Validate masters** to validate them.')
        self.assertFails('R9', 'says "validate"')
        self.restore()
        self.change('interface/viewer.md', 'Turn the wheel.', 'Press **Validate masters**.')
        code, output = self.run_main()
        self.assertEqual(code, 1, output)
        self.assertIn('viewer.md:15: R9 says "Validate"', output)
        self.assertRegex(output.replace('\\', '/'), r'data/vocabulary\.yml:\d+: R9 warning: the allow-list allows '
                         r'"\*\*Validate masters\*\*" on processes/ht\.md, which does not say it')

    def test_an_allowance_for_a_page_the_guide_lacks_is_a_warning(self):
        allow = 'allow:\n  - {page: processes/gone.md, text: Validate, reason: A label.}\n'
        self.write('docs/user-guide/data/vocabulary.yml', REAL_DATA['vocabulary.yml'].replace('allow: []\n', allow))
        self.assertWarns('R9', 'the allow-list names processes/gone.md, which is not a page')


class SpellingRuleTests(WritingCase):
    def test_a_page_is_written_in_american_english(self):
        self.cases('R9', tuple(
            (word, 'interface/viewer.md', 'Turn the wheel.', 'The %s of it.' % word, 'says "%s"' % word)
            for word in ('colour', 'centre', 'grey', 'behaviour', 'catalogue', 'normalised', 'cancelled', 'unlabelled',
                         'micrometres', 'analysed', 'afterwards', 'unticked')))

    def test_an_american_word_that_holds_a_refused_one_passes(self):
        self.change('interface/viewer.md', 'Turn the wheel.', 'Cancellation, analysis, the parameter and the ticker.')
        self.assertPasses()


class PictureRuleTests(WritingCase):
    def test_each_break_of_the_pictures_fails(self):
        self.cases('R10', (
            ('a picture outside a block', 'interface/viewer.md', '- Turn the wheel.',
             '- Turn the wheel.\n\n![The viewer](../assets/images/viewer.png)',
             'viewer.md:17: R10 the picture is not in a `figure` block'),
            ('a picture without a description', 'interface/viewer.md', 'alt: The viewer with its toolbar.\n', '',
             'viewer.md:8: R10 the figure has a picture without `alt`'),
            ('a process page that opens with a pair', 'processes/ht.md',
             'image: ../assets/images/ht.png\nalt: The window with its histogram.\n',
             'images:\n  - {image: ../assets/images/ht.png, alt: Before., label: Before}\n'
             '  - {image: ../assets/images/ht.png, alt: After., label: After}\n',
             'this one has a before-and-after pair there'),
        ))

    def test_a_process_page_whose_window_comes_after_its_first_section_fails(self):
        figure = '```figure\nimage: ../assets/images/ht.png\nalt: The window with its histogram.\n```\n'
        self.assertIn(figure, PROCESS)
        self.page('processes/ht.md', PROCESS.replace(figure, '') + '\n' + figure)
        self.assertFails('R10', 'ht.md:13: R10 a process page has one picture of its window before its first section; '
                         'this one has 0 figures there')


class ImageFileRuleTests(WritingCase):
    def test_each_break_of_an_image_file_fails(self):
        for name, data, fragment in (
                ('no image', b'GIF89a' + b'\0' * 64, 'the picture is not a PNG, WebP or JPEG file'),
                ('too large', png(1601, 900), 'the picture is 1601 px on its longest side, over the limit of 1600 px'),
                ('too heavy', png(800, 600, 409601), 'the picture weighs 401 KB, over the limit of 400 KB'),
        ):
            with self.subTest(name):
                self.image('assets/images/viewer.png', data)
                self.assertFails('R11', 'assets/images/viewer.png:1: R11 ' + fragment,
                                 '(shown by interface/viewer.md)')

    def test_the_limits_themselves_pass(self):
        self.image('assets/images/viewer.png', png(1600, 1600, 409600))
        self.assertPasses()

    def test_a_picture_without_a_provenance_row_fails(self):
        self.write(LEDGER, PROVENANCE.replace('| `assets/images/viewer.png` |', '| `assets/images/other.png` |'))
        self.assertFails('R11', 'the picture has no row in docs/user-guide/MEDIA_PROVENANCE.md')

    def test_a_finding_names_every_page_that_shows_the_picture(self):
        self.image('assets/images/viewer.png', png(3000, 900))
        self.change('workflows/deep.md', 'A finished picture.', 'A finished picture.\n\n```figure\nimage: '
                    '../assets/images/viewer.png\nalt: The viewer.\n```')
        self.assertFails('R11', 'over the limit of 1600 px (shown by interface/viewer.md, workflows/deep.md)')


    def test_the_pictures_of_the_home_page_are_held_as_every_other(self):
        self.change('index.md', 'sky: {picture: assets/images/ht.png', 'sky: {picture: assets/images/sky.png')
        self.assertFails('R5', 'index.md:4: R5 image assets/images/sky.png does not exist')
        self.image('assets/images/sky.png', png(800, 600))
        self.assertFails('R11', 'the picture has no row in docs/user-guide/MEDIA_PROVENANCE.md (shown by index.md)')


class ProcessKeyRuleTests(WritingCase):
    def test_a_process_page_states_every_key(self):
        self.cases('R12', (
            ('no preview', 'processes/ht.md', 'preview: real-time\n', '', 'a process page states `preview`'),
            ('no derived', 'processes/ht.md', 'derived: false\n', '', 'a process page states `derived`'),
            ('no glance', 'processes/ht.md', 'glance: {state: A dark image.}\n', '', 'a process page states `glance`'),
        ))


class SettingsRuleTests(WritingCase):
    """The names of a process page's tables against its window: Midtones, Channel and a group of three."""

    def test_the_page_is_held_to_its_window(self):
        self.assertPasses()
        self.assertIn("windows: 1 of the inventory's 1 described", self.run_main()[1])

    def test_each_break_of_a_setting_fails_on_its_line(self):
        self.cases('R14', (
            ('a bold name the window lacks', 'processes/ht.md', '**RGB** takes', '**Luminance** takes',
             'ht.md:31: R14 the text names "Luminance", which is no control, choice or tab of the window "Histogram '
             'Transformation"'),
            ('a bold name in other capitals', 'processes/ht.md', '**RGB** takes', '**rgb** takes',
             'the window has "RGB"'),
            ('another default', 'processes/ht.md', 'Default **0.50**.', 'Default **0.25**.',
             'ht.md:30: R14 the text says the default is "0.25", and the window opens with "0.50"'),
            ('a switch the other way', 'processes/ht.md', 'Off by default.', 'On by default.',
             'the text says the default is "On", and the window opens with "Off"'),
            ('a name that is no control', 'processes/ht.md', '| Clipped | Shows', '| Clipped | Tells',
             '"Clipped" is no control of the window'),
        ))

    def test_a_name_the_window_lacks_fails_and_leaves_the_windows_own_unnamed(self):
        self.change('processes/ht.md', '| Channel |', '| channel |')
        self.assertFails('R14', 'ht.md:31: R14 "channel" is no control of the window "Histogram Transformation"; the '
                         'window has "Channel"', 'ht.md:13: R14 the window "Histogram Transformation" has the combo '
                         'box "Channel", which the page does not name', count=2)

    def test_a_control_no_line_names_fails_unless_the_page_says_why(self):
        self.change('processes/ht.md', 'Shadows, Highlights |', 'Shadows |')
        self.assertFails('R14', 'has the spin box "Highlights" (under "Clipping"), which the page does not name; name '
                         'it, or put it in `controls_ignore` with the reason')
        text = (self.root / 'docs/user-guide/docs/en/processes/ht.md').read_text(encoding='utf-8')
        self.page('processes/ht.md', text.replace('- Stretch once.', '- Leave **Highlights** alone.'))
        self.assertPasses()
        self.page('processes/ht.md', text.replace('derived: false\n', 'derived: false\ncontrols_ignore:\n'
                                                  '  - {label: Highlights, reason: It is named Shadows too.}\n'))
        self.assertPasses()

    def test_an_excuse_that_excuses_nothing_is_a_warning(self):
        self.change('processes/ht.md', 'derived: false\n', 'derived: false\ncontrols_ignore:\n'
                    '  - {label: Midtones, reason: None.}\n')
        self.assertWarns('R14', '`controls_ignore` names "Midtones", which excuses no control')

    def test_what_every_process_has_is_not_asked_for(self):
        self.inventory('tone_brightness.actionHT', 'Histogram Transformation <{image}>', HT_WINDOW + [
            ui_control('Target Image', 'combo', 'targetSelector'), ui_control('Preview', 'check', 'previewBox')])
        self.assertPasses()

    def test_a_label_two_groups_have_is_the_one_of_the_heading(self):
        self.inventory('tone_brightness.actionHT', 'Histogram Transformation <{image}>', HT_WINDOW + [
            ui_control('Shadows', 'spinbox', 'otherShadows', 'Range', default='0.10', min=0, max=1)])
        self.assertFails('R14', 'has the spin box "Shadows" (under "Range", object `otherShadows`), which the page does not name')
        self.change('processes/ht.md', '## Good to know', '### Range\n\n| Setting | What it does |\n| --- | --- |\n'
                    '| Shadows | Default **0.1**. |\n\n## Good to know')
        self.assertPasses()

    def test_the_commands_of_a_menu_button_are_named_with_it(self):
        self.inventory('tone_brightness.actionHT', 'Histogram Transformation <{image}>', HT_WINDOW + [
            ui_control('More', 'button', 'moreButton'), ui_control('Reset all', 'button', 'resetAll', 'More')])
        self.assertFails('R14', '"More"', '"Reset all"', count=2)
        self.change('processes/ht.md', '- Stretch once.', '- **More** has the rest.')
        self.assertPasses()

    def test_a_label_with_a_comma_or_a_colon_is_one_name(self):
        self.inventory('tone_brightness.actionHT', 'Histogram Transformation <{image}>', HT_WINDOW + [
            ui_control('Low, High', 'check', 'lowHigh', default='Off'), ui_control('Size:', 'spinbox', 'size')])
        self.change('processes/ht.md', '| Channel |', '| Low, High, Size | Both. |\n| Channel |')
        self.assertPasses()

    def test_a_link_and_a_menu_path_are_not_names_of_the_window(self):
        self.change('processes/ht.md', '**RGB** takes every color.', '**RGB** takes every color. See '
                    '[**Another page**](../interface/viewer.md) and **Process > Adjustments**.')
        self.assertPasses()

    def test_the_settings_page_is_held_to_the_texts_of_its_window(self):
        self.write('src/AfterNightControls/controls/settings/GeneralPage.cpp',
                   'auto* box = new QCheckBox(tr("Clear temporary files:"));\nlist->addItem(tr("None (Fastest)"));\n'
                   'auto* repair = new QPushButton(tr("Verify && Repair"));\n')
        settings = ('---\nkind: interface\nmenu: Edit > Settings...\n---\n# Settings\n\nHolds the settings.\n\n'
                    '| Setting | What it does |\n| --- | --- |\n| Clear temporary files, Verify & Repair | **None** '
                    'is quick. |\n')
        self.page('interface/viewer.md', settings)
        code, found = self.findings('R14')
        self.assertEqual(found, [])
        self.page('interface/viewer.md', settings.replace('Clear temp', 'Clean temp').replace('**None**', '**Some**'))
        code, found = self.findings('R14')
        self.assertEqual((code, len(found)), (1, 2), found)
        self.assertIn('viewer.md:11: R14 "Clean temporary files" is no text of the Settings window', found[0])
        self.assertIn('"Some" is no text of the Settings window', found[1])


CURVES_WINDOW = [ui_control('Interpolation', 'combo', 'interpolation', default='Cubic', options=['Linear', 'Cubic'])]
# A second process page, of the one action its `menu` names, whose window has one list.
CURVES_PAGE = small_process(
    'Curves Transformation', 'Process > Intensity Transformations > Curves Transformation', 'Reshapes tone.', 'ht.png',
    '\n## Settings\n\n| Setting | What it does |\n| --- | --- |\n| Interpolation | **Cubic** is smooth. |\n')


class WindowRuleTests(WritingCase):
    """Which windows a process page is held to, when the guide's inventory has a second one."""

    def setUp(self):
        super().setUp()
        self.inventory('tone_brightness.actionCurves', 'Curves Transformation <{image}>', CURVES_WINDOW)

    def test_a_page_of_two_windows_names_the_controls_of_both(self):
        self.assertFails('R14', 'the window "Curves Transformation" has the combo box "Interpolation", which the page '
                         'does not name')
        self.change('processes/ht.md', '- Stretch once.', '- **Interpolation** joins the points.')
        self.assertPasses()

    def test_a_window_belongs_to_the_page_that_names_it_most_exactly(self):
        self.write('docs/user-guide/mkdocs.yml', MKDOCS[:MKDOCS.index('nav:')] + WRITING_NAV.replace(
            '          - Histogram Transformation: processes/ht.md\n', '          - Histogram Transformation: '
            'processes/ht.md\n          - Curves Transformation: processes/curves.md\n', 1))
        self.page('processes/curves.md', CURVES_PAGE)
        self.assertPasses()
        self.assertIn("windows: 2 of the inventory's 2 described", self.run_main()[1])
        # Held to the wrong window, either page would name a control its window lacks.
        self.page('processes/curves.md', CURVES_PAGE.replace('| Interpolation |', '| Midtones |'))
        self.assertFails('R14', 'curves.md:27: R14 "Midtones" is no control of the window "Curves Transformation"',
                         'has the combo box "Interpolation", which the page does not name', count=2)

    def test_an_inventory_that_cannot_be_read_stops_the_check(self):
        self.write('docs/user-guide/data/ui/tone_brightness.actionHT.json', '{"id": "tone_brightness.actionHT"}\n')
        code, output = self.run_main()
        self.assertEqual(code, 2)
        self.assertIn("the guide's data cannot be read", output)
        self.assertIn('an inventory states `id`, `window` and `controls`', output)


# The rail of the Observatory window, as the application's test records the shell's parts.
RAIL_PART = [ui_control('Home', 'button', 'home', 'Places'), ui_control('Settings', 'button', 'settings', 'Foot')]

RAIL_PAGE = """\
---
kind: interface
---
# The main window

Everything happens in one window.

- **Home:** your recent files.

```figure
image: ../assets/images/viewer.png
alt: The window with its rail at the left.
```

## Settings

The gear at the bottom left opens them.
"""


class ShellRuleTests(WritingCase):
    """The interface page of the writing cases and the rail of the Observatory window, which the application's test
    records under data/ui/shell."""

    def setUp(self):
        super().setUp()
        self.write('docs/user-guide/data/ui/shell/shell.rail.json',
                   json.dumps({'id': 'shell.rail', 'window': 'Rail', 'controls': RAIL_PART}, indent=2) + '\n')

    def test_a_control_is_named_in_bold_or_as_a_heading_of_an_interface_page(self):
        self.page('interface/viewer.md', RAIL_PAGE)
        self.assertPasses()
        code, output = self.run_main()
        self.assertIn('main window: 1 parts, 2 controls', output)

    def test_a_control_no_interface_page_names_fails(self):
        self.page('interface/viewer.md', RAIL_PAGE.replace('**Home:**', 'Home:'))
        self.assertFails('R14', 'shell.rail.json:1:', 'the main window\'s "Rail" has the button "Home" (under "Places"), '
                         'which no interface page names; name it in bold on the page that describes this part')

    def test_another_page_does_not_name_it(self):
        self.page('interface/viewer.md', RAIL_PAGE.replace('**Home:**', 'Home:'))
        self.page('reference/glossary.md', WRITING_PAGES['reference/glossary.md'] + '\n**Home** is a place.\n')
        self.assertFails('R14', 'shell.rail.json:1:', 'the button "Home"')

    def test_a_page_checked_by_name_is_not_held_to_the_main_window(self):
        code, found = self.findings('R14', '--page', 'interface/viewer.md')
        self.assertEqual(found, [])

    def test_a_record_that_cannot_be_read_stops_the_check(self):
        self.write('docs/user-guide/data/ui/shell/shell.rail.json', '{"id": "shell.rail"}\n')
        code, output = self.run_main()
        self.assertEqual(code, 2)
        self.assertIn('an inventory states `id`, `window` and `controls`', output)


class WritingDataTests(WritingCase):
    def test_limits_that_cannot_be_read_stop_the_check(self):
        self.write('docs/user-guide/data/limits.yml', REAL_DATA['limits.yml'].replace('words: ', 'wordz: ', 1))
        code, output = self.run_main()
        self.assertEqual(code, 2)
        self.assertIn("the guide's data cannot be read", output)
        self.assertIn('the file states `words`, `pages`', output)

    def test_a_pattern_that_is_no_expression_stops_the_check(self):
        self.write('docs/user-guide/data/vocabulary.yml',
                   REAL_DATA['vocabulary.yml'].replace("'source-derived'", "'source-derived('"))
        code, output = self.run_main()
        self.assertEqual(code, 2)
        self.assertIn('is not a regular expression', output)


class RepositoryTests(unittest.TestCase):
    def test_the_guide_passes_its_page_rules(self):
        stream = io.StringIO()
        code = guide.main([], stream)
        self.assertEqual(code, 0, stream.getvalue())


if __name__ == '__main__':
    unittest.main()
