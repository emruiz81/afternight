# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""The user guide's MkDocs hooks: the data its theme renders from, the HTML passes over each page, and the search index.

mkdocs.yml names this file under `hooks:`. MkDocs puts the file's folder on the import path while it loads it,
so it imports its siblings directly.

- on_config: registers the `figure` block of guide_fences.py with pymdownx.superfences, and reads
  AFTERNIGHT_GUIDE_VERSION into `extra.guide_version` for the footer.
- on_nav: keeps the nav for the later events.
- on_page_markdown: tells guide_fences.py which page renders next and where its blocks are, for their messages, and
  writes the release's version into the page's text (guide_model.state_release).
- on_page_content: lifts the page's H1 out of its content (the page head renders it), and with it the paragraph under
  it that says what the page is for, wraps tables, makes scrolling blocks reachable by the keyboard, collects the page's
  search entry, names what the theme draws in its own way (guide_html.dress), and ends a process page's settings with a
  link to what every process shares.
- on_env: builds `extra.guide`, the data the layouts share: the left menu, the processes by their nav group, the page
  the Download button opens, and what the home page draws. It warns about every page whose front matter does not fit
  the schema of guide_model.py, and about a home page that names a page or a heading the guide does not have, so a
  page the theme cannot draw fails the strict build. It warns as well about a logo far wider than the header draws it.
- on_page_context: adds `gp`, what a page's layout renders: its head, lead and body, and its sections.
- on_post_build: writes search/search_index.js, and a page at each address of data/redirects.yml, which on_env reads and
  warns about.

Every problem is a warning through the `guide` plugin logger, which `mkdocs build --strict` counts.

Tests: docs/user-guide/hooks/guide_hooks_test.py
"""

from __future__ import annotations

import os
import re
from dataclasses import dataclass, field

from mkdocs.plugins import get_plugin_logger
from mkdocs.structure.pages import Page
from mkdocs.utils import get_relative_url

import guide_fences
import guide_html
import guide_model
import guide_redirects
import guide_search

log = get_plugin_logger('guide')

FALLBACK_KIND = 'reference'
# The home page and the catalog are drawn from data: neither shows a body.
DATA_DRAWN = ('home', 'catalog')
# A page with fewer sections than this is read by scrolling; one with as many lists them under its summary.
LISTED_SECTIONS = 4
# A page found in more places than this says none: its text tells them apart.
STATED_MENUS = 3
SUPERFENCES = 'pymdownx.superfences'
DOWNLOAD = 'guide_download'
EVERY_PROCESS = 'guide_every_process'
REDIRECTS = os.path.join('data', 'redirects.yml')
# The header draws the logo 30 px wide, and every page loads it: this many pixels are sharp on any screen.
LOGO_PIXELS = 128


@dataclass
class _State:
    nav: object = None
    heads: dict = field(default_factory=dict)
    summaries: dict = field(default_factory=dict)
    search: list = field(default_factory=list)
    home: dict = field(default_factory=dict)
    redirects: dict = field(default_factory=dict)  # {old address: (new address, the title of its page)}


_state = _State()


def on_config(config):
    global _state
    _state = _State()
    config.extra['guide_version'] = os.environ.get('AFTERNIGHT_GUIDE_VERSION', '').strip() or None
    fences = config.mdx_configs.setdefault(SUPERFENCES, {}).setdefault('custom_fences', [])
    names = [fence.get('name') for fence in fences]
    fences.extend(fence for fence in guide_fences.custom_fences() if fence['name'] not in names)
    return config


def _menu(items):
    """The nav as the left menu draws it: a section is {'title', 'items', 'holds'} - `holds` the addresses of every
    page in it, so the menu opens on the reader's - and a page {'title', 'url'}."""
    entries = []
    for item in items:
        if isinstance(item, Page):
            entries.append({'title': item.title, 'url': item.url})
        elif item.is_section:
            within = _menu(item.children)
            holds = {entry['url'] for entry in within if 'url' in entry}
            entries.append({'title': item.title, 'items': within,
                            'holds': holds.union(*(entry['holds'] for entry in within if 'holds' in entry))})
    return entries


def on_nav(nav, config, files):
    _state.nav = nav
    return nav


def on_page_markdown(markdown, page, config, files):
    source = page.file.abs_src_path
    body, first_line = markdown, 1
    try:
        front = guide_model.split_front_matter(guide_model.read_text(source))
        body, first_line = front.body, front.body_line
    except OSError:
        pass  # A page some plugin generated: its blocks are found in what MkDocs read, without the file's lines.
    guide_fences.begin_page(page.file.src_uri, os.path.dirname(source), os.path.abspath(config.docs_dir), body,
                            first_line)
    version = config.extra.get('guide_version')
    markdown = guide_model.state_release(markdown, version)
    # A page drawn from data shows no text of its own.
    _state.summaries[page.file.src_uri] = (page.meta.get('summary') or '') if _kind(page.meta) in DATA_DRAWN else (
        guide_model.first_sentence(guide_model.plain_text(guide_model.opening(markdown))))
    return markdown


