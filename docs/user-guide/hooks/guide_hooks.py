# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""The user guide's MkDocs hooks: the data its theme renders from, the HTML passes over each page, and the search index.

mkdocs.yml names this file under `hooks:`. MkDocs puts the file's folder on the import path while it loads it,
so it imports its siblings directly.

- on_config: registers the `controls` and `figure` blocks of guide_fences.py with pymdownx.superfences, reads AFTERNIGHT_GUIDE_VERSION into `extra.guide_version` for the footer, and reads the
  runtimes `extra.guide_runtimes` states.
- on_nav: keeps the nav for the later events.
- on_page_markdown: tells guide_fences.py which page renders next and where its blocks are, for their messages, and
  writes the release's version into the page's summary and text (guide_model.state_release).
- on_page_content: lifts the page's H1 out of its content (the page head renders it), and with it the paragraph under
  it that says what the page is for, wraps tables, makes scrolling blocks reachable by the keyboard, collects the page's
  search entry, dresses the sections the theme draws as components (guide_html.dress_sections), ends a process page's
  settings with a link to what every process shares, and notes which runtimes the page's content uses.
- on_env: builds `extra.guide`, the data the layouts share: the left menu, the processes by their nav group, the page
  the Download button opens, and what the home page draws. It warns about every page whose front matter does not fit
  the schema of guide_model.py, and about a home page that names a page or a heading the guide does not have, so a
  page the theme cannot draw fails the strict build. It warns as well about a runtime that names a script the docs do
  not have, and about a logo far wider than the header draws it.
- on_page_context: adds `gp`, what a page's layout renders: its head, lead and body, its sections, the scripts of the
  runtimes it uses, and on an older process page its "At a glance" card.
- on_post_build: writes search/search_index.js, and a page at each address of data/redirects.yml, which on_env reads and
  warns about.

A runtime is a script too heavy to load with every page - the one that draws the diagrams, the one that typesets the
equations. `extra.guide_runtimes` names each by the class of the elements it draws, and a page loads a runtime's
scripts only when its content has such an element: few pages have a diagram and many have no equation, and a reader
of those would download and compile megabytes of script that draw nothing.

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
RUNTIMES = 'guide_runtimes'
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
    runtimes: list = field(default_factory=list)
    redirects: dict = field(default_factory=dict)  # {old address: (new address, the title of its page)}
    scripts: dict = field(default_factory=dict)


_state = _State()


def on_config(config):
    global _state
    _state = _State()
    config.extra['guide_version'] = os.environ.get('AFTERNIGHT_GUIDE_VERSION', '').strip() or None
    _state.runtimes, problem = guide_model.page_runtimes(config.extra.get(RUNTIMES))
    if problem:
        log.warning('`extra.%s` must be %s', RUNTIMES, problem)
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
    summary = page.meta.get('summary')
    if isinstance(summary, str):
        summary = guide_model.state_release(summary, version)
    else:
        # A page drawn from data shows no text of its own.
        summary = '' if _kind(page.meta) in DATA_DRAWN else guide_model.first_sentence(
            guide_model.plain_text(guide_model.opening(markdown)))
    _state.summaries[page.file.src_uri] = summary
    return markdown


def _kind(meta):
    return meta.get('kind') if meta.get('kind') in guide_model.KINDS else FALLBACK_KIND


def _summary(page):
    """What a page is for, in a sentence: the first of its text, or the `summary` an older page states."""
    return _state.summaries.get(page.file.src_uri, '')


def on_page_content(html, page, config, files):
    meta = page.meta or {}
    kind = _kind(meta)
    title_html, title_text, h1_id, html = guide_html.lift_h1(html)
    intro = ''
    if kind not in DATA_DRAWN and not guide_model.is_older(meta):
        intro, html = guide_html.lift_intro(html)
    html = guide_html.focusable_scrollers(guide_html.wrap_tables(html))
    _state.heads[page.file.src_uri] = {'title_html': title_html, 'title': title_text or page.title, 'id': h1_id,
                                       'intro': intro}
    if kind != 'home':
        words = meta.get('search')
        _state.search.append(guide_search.page_entry(
            '' if kind in DATA_DRAWN else html, page.url, page.title, title_text, guide_model.menu_paths(meta),
            _summary(page), [word for word in words if isinstance(word, str)] if isinstance(words, list) else ()))
    html = guide_html.dress_sections(html, kind)
    shared = files.get_file_from_path(config.extra.get(EVERY_PROCESS) or '')
    if kind == 'process' and shared and not guide_model.is_older(meta):
        html = guide_html.end_settings(html, get_relative_url(shared.url, page.url))
    # A page drawn from data shows no body, so nothing in its body needs a runtime.
    _state.scripts[page.file.src_uri] = [] if kind in DATA_DRAWN else [
        script for runtime in _state.runtimes if guide_html.has_class(html, runtime.marker)
        for script in runtime.scripts]
    # The anchors the layouts add, which MkDocs cannot see in the Markdown: a link to one from another page is valid.
    anchors = getattr(page, 'present_anchor_ids', None)
    if anchors is not None:
        if kind == 'catalog':
            anchors.update(_group_id(group.title) for group in _process_groups(page))
        elif _glance(meta):
            anchors.add('at-a-glance')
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


