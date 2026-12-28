# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for guide_fences: the `figure` block, read, checked and drawn.

Run with the documentation toolchain's Python:
    python -m unittest discover -s docs/user-guide/hooks -p "*_test.py"
"""

from __future__ import annotations

import logging
import os
import pathlib
import shutil
import struct
import sys
import tempfile
import unittest

import markdown

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import guide_fences as fences  # noqa: E402

FIXTURE_IMAGES = pathlib.Path(__file__).resolve().parent / 'fixtures' / 'components' / 'docs' / 'assets'

class FigureTests(unittest.TestCase):
    def setUp(self):
        self.root = pathlib.Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.root, True)
        (self.root / 'docs' / 'pages').mkdir(parents=True)
        (self.root / 'docs' / 'assets').mkdir()
        for name in ('window.png', 'before.png', 'after.png'):
            shutil.copyfile(FIXTURE_IMAGES / name, self.root / 'docs' / 'assets' / name)
        (self.root / 'outside.png').write_bytes((FIXTURE_IMAGES / 'before.png').read_bytes())
        (self.root / 'docs' / 'assets' / 'notes.png').write_text('not a picture', encoding='utf-8')

    def parse(self, source):
        return fences.parse_figure(source, str(self.root / 'docs' / 'pages'), str(self.root / 'docs'))

    def assertRefused(self, source, *fragments):
        with self.assertRaises(fences.FenceError) as raised:
            self.parse(source)
        for fragment in fragments:
            self.assertIn(fragment, str(raised.exception))
        return raised.exception

    def test_a_figure_carries_its_size_its_lightbox_link_and_its_pins(self):
        figure = self.parse('image: ../assets/window.png\nalt: The "window".\n'
                            'pins:\n  - {n: 1, x: 15, y: 20.5}\n  - {n: 3, x: 100, y: 0}\n')
        html = fences.render_figure(figure)
        # 800 px is wider than a figure stands among the text: a wide one.
        self.assertTrue(html.startswith('<figure class="an-figure an-wide"><div class="shotwrap">'))
        self.assertIn('<a class="glightbox" href="../assets/window.png" data-type="image"><img '
                      'src="../assets/window.png" alt="The &quot;window&quot;." width="800" height="500" '
                      'loading="lazy"></a>', html)
        self.assertIn('<span class="pin" style="left:15%;top:20.5%"><span class="visually-hidden">Step </span>1</span>',
                      html)
        self.assertTrue(html.endswith('</div></figure>'))

    def write_png(self, name, width, height, dpi):
        """A PNG's header and its pHYs chunk: all a figure reads of a picture."""
        def chunk(kind, data):
            return struct.pack('>I', len(data)) + kind + data + b'\x00' * 4
        per_meter = round(dpi / 0.0254)
        (self.root / 'docs' / 'assets' / name).write_bytes(
            b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>II', width, height) + b'\x08\x06\x00\x00\x00') +
            chunk(b'pHYs', struct.pack('>IIB', per_meter, per_meter, 1)) + chunk(b'IDAT', b''))

    def test_a_picture_captured_above_100_percent_stands_at_the_windows_own_size(self):
        self.write_png('column.png', 780, 1135, 144)
        html = fences.render_figure(self.parse('image: ../assets/column.png\nalt: A column.\n'))
        self.assertIn('width="520" height="757"', html)
        # A task's column is narrow enough to stand beside the steps.
        self.assertTrue(html.startswith('<figure class="an-figure an-narrow"><div'))

    def test_a_picture_wider_than_a_figure_is_a_wide_one(self):
        self.write_png('main.png', 1600, 1116, 121.39)
        html = fences.render_figure(self.parse('image: ../assets/main.png\nalt: The window.\n'))
        self.assertIn('width="1265" height="883"', html)
        self.assertTrue(html.startswith('<figure class="an-figure an-wide">'))
        # A pair fills the text's width whatever its pictures' sizes, and is never a wide figure.
        pair = fences.render_figure(self.parse(
            'images:\n  - {image: ../assets/main.png, alt: A., label: Before}\n'
            '  - {image: ../assets/main.png, alt: B., label: After}\n'))
        self.assertTrue(pair.startswith('<figure class="an-figure an-pair">'))

    def test_a_pair_draws_two_labeled_pictures(self):
        html = fences.render_figure(self.parse(
            'images:\n  - {image: ../assets/before.png, alt: Dark., label: Before}\n'
            '  - {image: ../assets/after.png, alt: Bright., label: After}\n'))
        self.assertIn('<figure class="an-figure an-pair"><div class="pair">', html)
        self.assertEqual(html.count('<div class="shotwrap">'), 2)
        self.assertIn('<span class="pair-label">Before</span>', html)
        self.assertIn('width="320" height="240"', html)

    def test_a_missing_image_is_refused(self):
        error = self.assertRefused('image: ../assets/absent.png\nalt: A.\n',
                                   'image ../assets/absent.png does not exist')
        self.assertEqual(error.line, 1)

    def test_an_image_must_be_a_picture_inside_the_docs_folder_named_from_the_page(self):
        self.assertRefused('image: ../../outside.png\nalt: A.\n', 'lies outside the docs folder')
        self.assertRefused('image: /assets/window.png\nalt: A.\n', 'not a path relative to the page')
        self.assertRefused('image: https://example.org/a.png\nalt: A.\n', 'not a path relative')
        self.assertRefused('image: ../assets/notes.png\nalt: A.\n', 'is not a PNG, WebP or JPEG file')

    def test_the_picture_is_described_and_nothing_else_is_said_of_it(self):
        self.assertRefused('image: ../assets/window.png\n', '`alt` is missing')
        self.assertRefused('image: ../assets/window.png\nalt: A.\ncaption: C.\n', 'unknown key `caption`')
        self.assertRefused('image: ../assets/window.png\nalt: A.\nalt: B.\n', '`alt` is stated twice')
        self.assertRefused('image: ../assets/window.png\nalt: [unclosed\n', 'not valid YAML')
        self.assertRefused('', 'the block is empty')
        self.assertRefused('- image: ../assets/window.png\n', 'the block is a mapping')

    def test_pins_are_numbered_from_one_and_placed_in_percent(self):
        figure = 'image: ../assets/window.png\nalt: A.\npins:\n'
        self.assertRefused(figure + '  - {n: 0, x: 1, y: 1}\n', 'pins are numbered from 1')
        self.assertRefused(figure + '  - {n: 1, x: 101, y: 1}\n', 'pin 1 is placed at x 101')
        self.assertRefused(figure + '  - {n: 1, x: 1, y: 1}\n  - {n: 1, x: 2, y: 2}\n', 'pin 1 is placed twice')
        self.assertRefused(figure + '  - {n: 1, x: 1}\n', 'a pin states `n`, `x` and `y`')

    def test_a_pair_is_two_labeled_images_without_pins(self):
        entry = '  - {image: ../assets/before.png, alt: A., label: Before}\n'
        self.assertRefused('images:\n' + entry + '', '`images` is a pair')
        self.assertRefused('images:\n' + entry + '  - {image: ../assets/after.png, alt: B.}\n',
                           'has no `label`')
        self.assertRefused('images:\n' + entry + entry + 'pins: []\n', 'unknown key `pins`')