def _kind(meta):
    return meta.get('kind') if meta.get('kind') in guide_model.KINDS else FALLBACK_KIND


def _summary(page):
    """What a page is for, in a sentence: the first of its text, or the `summary` the catalog states."""
    return _state.summaries.get(page.file.src_uri, '')


def on_page_content(html, page, config, files):
    meta = page.meta or {}
    kind = _kind(meta)
    title_html, title_text, h1_id, html = guide_html.lift_h1(html)
    intro = ''
    if kind not in DATA_DRAWN:
        intro, html = guide_html.lift_intro(html)
    html = guide_html.focusable_scrollers(guide_html.wrap_tables(html))
    _state.heads[page.file.src_uri] = {'title_html': title_html, 'title': title_text or page.title, 'id': h1_id,
                                       'intro': intro}
    if kind != 'home':
        words = meta.get('search')
        _state.search.append(guide_search.page_entry(
            '' if kind in DATA_DRAWN else html, page.url, page.title, title_text, guide_model.menu_paths(meta),
            _summary(page), [word for word in words if isinstance(word, str)] if isinstance(words, list) else ()))
    html = guide_html.dress(html)
    shared = files.get_file_from_path(config.extra.get(EVERY_PROCESS) or '')
    if kind == 'process' and shared:
        html = guide_html.end_settings(html, get_relative_url(shared.url, page.url))
    # The anchors the catalog's layout adds, which MkDocs cannot see in the Markdown: a link to one is valid.
    anchors = getattr(page, 'present_anchor_ids', None)
    if kind == 'catalog' and anchors is not None:
        anchors.update(_group_id(group.title) for group in _process_groups(page))
    return html


def _process_groups(catalog):
    """The nav groups beside the catalog, which hold the processes it lists."""
    return [item for item in (catalog.parent.children if catalog.parent else []) if item.is_section]


def _group_id(title):
    """The address of a group on the catalog: `Noise Reduction` is `#noise-reduction`."""
    return re.sub(r'[^a-z0-9]+', '-', title.lower()).strip('-')


def _processes(pages):
    """The catalog's groups in nav order: [{'title', 'id', 'pages': [{'title', 'url', 'summary'}]}]. A reference page
    beside a process is not a process and is not listed."""
    catalog = next((page for page in pages if (page.meta or {}).get('kind') == 'catalog'), None)
    groups = []
    for group in _process_groups(catalog) if catalog else []:
        members = [{'title': page.title, 'url': page.url, 'summary': _summary(page)}
                   for page in group.children if isinstance(page, Page) and (page.meta or {}).get('kind') == 'process']
        if members:
            groups.append({'title': group.title, 'id': _group_id(group.title), 'pages': members})
    return groups


def _home(page, pages):
    """What the home page draws: its front matter, each entry that names a page with the page's address as `url` and
    its nav label as `label`, and each that shows a picture with the picture's size as `width` and `height`. A page, a
    heading or a picture the guide does not have is a warning."""
    where = page.file.src_uri
    by_source = {other.file.src_uri: other for other in pages}

    def link(target, key):
        source, _, anchor = target.partition('#')
        found = by_source.get(source)
        if found is None:
            log.warning('%s: `%s` names %s, which is no page of the nav', where, key, target)
            return {}
        if anchor and anchor not in (getattr(found, 'present_anchor_ids', None) or ()):
            log.warning('%s: `%s` names %s, and the page has no such heading', where, key, target)
        return {'label': found.title, 'url': found.url + ('#' + anchor if anchor else '')}

    def picture(path, key):
        file = os.path.join(page.file.src_dir or '', path)
        size = guide_model.image_size(file) if os.path.isfile(file) else None
        if size is None:
            log.warning('%s: `%s` shows %s, which is no picture of the docs folder', where, key, path)
            return {}
        return dict(zip(('width', 'height'), size))

    def drawn(value, key):
        if isinstance(value, list):
            return [drawn(item, key) for item in value]
        if not isinstance(value, dict):
            return value
        entry = {name: drawn(item, key) for name, item in value.items()}
        if isinstance(value.get('page'), str):
            entry = {**link(value['page'], key), **entry}
        if isinstance(value.get('picture'), str):
            entry.update(picture(value['picture'], key))
        return entry

    return {key: drawn(value, key) for key, value in (page.meta or {}).items()}


