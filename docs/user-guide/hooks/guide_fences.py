# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""The guide's fenced block, `figure`: a picture with numbered pins, or a before-and-after pair.

It holds YAML, read with PyYAML's base loader, so every scalar arrives as text; a pin's place is converted to numbers.

````markdown
```figure
image: ../assets/images/interface/overview.webp
alt: The main window, with a number on each of its parts.
pins:
  - {n: 2, x: 91.0, y: 27.5}
```
````

The hooks register the formatter with pymdownx.superfences in `on_config` and call `begin_page` before each page
renders, so the formatter knows the page it is on and the line of its block. SuperFences swallows whatever a formatter
raises and leaves the block as stray text, so the formatter never raises: a block that cannot render becomes a visible
error box and a warning through the `guide` plugin logger, which names the page and the line and which
`mkdocs build --strict` counts.

Tests: docs/user-guide/hooks/guide_fences_test.py
"""

from __future__ import annotations

import html
import os
import re
import textwrap
from dataclasses import dataclass, field

import yaml
from mkdocs.plugins import get_plugin_logger

import guide_model

log = get_plugin_logger('guide')

FIGURE_KEYS = ('image', 'alt', 'pins')
# The width a figure stands at among the text (`figure.an-figure` in the theme's components.css), in the page's pixels.
FIGURE_WIDTH = 760
# A picture no wider than this, a task's column at most, stands beside the steps it opens a page with.
NARROW_WIDTH = 560
PAIR_ENTRY_KEYS = ('image', 'alt', 'label')
PIN_KEYS = ('n', 'x', 'y')

_SCHEME = re.compile(r'^[A-Za-z][A-Za-z0-9+.-]*:')


class FenceError(Exception):
    """A block that cannot render. `line` is the line of the problem inside the block, from 1, when it is known."""

    def __init__(self, message, line=None):
        super().__init__(message)
        self.line = line


@dataclass
class _Page:
    """The page being rendered: its name in messages, its folder and the docs folder, and its blocks' lines."""

    name: str = ''
    folder: str = ''
    docs: str = ''
    blocks: list = field(default_factory=list)


_page = _Page()


def begin_page(name, folder, docs, markdown, first_line=1):
    """Called before a page renders: `markdown` is its body, which starts at `first_line` of its file."""
    global _page
    _page = _Page(name=name, folder=folder, docs=docs,
                  blocks=[[line, textwrap.dedent(source).strip(), False]
                          for language, line, source in guide_model.fence_blocks(markdown, first_line)
                          if language == 'figure'])


def _block_line(source):
    """The line of the opening fence of the block being rendered: the next block of the page with this source, or
    failing that the next one. None when the page's blocks are unknown."""
    wanted = source.strip()
    candidates = [block for block in _page.blocks if not block[2]]
    for block in candidates:
        if block[1] == wanted:
            block[2] = True
            return block[0]
    if candidates:
        candidates[0][2] = True
        return candidates[0][0]
    return None


# --- Reading ---------------------------------------------------------------------------------------------------------

def _construct(node):
    """A YAML node as plain data whose mappings and sequences remember the line they start on (`.line`, from 1)."""
    if isinstance(node, yaml.ScalarNode):
        return node.value
    if isinstance(node, yaml.SequenceNode):
        items = _List(_construct(item) for item in node.value)
        items.line = node.start_mark.line + 1
        return items
    mapping = _Dict()
    mapping.line = node.start_mark.line + 1
    for key_node, value_node in node.value:
        if not isinstance(key_node, yaml.ScalarNode):
            raise FenceError('a key is not plain text', key_node.start_mark.line + 1)
        if key_node.value in mapping:
            raise FenceError('`%s` is stated twice' % key_node.value, key_node.start_mark.line + 1)
        mapping[key_node.value] = _construct(value_node)
    return mapping


class _List(list):
    line = None


class _Dict(dict):
    line = None


def _load(source):
    try:
        node = yaml.compose(source, Loader=yaml.BaseLoader)
    except yaml.YAMLError as error:
        mark = getattr(error, 'problem_mark', None)
        raise FenceError('the block is not valid YAML: %s' % (getattr(error, 'problem', None) or error),
                         mark.line + 1 if mark is not None else None) from error
    if node is None:
        raise FenceError('the block is empty')
    return _construct(node)


def _text(value):
    return isinstance(value, str) and value.strip() != ''


def _number(value):
    """A number written in a block, or None."""
    if not isinstance(value, str):
        return None
    try:
        number = float(value.strip())
    except ValueError:
        return None
    return number if number == number and number not in (float('inf'), float('-inf')) else None