class _Capture(logging.Handler):
    def __init__(self):
        super().__init__(logging.WARNING)
        self.messages = []

    def emit(self, record):
        self.messages.append(record.getMessage())


class FormatterTests(unittest.TestCase):
    """The blocks as pymdownx.superfences runs them, on a page the hooks announced."""

    def setUp(self):
        self.handler = _Capture()
        logger = logging.getLogger('mkdocs.plugins.guide')
        logger.addHandler(self.handler)
        self.addCleanup(logger.removeHandler, self.handler)

    def render(self, body, first_line=1):
        folder = str(FIXTURE_IMAGES.parent / 'interface')
        fences.begin_page('interface/page.md', folder, str(FIXTURE_IMAGES.parent), body, first_line)
        return markdown.markdown(body, extensions=['pymdownx.superfences'], extension_configs={
            'pymdownx.superfences': {'custom_fences': fences.custom_fences()}})

    GOOD = '```figure\nimage: ../assets/window.png\nalt: A.\n```\n'

    def test_a_valid_block_draws_without_a_warning(self):
        html = self.render('Text.\n\n' + self.GOOD)
        self.assertIn('<figure class="an-figure an-wide">', html)
        self.assertEqual(self.handler.messages, [])

    def test_a_yaml_error_warns_with_the_page_and_the_line_and_leaves_an_error_box(self):
        body = 'Text.\n\n```figure\nimage: ../assets/window.png\nalt: A.\npins: [unclosed\n```\n'
        html = self.render(body, first_line=9)
        self.assertIn('<div class="fence-error" role="alert"><b>This figure block cannot be drawn.</b>', html)
        self.assertEqual(len(self.handler.messages), 1)
        # The fence opens on line 3 of a body that starts on line 9 of its file, line 11; the problem is on the block's
        # third line.
        self.assertIn('interface/page.md:14: figure block: the block is not valid YAML', self.handler.messages[0])

    def test_each_block_reports_its_own_line(self):
        self.render(self.GOOD + '\n' + self.GOOD.replace('window.png', 'absent.png'))
        self.assertEqual(len(self.handler.messages), 1)
        self.assertIn('interface/page.md:7: figure block: image ../assets/absent.png does not exist',
                      self.handler.messages[0])

    def test_a_block_inside_another_fence_is_not_a_block(self):
        html = self.render('````markdown\n```figure\nnot yaml: [\n```\n````\n')
        self.assertNotIn('fence-error', html)
        self.assertEqual(self.handler.messages, [])


if __name__ == '__main__':
    unittest.main()