def _validate(page):
    meta = page.meta or {}
    where = page.file.src_uri
    if not meta:
        log.warning('%s: the page has no front matter; the theme needs at least its `kind`', where)
        return
    for key, message in guide_model.validate_meta(meta):
        log.warning('%s: %s', where, message)


def _check_logo(config):
    """Warns about a logo far wider than the header draws it, which every page would load."""
    logo = config.theme['logo'] if 'logo' in config.theme else None
    if isinstance(logo, str):
        path = os.path.join(config.docs_dir, logo)
        size = guide_model.image_size(path) if os.path.isfile(path) else None
        if size and size[0] > LOGO_PIXELS:
            log.warning('`theme.logo` (%s) is %d px wide; every page loads it and the header draws it 30 px wide, so '
                        'keep it within %d px', logo, size[0], LOGO_PIXELS)


def _heading_ids(entries):
    return [identity for entry in entries for identity in [entry.id] + _heading_ids(entry.children)]


def _read_redirects(config, pages):
    """The old addresses of the guide, with a warning for each that leads nowhere."""
    path = os.path.join(os.path.dirname(config.config_file_path or ''), REDIRECTS)
    if not os.path.isfile(path):
        return {}
    redirects, problems = guide_redirects.read(guide_model.read_text(path))
    headings = {page.url: _heading_ids(page.toc) for page in pages}
    for problem in problems + guide_redirects.problems_of(redirects, headings):
        log.warning('%s: %s', REDIRECTS.replace(os.sep, '/'), problem)
    titles = {page.url: page.title for page in pages}
    return {old: (new, titles[new.partition('#')[0]]) for old, new in redirects.items()
            if old not in titles and new.partition('#')[0] in titles}


def on_env(env, config, files):
    _check_logo(config)
    nav = _state.nav
    # A process of two menus is in two groups of the nav, and is one page.
    pages = list({page.file.src_uri: page for page in nav.pages}.values()) if nav else []
    for page in pages:
        _validate(page)
    for page in pages:
        if (page.meta or {}).get('kind') == 'home':
            _state.home[page.file.src_uri] = _home(page, pages)
    _state.redirects = _read_redirects(config, pages)
    source = config.extra.get(DOWNLOAD)
    download = next((page.url for page in pages if page.file.src_uri == source), None)
    if source and download is None:
        log.warning('`extra.%s` names %s, which is no page of the nav', DOWNLOAD, source)
    config.extra['guide'] = {
        'version': config.extra.get('guide_version'),
        # The home page is the header's logo, and no entry of the menu.
        'menu': [entry for entry in _menu(nav.items if nav else []) if 'items' in entry],
        'processes': _processes(pages),
        'download': download,
    }
    return env


def _sections(page):
    """The page's `<h2>` sections as {'title', 'url'}, when it has enough of them to be worth a list."""
    sections = [{'title': item.title, 'url': item.url} for top in page.toc or []
                for item in (top.children if top.level == 1 else [top])]
    return sections if len(sections) >= LISTED_SECTIONS else []


def on_page_context(context, page, config, nav):
    meta = page.meta or {}
    kind = _kind(meta)
    head = _state.heads.get(page.file.src_uri, {})
    lead, body = guide_html.split_lead(page.content or '')
    menus = guide_model.menu_paths(meta)
    context['guide'] = context['config'].extra['guide']
    context['gp'] = {
        'kind': kind,
        'layout': kind if kind in DATA_DRAWN else 'page',
        'title_html': head.get('title_html') or page.title,
        'title': head.get('title') or page.title,
        'h1_id': head.get('id', ''),
        'summary': _summary(page),
        'intro': head.get('intro', ''),
        'menus': menus if len(menus) <= STATED_MENUS else [],
        'sections': _sections(page),
        'home': _state.home.get(page.file.src_uri),
        'lead': lead,
        'body': body,
    }
    return context


def on_template_context(context, template_name, config):
    """The 404 page, a static template with no page of its own: the shared data, and no page data."""
    context['guide'] = config.extra['guide']
    context['gp'] = None
    return context


def on_post_build(config):
    folder = os.path.join(config.site_dir, 'search')
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, 'search_index.js'), 'w', encoding='utf-8', newline='\n') as handle:
        handle.write(guide_search.index_script(_state.search))
    for old, (new, title) in _state.redirects.items():
        path = os.path.join(config.site_dir, *old.split('/'))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w', encoding='utf-8', newline='\n') as handle:
            handle.write(guide_redirects.page_html(old, new, title, config.site_url))