def _data_state(meta):
    """What a process page states of the image it takes and leaves: {'given', 'left'}, or None."""
    given = meta.get('data_in') if meta.get('data_in') in guide_model.DATA_STATES else None
    left = meta.get('data_out') if meta.get('data_out') in guide_model.DATA_STATES else None
    return {'given': given, 'left': left} if given or left else None


def _home(page, pages):
    """What the home page draws from its front matter, its pages resolved against the nav: `starts` as {'title',
    'text', 'url'}, `wants` as {'want', 'links'} and `more` as links, a link {'label', 'url'}. A page or a heading
    the guide does not have is a warning."""
    meta = page.meta or {}
    where = page.file.src_uri
    by_source = {other.file.src_uri: other for other in pages}

    def link(target, what):
        label, target = (target.get('label'), target.get('page')) if isinstance(target, dict) else (None, target)
        source, _, anchor = target.partition('#') if isinstance(target, str) else ('', '', '')
        found = by_source.get(source)
        if found is None:
            log.warning('%s: `%s` names %s, which is no page of the nav', where, what, target)
            return None
        if anchor and anchor not in (getattr(found, 'present_anchor_ids', None) or ()):
            log.warning('%s: `%s` names %s, and the page has no such heading', where, what, target)
        return {'label': label or found.title, 'url': found.url + ('#' + anchor if anchor else '')}

    def listed(key):
        return meta[key] if isinstance(meta.get(key), list) else []

    def links(targets, what):
        return [found for found in (link(target, what) for target in targets) if found]

    starts = []
    for entry in listed('starts'):
        found = link(entry.get('page'), 'starts') if isinstance(entry, dict) else None
        if found:
            starts.append({'title': entry.get('title'), 'text': entry.get('text'), 'url': found['url']})
    return {
        'starts': starts,
        'wants': [{'want': entry.get('want'), 'links': links(entry.get('pages') or [], 'wants')}
                  for entry in listed('wants') if isinstance(entry, dict)],
        'more': links(listed('more'), 'more'),
    }


def _validate(page):
    meta = page.meta or {}
    where = page.file.src_uri
    if not meta:
        log.warning('%s: the page has no front matter; the theme needs at least its `kind`', where)
        return
    for key, message in guide_model.validate_meta(meta):
        log.warning('%s: %s', where, message)


def _check_assets(config, files):
    """Warns about what every page would load and the docs do not hold as they should: a runtime's script that is no
    file of the docs folder, and a logo far wider than the header draws it."""
    for runtime in _state.runtimes:
        for script in runtime.scripts:
            if files.get_file_from_path(script) is None:
                log.warning('`extra.%s`: the runtime of `%s` names %s, which is no file of the docs folder', RUNTIMES,
                            runtime.marker, script)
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
    _check_assets(config, files)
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


def _yes_no(value):
    return 'Yes' if value else 'No'


def _glance(meta):
    """The "At a glance" card of an older process page that states `glance`: [{'label', 'value' or 'lines', 'full',
    'mono'}]. Another page draws no card."""
    stated = meta.get('glance')
    if _kind(meta) != 'process' or not isinstance(stated, dict) or not guide_model.is_older(meta):
        return []
    rows = [{'label': 'Menu', 'lines': guide_model.menu_paths(meta), 'mono': True, 'full': True}]
    data = _data_state(meta)
    if data:
        if data['given'] and data['left']:
            words = ('%s data, kept %s' if data['given'] == data['left'] else '%s data in, %s out') % (
                data['given'], data['left'])
        else:
            words = '%s data %s' % (data['given'] or data['left'], 'in' if data['given'] else 'out')
        rows.append({'label': 'Image', 'value': words[0].upper() + words[1:]})
    if isinstance(meta.get('destructive'), bool):
        rows.append({'label': 'Target', 'value': 'Replaced, with a history step' if meta['destructive']
                     else 'Left as it is'})
    if meta.get('preview') in guide_model.PREVIEW_MODES:
        rows.append({'label': 'Preview', 'value': {'real-time': 'Real-time', 'static': 'Static', 'none': 'None'}
                     [meta['preview']]})
    if isinstance(meta.get('sequences'), bool):
        rows.append({'label': 'Sequences', 'value': _yes_no(meta['sequences'])})
    if meta.get('masks') in guide_model.MASK_MODES:
        rows.append({'label': 'Masks', 'value': {'post-blend': 'Blended after the process',
                                                 'modulates': 'Modulate the process', 'none': 'Not used'}
                     [meta['masks']]})
    if isinstance(meta.get('external'), str):
        rows.append({'label': 'External tools', 'value': 'None' if meta['external'].strip().lower() == 'none'
                     else meta['external']})
    for key, label in (('enabled', 'Enabled when'), ('inputs', 'Inputs'), ('outputs', 'Outputs'),
                       ('state', 'Recommended image state')):
        if isinstance(stated.get(key), str):
            rows.append({'label': label, 'value': stated[key], 'full': True})
    return rows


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
        'short': kind not in DATA_DRAWN and not guide_model.is_older(meta),
        'menus': menus if len(menus) <= STATED_MENUS else [],
        'sections': _sections(page),
        'glance': _glance(meta),
        'home': _state.home.get(page.file.src_uri),
        'lead': lead,
        'body': body,
        'scripts': _state.scripts.get(page.file.src_uri, []),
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
