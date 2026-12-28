# User Guide Authoring

> **Audience:** contributors who write, review, build or publish the end-user guide in `docs/user-guide/`.
>
> **Source of truth:** for the site, the configuration, templates, data and scripts this document names; for what
> a page says, the product's current source and tests.

The user guide is a MkDocs site in a theme of its own, written in Markdown. It is built from a locked toolchain,
works when opened from disk, ships inside the installers and is published to GitHub Pages with each release. This document states the
rules a change to the guide follows: where its parts live, how it is built and shipped, what a page's statements
are read from and how its media is handled.
[USER_GUIDE_STYLE.md](USER_GUIDE_STYLE.md) says how a page is written.

## Contents

1. [Layout](#layout)
2. [Building](#building)
3. [Page metadata](#page-metadata)
4. [The guide's own theme](#the-guides-own-theme)
5. [Offline site, packaging and publication](#offline-site-packaging-and-publication)
6. [Sources of truth](#sources-of-truth)
7. [Verifying in the application](#verifying-in-the-application)
8. [Media](#media)
9. [Naming other programs](#naming-other-programs)
10. [Scope of a change](#scope-of-a-change)
11. [Definition of done](#definition-of-done)
12. [Checks](#checks)

## Layout

| Path | Holds |
| --- | --- |
| `docs/user-guide/mkdocs.yml` | The site: the theme's keys, the hook file, the one plugin, the Markdown extensions, the local runtimes and the `nav:` tree. |
| `docs/user-guide/requirements.in` | The direct pins of the documentation toolchain. |
| `docs/user-guide/requirements.txt` | The resolved lock, with hashes, generated from `requirements.in`. |
| `docs/user-guide/requirements-capture.in`, `requirements-capture.txt` | Pillow, pinned and locked for the script that prepares a captured picture ([Media](#media)). Installed by hand by whoever captures, never in continuous integration. |
| `docs/user-guide/SCREENSHOTS.md` | How a picture of the application is captured and prepared ([Media](#media)). |
| `docs/user-guide/captures/` | The recipes of the guide's pictures: a JSON file per group of pages, each picture with its page, the roles of the data it opens, what it shows and the capture script's options, and `roles.json`, what each role of data is ([Media](#media)). |
| `docs/user-guide/docs/en/` | The English pages; `mkdocs.yml` names this directory `docs_dir`. |
| `docs/user-guide/data/` | The guide's data: `limits.yml`, the budgets of a page, and `vocabulary.yml`, the words a page does not use ([What a complete page contains](#what-a-complete-page-contains)); `redirects.yml`, the addresses of pages that are gone; `searches.yml`, what people type in the search box and the pages that answer it ([Search](#search)); and `ui/`, the inventory of the controls every process window opens with, and `ui/shell/`, the inventory of the main window's own parts and the record of its menu bar, which tests of the application write ([The windows' controls](#the-windows-controls)). |
| `docs/user-guide/hooks/` | The theme's MkDocs hooks - `guide_hooks.py` (the events, and the only file `mkdocs.yml` names), `guide_fences.py` (the `controls` and `figure` blocks), `guide_redirects.py` (the pages at old addresses), `guide_html.py` (the passes over each page's HTML) and `guide_search.py` (the search index) - and `guide_model.py`, the schema of the pages' front matter and the readers of the guide's data and navigation, which the hooks and `check_user_guide.py` share; their tests beside them. |
| `docs/user-guide/hooks/fixtures/components/` | A small made-up guide that shows every page kind and component of the theme. The hooks' tests build it strictly, and it is the site to look at while changing the theme ([Components and blocks](#components-and-blocks)). |
| `docs/user-guide/theme/` | The theme: `main.html`, `base.html`, `404.html`, the three layouts in `layouts/`, the shared parts in `partials/`, and under `assets/guide/` its CSS (`tokens.css` a copy of the website's), JavaScript and fonts. |
| `docs/user-guide/docs/en/assets/images/` | Committed screenshots and example images. |
| `docs/user-guide/docs/en/assets/javascripts/` | The vendored MathJax runtime with its fonts and configuration, and the Mermaid runtime with its initializer. |
| `docs/user-guide/MEDIA_PROVENANCE.md` | The provenance of every committed image and retained diagram, and the offline runtime policy. |
| `docs/user-guide/site/` | The built site. Git ignores it, as it ignores the helpers' environment in `docs/user-guide/.venv/`. |

## Building

The build tool creates a virtual environment in `docs/user-guide/.venv`, installs the lock into it with
`--require-hashes` and runs the strict build, on either platform (the `user-guide` target of a configured tree runs the
same):

```text
python build/scripts/tools/build_user_guide.py
```

The direct commands work in any environment that has the lock installed:

```bash
pip install --require-hashes -r docs/user-guide/requirements.txt
mkdocs build -f docs/user-guide/mkdocs.yml --strict
mkdocs serve -f docs/user-guide/mkdocs.yml
```

- The strict build is the gate every change passes. It turns each warning into a failure: a link to a missing page
  or anchor, a page left out of the nav (`validation` in `mkdocs.yml` raises all three to warnings), front matter
  that does not fit its schema, a `controls` or `figure` block that cannot be drawn. It proves the site's structure,
  not what a page says.
- `AFTERNIGHT_GUIDE_VERSION` names the version the build states in its footer and links on the Installation page. A
  release sets it; without it the guide says it was built from the development line.
- A new page is listed under `nav:` in `mkdocs.yml` and opens with front matter ([Page metadata](#page-metadata));
  `check_user_guide.py` holds both.
- The toolchain is four direct pins in `requirements.in`: MkDocs, pinned exactly because MkDocs 2.x loads neither
  this theme nor its hooks; the lightbox plugin; the PyMdown extensions; and Pygments, which colors code and which
  nothing else requires. It changes there. Regenerate the lock with pip-tools, run the strict build, and commit both
  files together; the lock is never edited by hand:

  ```bash
  python -m piptools compile --generate-hashes --output-file docs/user-guide/requirements.txt docs/user-guide/requirements.in
  ```

## Page metadata

Every page opens with YAML front matter that states what the guide's theme and checks need to know about it. MkDocs
reads it and keeps it out of the rendered page. `docs/user-guide/hooks/guide_model.py` holds its schema, which the
guide's hooks and `check_user_guide.py` share, so the build and the check read one definition.

```yaml
---
kind: process
menu: Process > Intensity Transformations > Histogram Transformation
search: [stretch, levels, histogram, midtones, black point]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A calibrated linear master, mono or RGB, after gradient removal and color calibration.
derived: true
---
```

| Key | Pages | Value |
| --- | --- | --- |
| `kind` | Every page | `home`, `catalog`, `process`, `interface`, `tutorial`, `workflow` or `reference`. It picks the rules the page is held to, and the home page's and the catalog's layout. |
| `search` | Every page but the home page | The plain words a reader may type for the page that its title and first sentence do not have, a list of short phrases: `[remove stars, starless]` ([Search](#search)). |
| `menu` | Process; any other page may state it | The menu path as the application shows it, with ` > ` between the levels, or a list of paths. The page says it under its title. |
| `derived` | Process | `true` when the process's result is computed, in whole or in part, by another project's code or a bundled upstream library, or by an external tool or service, or needs licensed data. The page credits that work ([Naming other programs](#naming-other-programs)). |
| `preview`, `sequences`, `masks`, `external`, `glance` | Process | What the website's list of processes says of it, which the page does not show: the preview (`real-time`, `static` or `none`), whether sequences are processed, what a mask does (`post-blend`, `modulates` or `none`), what the process needs from outside (`none` or a short phrase), and under `glance` the `state` of the image it suits. The website reads its sentence from the page's first paragraph, so these keys stay where they are. A process page states them all, and `derived` (rule R12). |
| `controls_ignore` | Process | The controls of the window the page does not name on purpose, each as `{label, reason}`, with the `object` of the one control meant when the window has several of that label ([The windows' controls](#the-windows-controls)). |
| `starts`, `wants`, `more` | Home | What the home page is drawn from ([Pages drawn from data](#pages-drawn-from-data)). |

- **An older page** states a `summary`, which a page written to [USER_GUIDE_STYLE.md](USER_GUIDE_STYLE.md) says in its
  first sentence, and with it `data_in`, `data_out`, `destructive`, `needs` and the other texts of `glance`, which draw
  its "At a glance" card. A page that is rewritten drops them all, and is from then on held to the style guide.
- **One source per fact.** An unknown key is an error. A fact that has a source of its own is not repeated in front
  matter: the title is the page's H1 and its nav label, the category is its nav group, related pages are links in its
  text, and its length budget belongs to the guide's limits. Duplicated facts drift.
- **A process is where the application has it.** The nav has the groups of the Process menu, in the menu's order and
  under its names, and "Image menu" for the commands of the Image menu; a process is in the group of its `menu`, under
  the name of its menu entry, and one of two menus is in both. A reader who knows the application then knows the guide,
  and rule R3 holds it.
- **Menus.** `check_user_guide.py` reads the application's menus from the shell core's `MenuTree.cpp`, their labels from
  `ActionCatalogue.cpp` and its registered actions from `ProcessRegistryBuiltins.cpp` and from the rows of the table of
  channel and conversion commands in `ChannelActions.cpp`, which the registry registers a command for each of, and the
  menu bar of the main window as it is once built from the record `docs/user-guide/data/ui/shell/shell.menu-bar.json`,
  which holds the entries the window adds to the menu tree - View > Command Palette..., View > Night,
  View > Density > Compact, File > New Project..., Window > New Workspace and the rest ([The main window's own
  controls](#the-main-windows-own-controls)). Every `menu` path a page states must exist in either. A path may name a
  submenu, which covers every action under it, as the Non-Interactive Processes page names the submenus of immediate
  actions. Every registered action, and every other action of the Process menu, must sit on some page's `menu`, so a
  process cannot ship without a page.

## The guide's own theme

The guide is drawn by a theme of its own that wears the website's look: the templates and assets under
`docs/user-guide/theme/`, the hooks under `hooks/` and the data under `data/`.

- **MkDocs 1.6.1, a custom theme.** `theme.name: null` with `custom_dir: theme`; with no named theme MkDocs reads no
  `mkdocs_theme.yml`, so the theme's keys are in `mkdocs.yml`. Material for MkDocs is in maintenance mode, and its
  layout fought the design. MkDocs 2.x loads neither a 1.x theme nor hooks, so MkDocs is pinned exactly; the hooks
  stay small, plain Python, so a later move costs little.
- **One hook file, one plugin.** `mkdocs.yml` names `hooks/guide_hooks.py` alone: MkDocs puts a hook's folder on the
  import path while it loads it, so the file imports its siblings and registers the `controls` and `figure` blocks
  itself, and the build needs no `PYTHONPATH`. The only plugin is the lightbox; naming `plugins:` at all is what
  keeps MkDocs' own search plugin out.
- **One layout.** Every page has the same header - the mark, the search box and the Download button, which opens the page
  `extra.guide_download` names - and the same menu at its left, the whole nav, open where the page is. The page is its
  title, what it is for with its menu path, a line of links to its sections when it has four or more, and its text
  (`layouts/page.html`; an older process page's "At a glance" follows its lead). Only the home page and the catalog differ:
  they are drawn from data ([Pages drawn from data](#pages-drawn-from-data)). Nothing else on a page leads anywhere: a
  second menu, a trail of parents or a list of the page's controls makes a reader choose where to look before they
  can look.
- **The hooks** (`guide_hooks.py`) read `AFTERNIGHT_GUIDE_VERSION` (the footer's version, or "development build"), lift
  each page's H1, wrap tables and make code blocks and display equations reachable by the keyboard, collect the search
  index, and hand the layouts `guide` (the data every page shares) and `gp` (the page's). Every page whose front matter
  does not fit the schema is a warning, which the strict build counts.
- **The website's skin.** `theme/assets/guide/css/tokens.css` is a verbatim copy of the website's
  `assets/css/tokens.css`, and `guide-tokens.css` holds what only the guide needs. Two files do not justify a shared
  package; rule R16 of `check_user_guide.py` holds the copy to the website's file where both are at hand.
- **Fonts are self-hosted:** Inter, Sora and JetBrains Mono, Fontsource's Latin subsets, the same files as the
  website's, under the SIL Open Font License. No font, script or stylesheet comes from the network.
- **The theme follows the reader.** An inline script in the head sets `data-theme` before the first paint, from the
  choice the toggle stored (read inside `try`, since a browser may keep no storage for a local file) or else from the
  system's color scheme; without a stored choice the page follows the system as it changes. The button in the footer
  dispatches `an-themechange` for whatever draws in theme colors.
- **Breakpoints.** The menu and the page side by side from 960 px; below it the menu is a drawer the header's button
  opens, and below 640 px the search results take the window's width. Anything wider than the column - a table, a code
  block, an equation, a diagram - scrolls in its own box, and the page is never wider than the window.

### Search

A reader who types what they want finds its page. The search answers with pages, not with places inside them: each
result is a page's name, its menu path and what it is for.

- **No server, no library.** A page opened from disk can neither `fetch()` a file nor start a worker, which the client
  of MkDocs' own search plugin needs. The hooks write `search/search_index.js`, one entry per page, as a script that
  sets `window.__guideSearchIndex`, and `search.js` loads it on the first focus of the box or `/`. The keys are `/`,
  Up, Down, Enter and Esc.
- **What ranks a page** is `rank` in `search.js`: its name in the menu and its title first, then its `search` words,
  its first sentence, its headings and at last its text, each word taken without its ending. A page with every word typed
  comes before a page with some of them.
- **Plain words.** A reader types "remove stars" and the application says "Starnet++". The words of a page's title and
  first sentence are found as they are; the ones it does not use go in its `search` list. Give a page the words of its own
  task only: a word on ten pages finds none of them.
- **The searches of `data/searches.yml`** are fifty of what people type, each with the pages that answer it. Rule R17
  runs them on the built site with the search box's own script: every one finds a page of its own among the first three
  results, and at least `first` of them as the first. When a search a reader made does not find its page, add it there
  and give the page its words.

### Components and blocks

A page is plain Markdown. The theme draws some of it as components, found by where it sits, so that a page stays
readable as text:

| Where | Markdown | Drawn as |
| --- | --- | --- |
| The top of a page | The paragraph under the H1 | The page's first line, followed by where the menu has it |
| Before the first `##` | A `figure` of a window's column, then the steps | The picture beside the steps from 821 px |
| Any page | A table whose first column is "Setting" | The table of settings; under a `###` heading its column titles are not repeated |
| Process page, the end of `## Settings` | - | The link to what every process has (`guide_every_process` in `mkdocs.yml`) |
| Any page | A line that opens with `Credits:` | The credits, in small text |

An older page has the components of its sections as well: step cards, troubleshooting cards, a tutorial's branches,
checkpoints and result box, which `guide_html.dress_sections` finds by the words of each `##` heading.

Two fenced blocks hold what Markdown cannot say. Both are YAML read with PyYAML's base loader, so `Off`, `Yes` and
`No` stay the words a window shows. `guide_fences.py` registers them with SuperFences, which would swallow an
exception and leave stray text: a block that cannot be drawn becomes a visible error box and a warning that names the
page and the line, so `mkdocs serve` shows it and the strict build refuses it.

````markdown
```controls
window: Histogram Transformation
controls:
  - name: Shadows
    kind: spinbox
    default: "0.000000"
    widget: {min: 0, max: 1, step: 0.01, decimals: 6}
    range: Not forced below Highlights.
    effect: Higher maps more low samples to black and rescales the rest; lower keeps more shadow range.
    tradeoff: Raising it can erase faint signal for good.
  - name: Channel
    kind: combo
    default: RGB
    options: [RGB, Red, Green, Blue]
    effect: Chooses the channel the sliders move.
```
````

- **`controls`** is a block of the older pages, which a table of settings replaces. It holds one window's controls: a mapping of `window` and `controls`, or a plain list on a page with
  one window. A control states `name`, `kind`, `default` and `effect`, and may state `range`, `enabled`, `tradeoff`,
  `scope`, `persistence` and `note`. `kind` is `spinbox`, `slider`, `combo`, `check`, `radio`, `toolbutton`, `button`,
  `field`, `action` or `readout`. A spin box or slider needs `widget.min` and `widget.max` (and may state `step` and
  `decimals`), with a numeric default inside them; one whose range follows the image - a crop cannot be wider than
  the picture - states the end it has, or neither, and says what bounds it in `range`. A combo or radio needs
  `options` that hold its default. Each control is drawn as the widget it is, at its default, with its facets beside
  it, and gets the anchor `ctl-<name>`, which other pages link. The facets take `code`,
  `**bold**` and key caps written as in prose (`++ctrl+shift+k++`), and no other Markdown; a message of the
  application that holds asterisks is quoted as a code span. A parameter table of ten columns cannot be read on a page; a row per control can,
  and it holds the numbers rule R14 compares with the window.
- **A `readout` is what the window shows and takes no input:** a count beside a control, a status line, a plot. It
  sits in the block where the window shows it, with what it opens with as its `default`, so that a reader finds
  the number beside the control it belongs to. It is no control: the inventory does not have it and rule R14 does
  not look for it. Without it a window's clipping counts and histograms had no place but the prose, where nobody
  looking for "Clipped" finds them. A readout is named by the caption the window gives it, or by its first words
  when it has none. Two lines the window shows together are one readout named for both when the page says the same
  of each, and two when it does not; two readouts of one name state an `object` each.
- **A control is called by its label,** the name the window gives it. `object` names it in the inventory of the
  window's controls when the label cannot: the window has several controls of that label, or gives the control no
  caption at all ([The windows' controls](#the-windows-controls)). It draws nothing. A name is listed once in a
  block, unless `object` tells the window's several controls of one label apart.
- **`figure`** is a picture with `image` (a path relative to the page) and `alt`, both required, and an optional
  `caption`; an older page's has `pins` too: `{n, x, y}`, numbered from 1 to match the page's steps and placed in
  percent of the picture's width and height. With `images:` - two entries of `image`, `alt` and `label` - it is a before-and-after pair,
  side by side. The picture must exist; the block writes its size, so the page does not jump while it loads, and its
  own lightbox link, so the lightbox plugin does not wrap the image and shift the pins. A quoted value keeps a comma
  or a colon in a flow mapping: write a pair's entries as block mappings when their `alt` has one.

````markdown
```figure
image: ../../assets/images/processes/stretching/histogram-transformation.webp
alt: The Histogram Transformation window with the source and predicted histograms and the real-time preview.
caption: The source histogram below, the predicted result above, the preview on the right.
pins:
  - {n: 2, x: 91.0, y: 27.5}
```
````

The fixture guide under `docs/user-guide/hooks/fixtures/components/` uses every component, block and kind:

```bash
mkdocs build -f docs/user-guide/hooks/fixtures/components/mkdocs.yml -d <a folder outside the repository> --strict
```

It reads the guide's theme and hooks in place. It loads neither MathJax nor Mermaid, which are checked on the guide's
own pages.

### Pages drawn from data

- **"At a glance"**, on an older process page, is drawn from its front matter: its menu paths, the image it takes and leaves, what
  becomes of the target, its preview, sequences, masks and tools, then `glance`'s `enabled`, `inputs`, `outputs`
  and `state`.
- **The catalog** ("All processes") has no body: its page is its front matter and its H1. It lists the processes of each
  nav group beside it, in nav order, each with its nav label and the first sentence of its page. A link to a group is its name in
  lower case with dashes: `processes/index.md#noise-reduction`.
- **The home page** has no body either. It is the search box and what its front matter lists:

  ```yaml
  starts:                        # where a new reader starts
    - {title: Install, text: Windows and Linux, page: getting-started/installation.md}
  wants:                         # "I want to...", in the reader's words, with the pages that do it
    - {want: Remove the stars, pages: [processes/star-operations/starnet.md]}
    - {want: See a dark image, pages: [{label: Autostretch, page: "interface/image-viewer.md#see-a-linear-image"}]}
  more:                          # the rest
    - processes/index.md
    - {label: Walkthroughs, page: workflows/broadband-imaging.md}
  ```

  A page is named by its path under the docs folder, as the nav names it, with the `#heading` it opens at when that is
  not its top. A link says the page's nav label, or its own `label`. A page or a heading the guide does not have fails
  the strict build. The title is the page's H1.
- **The search** holds no text of a page drawn from data, which shows none.
- **A release's version and files.** A page writes `<version>` where a release has its number: in the address of a file
  of the release (`https://github.com/<owner>/<repository>/releases/download/v<version>/AfterNightSetup_<version>.exe`),
  in the file's name, and in the sentence `Version <version>.`. A release's guide has the number in each; a
  development build links the latest release instead, leaves the sentence out and keeps `<version>` in the names
  (`guide_model.state_release`). A test holds the names on the Installation page to the ones the packagers write.
- **Diagrams follow the theme.** `mermaid-init.js` gives Mermaid the theme's tokens as its colors and draws each
  diagram again, from the source it kept, when the toggle dispatches `an-themechange`.
- **Code is dark in both themes**, like the application's console, so the highlighter has one set of colors.

## Offline site, packaging and publication

The installers bundle the built site, and it works opened from disk without a network:

- Every script, style, font, image and data file the site uses is inside it. The theme's own are under
  `theme/assets/guide/`, which MkDocs copies to the site's `assets/guide/`, apart from the docs' `assets/images` and
  `assets/javascripts`; MathJax and Mermaid are vendored under `assets/javascripts/` and listed in
  `extra.guide_runtimes`. Do not add a CDN script, a remote font or a network fallback: rule R1 of
  `check_user_guide.py` refuses a reference that leaves the site, and the render tool a request that does.
- **A page loads a runtime only when it uses it.** MathJax and Mermaid are 1.3 MB to download and 4.5 MB to compile
  between them, Mermaid three quarters of it; few pages have a diagram and many have no equation, and loaded with
  every page the two were most of what a first visit downloaded. `extra.guide_runtimes` of `mkdocs.yml` names each
  runtime by the class of the elements it draws (`arithmatex`, `an-mermaid`) with its scripts in the order they load,
  the hooks note which of those classes a page's content has, and `base.html` writes the scripts of those runtimes
  after the theme's own. A page drawn from data - the home page, the catalog - shows no body and loads none. A
  runtime added later is one more entry there, never an `extra_javascript` line: `extra_javascript` stays empty,
  which a test of the hooks holds, and a runtime that names a script the docs do not have fails the strict build.
- **The logo is small.** Every page loads it and the header draws it 30 px wide, so it is the 128 px icon; the strict
  build refuses a logo wider than that.
- Nothing the site does needs a server. A page opened from disk can neither `fetch()` a file nor start a worker nor
  load a module script, so data reaches a page as a plain script - the search index is one - and the theme's scripts
  are plain scripts. `localStorage` is read and written inside `try`: a browser may keep none for a local file, and
  the theme then follows the system's color scheme.
- `use_directory_urls: false` makes every link name its `.html` file, since a folder opened from disk has no index.
  The page-relative paths of the `figure` blocks depend on it too.
- `404.html` is the one page that does not work from disk: MkDocs writes its references from the site's root, for the
  web server that shows it at any address. R1 resolves them from the root, and the render tool serves the page over
  the loopback address when it is named.
- The pages write their equations as LaTeX, which is easier to write and to review than MathML by hand, and
  MathJax typesets them. Its fonts and font data are vendored with it, under `assets/javascripts/mathjax/fonts/`, and
  `assets/javascripts/mathjax/mathjax-config.js`, listed before MathJax among its runtime's scripts, points it at
  them. MathJax otherwise fetches
  them from jsDelivr, and an equation opened offline renders with wrong glyphs. The configuration also turns semantic
  enrichment off, because its speech worker is made from a `blob:` URL that a page opened from disk may not load;
  assistive MathML gives screen readers each equation instead. The fonts are updated with MathJax, to the font
  package version its release names, as their `MEDIA_PROVENANCE.md` row says.
- A `mermaid` fence renders through the project's local initializer: `mkdocs.yml` gives the fence the `an-mermaid`
  class, and `mermaid-init.js` draws it with the vendored runtime.
- `.github/workflows/docs.yml` builds the site strictly from the lock, runs the hooks' tests and the check's, holds the
  pages and the built site with `check_user_guide.py --site`, and uploads the site as the
  `afternight-documentation-html` artifact. Called by a release it builds with `AFTERNIGHT_GUIDE_VERSION` set to the
  release's version. It runs on pull requests that touch the guide, this document, `README.md`,
  `AGENTS.md`, the documentation, release and platform workflows, the installers, or the application's menus and help
  entry point.
- `.github/workflows/release.yml` calls the documentation workflow once per release, which then uploads the site to
  the release as a ZIP, and the platform jobs (`.github/workflows/build-windows.yml`,
  `.github/workflows/build-linux.yml`) download the artifact before packaging. Release packaging requires it: Inno
  Setup takes `/DREQUIRE_DOCS` and `installer/linux_packager.sh` takes `REQUIRE_DOCS_SITE=1`. A local or manual
  installer build bundles `docs/user-guide/site/` only when it exists. The Windows installer places the site in
  `{app}\docs` with a Start menu entry; the AppImage places it in `usr/share/doc/AfterNight/`.
- GitHub Pages carries the latest release's guide, so that the online fallback below describes the build people have
  installed. The release workflow publishes the guide it built once the release is published (`deploy-guide`; a
  pre-release leaves Pages alone). A dispatch of the documentation workflow with `deploy_pages: true` publishes
  the guide the latest release attached (`AfterNight-Documentation-v<version>.zip`), as that release built it; the
  workflow never checks out or runs another ref's code, which code scanning holds against a default-branch run. A
  correction to the guide goes up without a release: a dispatch of `Publish User Guide`
  (`.github/workflows/docs-publish.yml`) from `main` builds and checks the guide at `main`'s head through the
  documentation workflow and publishes that build. Its footer and home page state the latest published release's
  version, or the one the dispatch names in `guide_version`, so keep what it publishes true of that release. A
  push to `main` builds the guide and does not publish it.
- **Help > User Guide** (`DialogOrchestrationCoordinator::openHelp`) opens the bundled site first and falls back to
  the published guide, whose address is `kAfterNightUserGuideOnlineUrl` in
  `src/AfterNightControls/app/DialogOrchestrationCoordinator.h`. `AFTERNIGHT_DISABLE_ONLINE_USER_GUIDE=1` turns the
  fallback off for offline smoke tests; the application then says that the offline guide could not be opened.
  From a process window it opens that process's page ([Help from a process window](#help-from-a-process-window)).
- The guide is English only (`docs_dir: docs/en`). Adding a language moves `docs_dir` to `docs/` with one directory
  per language and pins the `mkdocs-static-i18n` plugin in `requirements.in`; an untranslated page falls back to
  English only once that migration is in place.

### Help from a process window

F1 in a process window opens the guide at that process's page, from the bundled site first and from the published
guide otherwise, as the home page opens.

- **The table.** `src/AfterNightProcesses/app/ProcessRegistryBuiltins.cpp` holds the help table, `kHelpPages`: a row
  per registered action, from its object name to the page as the built guide names it
  (`processes/stretching/histogram-transformation.html`). The channel extractions and the format and sequence
  conversions open no window and have no row: they share `kNonInteractiveHelpPage`. A descriptor carries its page as
  `helpPath`; an extension's process has none, and Help opens the home page from its window.
- **Why a table in the application.** The published guide and the bundled one name a page by the same path, because
  `use_directory_urls: false` holds for both, so one relative path serves both. The application cannot ask the guide
  which page describes a window, since the guide may not be installed, so it states the path itself, and the check
  holds the statement to the guide.
- **The window.** The launcher states the descriptor's page on the window a launch shows
  (`TopLevelProcessBaseControl::setHelpPath`). An entry point makes and shows its own window and hands nothing back,
  so the window is the process window shown after the launch that was not shown before it.
  `DialogOrchestrationCoordinator::openHelp` walks up from the widget with the keyboard focus to the nearest process
  window that states a page (`an::ui::helpPathFor`). A process shown as a task is inside the main window, which
  states the page of the task it shows while that task's page is current, so Help asked from the task's header, its
  canvas or the window itself opens the process's page too (`TaskHelp.*` in `Test_ShellObservatory`). A path that is
  not a page inside the guide - one that climbs out
  of it, an absolute one, an address - is not followed, and the home page opens (`an::ui::userGuidePage`).
- **One F1.** A process window is a window of its own, and a shortcut of the main window's context is not heard
  there, so **Help > User Guide** has the application's shortcut context. Qt runs neither command when two shortcuts
  on one key are both active, so no window binds F1 to a command of its own: Image Integration's list of keys is on
  Shift+F1, and `Test_ProcessesShared` opens every process window and refuses an action or a shortcut on F1.
- **Moving or renaming a page** changes its row in the same change. Rule R15 of `check_user_guide.py` reads the
  table from the source: every path is a page the guide has, every row is of a registered action, every registered
  action has a row or is a non-interactive operation, and the page a row names is one whose `menu` reaches the
  action. `ProcessRegistry.InventoryMatchesTheRecord` in `Test_ShellObservatory` holds the page each descriptor the
  application registers states to the record of the processes (`ProcessInventory.txt`), and `Test_ProcessesShared`
  that every window a launch shows carries its descriptor's page. A process page moved to another group goes with its
  pictures, to the new group's folder under `assets/images/processes/`, their rows of `MEDIA_PROVENANCE.md`, to the
  new group's heading, and their recipes, to the new group's file under `captures/`; its nav entry moves and every
  link to it is changed.
- **A page that goes or moves leaves its address behind.** A line in `data/redirects.yml` says which page took its place,
  and `hooks/guide_redirects.py` writes a small page at the old address that leads there, so a link from outside the
  guide and a reader's bookmark still work. A line that leads to no page or no section fails the strict build.

## Sources of truth

A page states what the product does, and each statement is read from the product, in this order:

1. **Reachability and labels:** `src/AfterNightProcesses/app/ProcessRegistryBuiltins.cpp` with the table of channel and
   conversion commands it registers (`src/AfterNightProcesses/processes/ChannelActions.cpp`),
   `src/AfterNightShellCore/actions/MenuTree.cpp`, `ActionCatalogue.cpp` and `ProcessMenuModel.cpp` (the favorite,
   recent and extensions' processes the process menus list), the Observatory shell's own actions
   (`src/AfterNightShellObservatory/ShellActions.cpp`), the action-state code and the registration of dialogs and
   pages - for Settings, `DialogOrchestrationCoordinator::openSettingsAt`.
2. **Control behavior:** the process or control implementation, its UI builder, its parameter structs, settings keys
   and defaults, persistence code and UI tests.
3. **Algorithm behavior:** the engine's headers and implementations under `src/AfterNightEngine/`, the adapters of
   external runtimes, characterization and numerical tests, the guides in `docs/dev/guides/`, and the
   provenance notes.
4. **Workflow behavior:** the Image Integration model, workflow, stages and reporting, the sequence
   implementations, the file manager and export code, and the integration tests.
5. **Recommendations:** repeatable tests and maintainer-reviewed domain guidance. A recommendation is labeled as
   guidance, never presented as implementation fact.

Existing guide prose and old plans help find what to read; they are not sources. The guide documents reachable
behavior only: a control, page or option that exists in source but that the product does not register or reach is
not described as available, and the discrepancy is recorded as a finding.

**A page explains; it does not prove.** What shows a sentence to be true - source files and tests, review dates
and revisions, the data a run used, hashes - belongs to the repository and to the pull request, not to the page. A
record of that kind is pinned to the revision it was read at and is stale with the next commit, and a reader
processing an image has no use for it. So a page carries no evidence section, no evidence column in a table and no
comment for its authors, and a rule of the product is stated as the rule, without the file it was read in. The
pull request that writes or rewrites a page lists, for each page, the sources read and the windows observed: that
list is the record the page does not carry.

What a page owes to others is the exception, and it stays on the page: the credits of
[Naming other programs](#naming-other-programs).

### The windows' controls

What a process window holds is not read from its UI builder by eye. `docs/user-guide/data/ui/` has one file per
process window, named by the id the process is registered under (`tone_brightness.actionGamma_Correction.json`),
and each file lists the controls the window opens with, in the order a person meets them:

```json
{"label": "Gamma", "kind": "spinbox", "object": "gammaValue", "group": "", "visible": true, "default": "1.00",
 "min": 0.01, "max": 9.9, "step": 0.03, "decimals": 2, "slider": true}
```

- **A test of the application writes the files, and fails when a window no longer matches its file.**
  `ProcessUiInventoryTest` in `Test_ProcessesShared` opens every process window the registry registers, under the
  C locale, walks its widgets in layout order with tabs in tab order, and compares what it finds with the record. A
  window that gains, loses or changes a control fails the suite, naming the window and the first difference, until
  the record is written again - so the page and the picture of that window are looked at in the same change. To
  write the records, run the suite with `AFTERNIGHT_WRITE_UI_INVENTORY` naming the folder:

  ```cmd
  set AFTERNIGHT_WRITE_UI_INVENTORY=<repository>\docs\user-guide\data\ui
  bin\clang-cl\release\Test_ProcessesShared.exe --gtest_filter=ProcessUiInventoryTest.*
  ```

  The files are generated and never edited by hand. They record no geometry and no font, so Windows and Linux
  write the same files.
- **Why a test and not a reader of the sources.** Ten UI builders declare their labels without `translate()`, Image
  Integration sets labels in its `.cpp` files, and no reader of sources sees a default, a range or a combo's choices
  the way the window ends up showing them. The window is the fact; the test reads the window.
- **A record** states the control's `label`, its `kind` (the kinds of a `controls` block), its `object` name, the
  `group` it sits under (the titles of its tab, card, section and group box, outermost first, joined by ` > `),
  whether it is `visible` when the window opens, and its `default`: the text it shows. A spin box adds `min`, `max`,
  `step`, `decimals` and its `suffix`; a combo or a set of radio buttons adds `options`. `"slider": true` says a
  slider moves the spin box: the two are one control. A check box, a checkable button and a checkable group open
  `On` or `Off`.
- **A label is what a person would call the control by:** the text it shows itself; else the caption the window
  puts beside it - its buddy label, its form row's label, the nearest label to its left in its grid row or before it
  in its row, the check box that switches it on, or the short label right above it; else the title of its group,
  when it is the group's one control without a caption; else the first line of its tooltip; else its object name.
  A button without a text is an icon, and its tooltip names it before a caption does. A window whose control has
  none of these fails the test: give the control a tooltip.
- **`varies`** names what the window does not fix, and the record then leaves that value out. The test opens every
  window twice, on two images of different names, sizes and samples, and what the two openings disagree on follows
  the image: the size a geometry tool starts from, the open images a combo lists. The number of threads a window
  offers follows the machine and is recorded the same way.
- **`shared`** marks what every window has, which a process page leaves out: `rt-preview` is the histogram toolbar
  of a real-time preview, which the Tasks page describes once; `process-window` is a window's own Apply,
  Reset and Close. The image view inside a window - the preview and its toolbar - is the image viewer and is not
  recorded: it is the same in every window, and how much of its toolbar shows depends on the window's width.
- **What the inventory does not have:** a dialog one of the window's buttons opens, a window that is no registered
  process, such as Plate Solve, and a part the window draws itself - a histogram with its handles, a curve with
  its points. A page names those in its steps, or in a row of its settings whose text opens with "Shows", which rule R14
  does not look for in the window.

**Rule R14 holds a process page to its windows** ([Checks](#checks)). The page's windows are the ones
its `menu` reaches that no other page names more exactly, so the Non-Interactive Processes page, which names whole
submenus, is not held to the windows that have pages of their own.

- Every control of the inventory is named by the page: in the first column of a table of settings, under its label
  without the colon, or in bold anywhere in the text; or the page's `controls_ignore` names it with a reason; or it is
  `shared`, or one of the `every_process` labels of `limits.yml`. A command of a menu button is named with its button.
- Every name in the first column is a control of the window, unless its row's text opens with "Shows". A row may name
  several, with commas between them. Under a `###` heading that is the title of a tab or a group, a name is that
  tab's.
- A bold name in the second column is a control, a choice or a tab of the window, unless it is a menu path or a link.
  "Default **0.50**", "On by default" and "Off by default" are what the window opens with. The other numbers of the
  inventory are not on the page: the window shows them.
- An older page is held through its `controls` blocks: every control in one, and its `kind`, `default`, numbers and
  `options` the window's. A block is of the page's window when it states no `window` or the window's title, and of one
  tab or group of it when `window` is that tab's or group's title. Where the window has a label more than once, each
  entry states its `object`.

The Settings window is no process and has no inventory. The names on its page are held to the texts of its sources,
`src/AfterNightControls/controls/settings/`.

**A new page's settings start from the inventory.** The names are copied from the window's file, in the window's order;
the writer adds what each one does.

### The main window's own controls

The main window has controls that belong to no process: the rail's places, the top bar's buttons, the layout icons,
the floating toolbar of an image view, the history strip, the readout's cards, the status line and the chrome of a
task's page. `docs/user-guide/data/ui/shell/` records them, a file a part (`shell.rail.json`), in the same form as a
process window's record: each part's `window` is the title an interface page's block names it by - `Rail`, `Top bar`,
`Layout icons`, `Floating toolbar`, `History strip`, `Readout`, `Status line`, `Task page` - and its controls are in the
order a person meets them, each under the name assistive technology gives it.

- **A test of the application writes the files, and fails when a part no longer matches its file.**
  `ShellUiInventory.MatchesTheRecord` in `Test_ShellObservatory` starts the window, opens an image and a task as a
  person does and walks each part. To write the records, run it with `AFTERNIGHT_WRITE_SHELL_INVENTORY` naming the
  folder:

  ```cmd
  set AFTERNIGHT_WRITE_SHELL_INVENTORY=<repository>\docs\user-guide\data\ui\shell
  bin\clang-cl\release\Test_ShellObservatory.exe --gtest_filter=ShellUiInventory.*
  ```

- **What it leaves out** follows what a person opened, not the part: the steps of the history strip, a task's item in
  the rail, a slot of the floating toolbar that the view shown has not filled. What only follows the image - the
  channel a view shows, the images the status line lists - is recorded as varying.
- **Rule R14 holds the older interface pages to it.** A `controls` block of an interface page whose `window` is a part's
  title, or the title of a group in one (a readout card, "Task header"), is held to that part as a process page's block
  is to its window. Every part is named by one interface page's block, and every control of it is listed there, or in
  another interface page's block of it, or named in the page's `controls_ignore` with the reason.
- **The menu bar is recorded beside the parts**, in `shell.menu-bar.json`, which the same case writes and holds: every
  menu from the bar down, one a line, its path as a page's `menu` names it (`View > Density`) and its entries - its
  actions and its submenus - by their texts as the menu shows them, mnemonics and shortcuts left out. It is the menu
  tree and what the window adds to it as it is built: its own actions in the View, Window, File and Process menus,
  which `MenuTree.cpp` does not hold. A menu whose entries follow what a person did - Open Recent, Favorite Processes,
  Recent Processes - is recorded as varying, with no entries, and what an installed extension adds is left out. It is
  no part, and no `controls` block names it: rule R4 accepts a page's `menu` path when the menu tree or this record has
  it ([Page metadata](#page-metadata)), so a page about an entry only the window adds states its path, and a change to
  the window's menus fails the case until the record is written again.

## Verifying in the application

Source and focused tests come first; the running application is for what they cannot show.

1. Read the controls of a process window - their labels, kinds, defaults, ranges and choices - from its inventory
   ([The windows' controls](#the-windows-controls)), and static dependencies, validation, persistence and algorithm
   behavior from source and focused tests, before launching AfterNight.
2. Write a short list of what source and tests leave open: visibility on a platform or build, dynamic enablement,
   state filled in at run time, layout, clipping and responsiveness, or an interaction the page must show.
3. Launch the application only when that list is not empty, or to take a picture. Work through the list in one
   session where feasible, with an isolated profile and output location (`AFTERNIGHT_TEST_STORAGE_ROOT`), and reach
   each state by the most deterministic route: a menu action, a shortcut, a known starting state or a focused test
   harness. Do not explore dialogs to enumerate controls or copy labels that source already gives.
4. After two failed automated attempts to reach the same state, stop retrying. Use a deterministic alternative
   route or a short manual inspection, and state nothing the inspection did not show.

Opening a dialog does not show persistence, algorithm execution, output quality or the readiness of an external
tool. A statement about an external tool's contract, a supported version, a standard or a license is read from that
tool's or standard's own documentation, which the page then credits. The pull request says which windows were
observed, as it says which sources were read.

## Media

- **Format and size.** A picture is a WebP file at quality 90, or a PNG when that is smaller; a JPEG is accepted.
  Its longest side is at most 1,600 px of the file and it weighs at most 400 KB (`images` in `limits.yml`; rule R11).
  A lossless PNG of a window with a sky image in it weighs from 400 KB to over 1 MB, and the same picture as WebP at
  quality 90 between 130 and 280 KB.
- **Density.** A window is captured at 150 % and its file states the density it was kept at (144 dots per inch, less
  when it was scaled down to the longest side). A page lays a picture out at the density it states, so the window's
  text stands as large on the page as on its own screen and a high-density screen draws every pixel; a picture is
  never laid out larger than its file. Image data - a pair, a crop of a view - is captured at 100 %.
- **Names.** A process page's window is `assets/images/processes/<group>/<page>.webp`; another page's is
  `assets/images/<section>/<page>.webp`; a second picture of a page is `<page>-<what>.webp`.
- **The window.** The application runs as a new profile starts it - the dark theme, the default preset, the Compact
  density - drawn at 150 %, in the `en_US` locale, with an isolated profile (`AFTERNIGHT_TEST_STORAGE_ROOT`), its main
  window 1440 x 900 at 100 %, the mouse outside it. A process opens as a task: a process page's picture is the task's
  **column** - the readout of the preview, the controls, the footer - at its own width, in a window 980 px tall so that
  it shows as much of itself as it can, with the real-time preview on; a full page (the integration processes) shows
  the task whole. The rail and the top bar are in a picture only on a page about them; an interface page shows the
  whole window, taken 1280 x 900, or the part it is about, and a dialog is its own window.
- **Wide pictures.** A picture wider than a figure stands among the text (760 px) is a wide figure: it takes the width
  of the page's text, and a tutorial shows it above its steps rather than beside them. A window's picture is wide; a
  column never is.
- **The task at work.** A process page's opening picture shows the task as the page's steps leave it, not as it opens:
  a stretch at its defaults shows a black preview and a histogram that is one spike, which tells a reader nothing of
  what the process is for. The capture script sets the values (`-Set`). The picture is cut to what the steps and the
  settings name: a column's preview and its empty foot say nothing on the page.
- **The tools.** `build/scripts/tools/capture_guide_screenshots.ps1` takes the picture that way from a deployed
  build, and `build/scripts/tools/optimize_guide_image.py` makes the capture fit the limits and prints its
  provenance row; [docs/user-guide/SCREENSHOTS.md](../user-guide/SCREENSHOTS.md) is the recipe. The capture script
  is committed because the harness that took the README's pictures lived in a scratch folder and was lost. Pillow,
  which the second script needs, is pinned in `docs/user-guide/requirements-capture.txt`.
- **The recipes.** Every picture is a recipe in `docs/user-guide/captures/`, written with the page that shows it: its
  page, the roles of the data it opens, what it shows and the script's options. The script runs the recipes of a group
  of pages, or of the whole guide, into the docs folder, so that the guide's pictures can be taken again when the
  window changes, and `-WhatIf` lists the pictures they make.
- **The data** is the maintainer's own, or data the project may publish: a linear color master for the color, noise,
  stretch and finishing pages; a stretched copy of it for the finishing pages; the frame sets the workflows name
  for calibration, registration and stacking; a synthetic frame for a tool that needs no sky.
- **Before and after.** For a process judged by its result, the same region before and after Apply, under the same
  display mode. A process that changes the tone of the whole picture - a stretch, a curve - shows the whole frame; one
  whose effect is in the detail - noise, sharpening, stars - shows a crop at 100 %. The capture script takes both
  from the image's view in one run (`-Apply`), the upper two thirds of it, clear of its floating toolbar, so the two
  are the same place at the same zoom.
- **A process that works on a stretched image** is captured on the linear master after a stretch, which the capture
  script applies first (`-Prepare`): the guide's data stays one file.
- **Provenance.** `docs/user-guide/MEDIA_PROVENANCE.md` has a row for every committed picture, by
  its path under the docs folder: its creator or source, its license or permission, its date, its SHA-256, how to
  update it and the data it shows. A captured window's row is the one the optimizing script prints - the picture,
  what it shows, the data in it, the day and the application commit it was captured from, and its SHA-256 - under
  the heading of its pages' group in "Captured windows", so that two groups of pages never edit the same lines.
  The file records the vendored runtimes and fonts too, with their licenses, and a retained inline diagram by the
  SHA-256 of its source with LF line endings: the complete Mermaid fence and its trailing newline. A picture is
  committed with its row, in the same change.
- **A page shows only a picture that exists,** in a `figure` block, with an alternative text written for a reader who
  cannot see it. A picture not yet taken states `owed: true` on its block, which keeps its alternative text for it: the page draws a frame that says the picture is to come and holds its description,
  `check_user_guide.py` counts it (`--owed` lists every one), and `--no-owed` refuses it, for a build that must
  show every picture. The block drops `owed` in the change that commits the picture. DeepSNR's page shows no pair on
  purpose: the program's license limits what its outputs may be used for.
- **Recapture with the window.** A change that alters a window, a task or a part of the main window recaptures its
  picture, from its recipe, in the same change.
- **What may be committed.** Captures and processed examples made by the maintainer from data the project may
  publish. No third-party astrophotography images, catalog screenshots, captures of other applications or
  downloaded media unless redistribution in the repository and the installers is explicitly allowed; unknown
  permission keeps an image out. A capture never shows credentials, tokens, license secrets, private repositories
  or endpoints, device serials or unrelated personal data.
- **Diagrams.** Prefer a Mermaid diagram for a pipeline, a data flow, an algorithm or a decision. The render tool
  fails a page whose diagram does not render ([Checks](#checks)).
- Media is committed as ordinary files. Git LFS is not used; adopting it is a separate change to `.gitattributes`,
  CI and contributor setup together.

## Naming other programs

A page names another astrophotography program only to credit derived work or to state compatibility with a file
format or a behavior the product reproduces; it never compares AfterNight with one. The sentence that names the
program says why it is named - "derived from", "ported from", "reads the files it writes".

**Credits stay on the page.** The page of a derived process - one that states `derived: true`
([Page metadata](#page-metadata)) - names the upstream work, its authors and its license in a last line that opens with
`Credits:`, as "Credit for derived code" in `AGENTS.md` requires; rule R6 of `check_user_guide.py` refuses such a page
without one. A page whose process draws on many works names them, and leads to **About > About AfterNight** for their
authors and licenses, where the application credits every one. An older page has a `## Credits` section instead. A page
with nothing to credit has no such line.

## Scope of a change

- Do not change application or engine behavior to make a page true. A discrepancy between source and documentation
  is recorded as a finding, and a product fix is its own change.
- Do not invent controls, defaults, algorithms, citations, screenshots, example results, validation output or reviewer
  approval.
- Use primary sources for external algorithms and standards, and keep verified implementation behavior apart from
  general recommendations.
- The pages a change sets out to write are its deliverables. Navigation, front matter, the glossary, the media
  provenance and reciprocal links are synchronized as far as the change requires, without pulling another page
  into a rewrite; a deficit outside the change is recorded as an issue.

## Definition of done

A page is done when:

1. **It can be followed.** Somebody did its steps with the window open, and saw what the page says.
2. **It is short.** It has the parts [USER_GUIDE_STYLE.md](USER_GUIDE_STYLE.md) names and no others, within its budget.
3. **It is found.** The page is in the nav where the application has it, and the search finds it by the plain words for
   what it does.
4. **It is true.** Every statement was read in the product's source or seen in the window
   ([Sources of truth](#sources-of-truth)), and the pull request lists, for the page, the sources read and the windows
   observed. The page itself carries no record of how it was written.
5. **It passes.** `check_user_guide.py` reports no error and no warning on the page; the strict build passes; and the
   page was rendered from disk with the network blocked, in Chromium and Firefox, at 1440, 1024 and 390 px, in both
   themes ([Checks](#checks)).

A change that touches the guide without rewriting a page - a correction, a new setting's row, a recaptured picture
- is done when what it changed is accurate, navigation, front matter, links and the media provenance still agree, `git diff --check` passes, the diff holds nothing unrelated, and the checks below pass.

## Checks

Run from the repository root:

| Command | Checks |
| --- | --- |
| `python build/scripts/tools/build_user_guide.py` | The strict build from the lock. |
| `python build/scripts/tools/check_user_guide.py --site docs/user-guide/site`, with its test `python build/scripts/tools/check_user_guide_test.py` and the hooks' `python -m unittest discover -s docs/user-guide/hooks -p "*_test.py"`, all run with the toolchain's Python | Each page's front matter, nav entry, H1, menu paths, images and credits; its shape, budget, vocabulary, pictures and settings; the application's help table; what the built site references, and what its search finds. `docs.yml` runs all three after the strict build. |
| `python build/scripts/tools/check_user_guide.py --page <page>` | One page, with its count of words against its budget: the command to run while writing it. |
| `bin\clang-cl\release\Test_ProcessesShared.exe --gtest_filter=ProcessUiInventoryTest.*`, with `AFTERNIGHT_TEST_STORAGE_ROOT` set | That every process window still opens with the controls `data/ui/` records ([The windows' controls](#the-windows-controls)). It runs with the application's suites, on both platforms. |
| `python build/scripts/tools/optimize_guide_image_test.py` | The tool that prepares a picture. It needs Pillow and skips without it. |
| `python build/scripts/tools/check_user_guide.py --tokens <the website's assets/css/tokens.css>` | That the theme's tokens are still the website's (R16), where the website's sources are at hand; not in CI. |
| `node build/scripts/render_user_guide.cjs --offline` | What a reader sees in the copy the installers bundle; the script's header gives its setup, which keeps its Node packages and browsers outside the repository. |

`check_user_guide.py` reads the guide through `guide_model.py`, which needs PyYAML, so it runs with the documentation
toolchain's Python: `docs\user-guide\.venv\Scripts\python` on Windows and `docs/user-guide/.venv/bin/python` on
Linux, the environment the build helper makes. It prints each finding as `path:line: Rnn message`, then a count per
rule and what it read, and exits 1 on any error; a warning prints as `path:line: Rnn warning: message` and fails
nothing. `--page <page>` holds only the pages named, and ends with each one's count of words against its budget,
which rule R8 otherwise states only once a page is over; the parts that need the whole guide - nav entries, menu
coverage, the help table and unused images - then do not run.

- R2 holds each page's front matter to its schema.
- R3 holds every page to the nav and to exactly one H1, every nav entry to a page, and a process to the group and the
  name its `menu` gives it ([Page metadata](#page-metadata)).
- R4 holds the `menu` paths to the application's menus, and every registered action, and every other action of the
  Process menu, to some page's `menu` ([Page metadata](#page-metadata)).
- R5 holds every image a page shows to a file spelled in its own case, and warns about an image under
  `assets/images` that no page, `README.md`, logo or favicon shows.
- R6 holds every page that states `derived: true` to a `Credits:` line, an older one to a `## Credits` section that says
  something ([Naming other programs](#naming-other-programs)).
- R15 holds the application's help table to the guide: every page it names exists, every registered action opens
  one, and the page is one whose `menu` reaches the action ([Help from a process window](#help-from-a-process-window)).

R7 to R14 hold a page to [USER_GUIDE_STYLE.md](USER_GUIDE_STYLE.md) and to its windows. An older page is held to R9, to
R11 and to the `controls` blocks of R14:

- R7 holds a page to its shape: a sentence that says what it is for; on a process page the steps before the first
  section, then `## Settings` and `## Good to know` and no other; no empty section, no heading below `###`, no equation
  and, on every page, no box to check. The home page and the catalog have nothing below their H1.
- R8 holds the words a page shows, its tables and captions as well, to its budget in `data/limits.yml`.
- R9 refuses the words of `data/vocabulary.yml` in what the page says: its prose, the sentences of its front matter,
  the captions of its figures and, on an older page, the facets of its `controls` blocks. Fenced code, math and the addresses of links
  are not read. A code span is read only for the names of source - a file, a test, a scoped name - because a
  function in a code span may be what the reader types, and a source file's name is a citation however it is set.
  A label of the application that holds one of the words goes on the file's allow-list, with its page and the
  reason; an allowance its page does not use is a warning. An HTML comment is refused too: it is a note for the
  page's authors.
- R10 holds every picture to a `figure` block with an alternative text, and a process page to one picture of its window
  before its first section.
- R11 holds each picture a page shows to PNG, WebP or JPEG, to the size and weight of `limits.yml`, and to a row in
  `MEDIA_PROVENANCE.md`.
- R12 holds a process page to the keys the website reads, and to saying whether it is `derived`.
- R14 holds the names, choices and defaults a process page gives to the inventory of its windows, and every control of a
  window to its page ([The windows' controls](#the-windows-controls)); an entry of `controls_ignore` that excuses nothing
  is a warning. It holds the older interface pages to the record of the main window's own parts, and every part to some
  interface page ([The main window's own controls](#the-main-windows-own-controls)).

Rule R1 holds the built site: every relative reference in its pages and stylesheets names a file inside the
site, spelled in the file's own case, and nothing the site loads comes from the network; a link a reader follows may
lead anywhere. A folder does not count as a file, because a browser opened from disk lists a folder instead of
opening its `index.html`, and a root-relative reference is refused, because it breaks from disk. The exception is
`404.html`: a web server shows it at whatever address was missing, so MkDocs writes its references root-relative, and
they are resolved from the site's root. Rule R17 runs the searches of `data/searches.yml` on the same site
([Search](#search)); it needs Node.js, and says so when there is none.

`render_user_guide.cjs` opens every page of the built site from disk, in Chrome and Firefox, at 1440, 1024 and 390 px,
in both color schemes. It fails a load on a request that leaves the site, a console or page error, a local file that
does not load, a page wider than the window, an image or a font face that did not load, an equation MathJax did not
typeset, or a Mermaid diagram that did not render. `--offline` blocks the network: a connected machine hides what the
offline copy lacks, as it hid MathJax's fonts. Firefox is rendered as well as Chromium because Linux users often open
the installed copy in it, and its `file://` rules are stricter. `--a11y` adds axe-core's serious and critical
violations, `--search` times queries from the first focus of the search box, `--shots <dir>` writes a full-page PNG
per load and prints its width, so that overflow shows up as a wider image, and the JSON report records every load.
`404.html` is left out unless `--pages` names it, and is then served from the site's root by a web server on the
loopback address. `--help` lists the options.