def parse_figure(source, folder, docs):
    """A `figure` block as {'images': [{image, alt, label, width, height}], 'pins': [(n, x, y)], 'pair'}.
    `folder` is the page's folder and `docs` the docs folder, both on disk; FenceError when it is not a figure."""
    data = _load(source)
    if not isinstance(data, dict):
        raise FenceError('the block is a mapping: `image`, `alt` and optionally `pins`, or `images` for a '
                         'before-and-after pair')
    pair = 'images' in data
    allowed = ('images',) if pair else FIGURE_KEYS
    for key in data:
        if key not in allowed:
            raise FenceError('unknown key `%s`%s' % (key, '; a pair states `images` alone' if pair else ''),
                             data.line)
    if pair:
        entries = data['images']
        if not isinstance(entries, list) or len(entries) != 2 or not all(isinstance(entry, dict) for entry in entries):
            raise FenceError('`images` is a pair: two entries of `image`, `alt` and `label`', data.line)
        for entry in entries:
            for key in entry:
                if key not in PAIR_ENTRY_KEYS:
                    raise FenceError('unknown key `%s` in an entry of `images`' % key, entry.line)
            if not _text(entry.get('label')):
                raise FenceError('an entry of `images` has no `label`, such as Before or After', entry.line)
    else:
        entries = [data]
    images = []
    for entry in entries:
        if not _text(entry.get('image')):
            raise FenceError('`image` is missing', entry.line)
        if not _text(entry.get('alt')):
            raise FenceError('`alt` is missing: describe the picture for a reader who cannot see it', entry.line)
        width, height = _image_size(entry['image'].strip(), folder, docs, entry.line)
        images.append({'image': entry['image'].strip(), 'alt': entry['alt'].strip(),
                       'label': entry.get('label', '').strip() if pair else '', 'width': width, 'height': height})
    pins = []
    if data.get('pins') is not None:
        if not isinstance(data['pins'], list):
            raise FenceError('`pins` is a list of {n, x, y}', data.line)
        for pin in data['pins']:
            if not isinstance(pin, dict) or set(pin) != set(PIN_KEYS):
                raise FenceError('a pin states `n`, `x` and `y`', getattr(pin, 'line', None) or data['pins'].line)
            number, x, y = _number(pin['n']), _number(pin['x']), _number(pin['y'])
            if number is None or number != int(number) or number < 1:
                raise FenceError('a pin\'s `n` is %r; pins are numbered from 1' % pin['n'], pin.line)
            if x is None or y is None or not (0 <= x <= 100 and 0 <= y <= 100):
                raise FenceError('pin %d is placed at x %s, y %s; both are percentages from 0 to 100 of the picture\'s '
                                 'width and height' % (number, pin['x'], pin['y']), pin.line)
            if any(int(number) == other[0] for other in pins):
                raise FenceError('pin %d is placed twice' % number, pin.line)
            pins.append((int(number), x, y))
    return {'images': images, 'pins': pins, 'pair': pair}


def _image_size(image, folder, docs, line):
    if _SCHEME.match(image) or image.startswith('/'):
        raise FenceError('image %s is not a path relative to the page' % image, line)
    path = os.path.normpath(os.path.join(folder, image.replace('/', os.sep)))
    if os.path.relpath(path, docs).startswith('..'):
        raise FenceError('image %s lies outside the docs folder' % image, line)
    if not os.path.isfile(path):
        raise FenceError('image %s does not exist' % image, line)
    try:
        size = guide_model.display_size(path)
    except OSError as error:
        raise FenceError('image %s cannot be read: %s' % (image, error), line) from error
    if size is None:
        raise FenceError('image %s is not a PNG, WebP or JPEG file' % image, line)
    return size


# --- Drawing ---------------------------------------------------------------------------------------------------------

def _e(text):
    return html.escape(str(text), quote=True)


def _shot(image, pins=()):
    marks = ''.join('<span class="pin" style="left:%.4g%%;top:%.4g%%"><span class="visually-hidden">Step </span>%d'
                    '</span>' % (x, y, number) for number, x, y in pins)
    label = '<span class="pair-label">%s</span>' % _e(image['label']) if image['label'] else ''
    # The link is the lightbox's: with it in place the lightbox plugin leaves the image alone, and the pins stay over
    # the picture they belong to.
    return ('<div class="shotwrap"><a class="glightbox" href="%s" data-type="image"><img src="%s" alt="%s" width="%d" '
            'height="%d" loading="lazy"></a>%s%s</div>'
            % (_e(image['image']), _e(image['image']), _e(image['alt']), image['width'], image['height'], marks, label))


def render_figure(figure):
    """A parsed `figure` block as HTML: `<figure class="an-figure">` with the picture and its pins, or the pair."""
    if figure['pair']:
        inner = '<div class="pair">%s</div>' % ''.join(_shot(image) for image in figure['images'])
        classes = 'an-figure an-pair'
    else:
        inner = _shot(figure['images'][0], figure['pins'])
        classes = 'an-figure'
        # A picture wider than a figure stands is a wide one, which takes the width of the page.
        width = figure['images'][0]['width']
        if width > FIGURE_WIDTH:
            classes += ' an-wide'
        elif width <= NARROW_WIDTH:
            classes += ' an-narrow'
    return '<figure class="%s">%s</figure>' % (classes, inner)


def error_box(message):
    """What a block that cannot render leaves on the page, so a preview shows it."""
    return ('<div class="fence-error" role="alert"><b>This figure block cannot be drawn.</b> %s</div>'
            % _e(message))


def _fail(source, error):
    line = _block_line(source)
    if line is not None and getattr(error, 'line', None):
        line += error.line
    where = '%s:%d' % (_page.name, line) if line is not None else (_page.name or 'a page')
    log.warning('%s: figure block: %s', where, error)
    return error_box(str(error))


def figure_format(source, language, class_name, options, md, **kwargs):
    """The SuperFences formatter of `figure`."""
    try:
        figure = parse_figure(source, _page.folder, _page.docs)
        _block_line(source)
        return render_figure(figure)
    except Exception as error:  # SuperFences would swallow it and leave the block as stray text.
        return _fail(source, error)


def custom_fences():
    """The entries the hooks add to pymdownx.superfences' `custom_fences`."""
    return [{'name': 'figure', 'class': 'an-figure', 'format': figure_format}]
