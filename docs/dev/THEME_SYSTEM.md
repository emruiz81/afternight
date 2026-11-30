# AfterNight Theme System

> **Audience:** AI coding agents and human contributors implementing or modifying UI controls.
>
> **Source of truth:** The files in `src/AfterNightControls/theme/` and `src/AfterNightControls/components/`.

---

## Table of Contents

1. [Architecture Overview](#architecture-overview)
2. [Design Tokens (`AnDesignTokens`)](#design-tokens-andesigntokens)
3. [Proxy Style (`AnProxyStyle`)](#proxy-style-anproxystyle)
4. [The dock decorations (`KddwProxyStyle`, the `AN_*` views)](#the-dock-decorations-kddwproxystyle-the-an_-views)
5. [Layout Utilities (`AnLayoutUtils`)](#layout-utilities-anlayoututils)
6. [Animation Utilities (`AnimationUtils`)](#animation-utilities-animationutils)
7. [Icon Management (`IconManager`)](#icon-management-iconmanager)
8. [Semantic Color Bridge (`UiStyleTokens`)](#semantic-color-bridge-uistyletokens)
9. [Reusable Components (`components/`)](#reusable-components-components)
10. [ABSOLUTE RULES — What Is Forbidden](#absolute-rules--what-is-forbidden)
11. [How to Style a New Widget or Control](#how-to-style-a-new-widget-or-control)
12. [Custom Widget with `paintEvent()` — Step by Step](#custom-widget-with-paintevent--step-by-step)
13. [Dynamic Properties for Variant Styling](#dynamic-properties-for-variant-styling)
14. [Theme Switching & Refresh Flow](#theme-switching--refresh-flow)
15. [Responsiveness & Resolution Policy](#responsiveness--resolution-policy)
16. [Spacing, Radius, and Typography Token Reference](#spacing-radius-and-typography-token-reference)
17. [Color Token Reference](#color-token-reference)
18. [Contrast Validation & Accessibility](#contrast-validation--accessibility)
19. [Checklist for New Controls](#checklist-for-new-controls)

---

## Architecture Overview

```
┌──────────────────────────────────────────────────────────┐
│                     Application Startup                   │
│  installAnProxyStyle()  →  QApplication::setStyle(proxy) │
│  installKddwProxyStyle(dockWindow)                       │
└───────────────┬──────────────────────────┬───────────────┘
                │                          │
    ┌───────────▼──────────┐   ┌───────────▼──────────────┐
    │    AnProxyStyle       │   │    KddwProxyStyle        │
    │  (all standard Qt     │   │  (KDDockWidgets-specific │
    │   widgets)            │   │   overrides)             │
    └───────────┬──────────┘   └───────────┬──────────────┘
                │                          │
    ┌───────────▼──────────────────────────▼──────────────┐
    │              AnDesignTokens (singleton)              │
    │  ColorTokens · SpacingTokens · RadiusTokens         │
    │  LayerTokens · MaterialTokens · TypographyTokens    │
    │  MetricTokens                                       │
    └─────────────────────────────────────────────────────┘
```

**Key principles:**

- **No QSS.** Ever. See [Absolute Rules](#absolute-rules--what-is-forbidden).
- Every visual aspect is controlled by either `AnProxyStyle` (C++ `QProxyStyle` overrides) or custom `paintEvent()` implementations.
- All colors, spacings, radii, fonts and control sizes are resolved through the `AnDesignTokens` singleton — never hardcoded.
- The system supports dark/light themes, multiple accent families, contrast profiles, surface tints and two densities — all switchable at runtime.

### File Map

| File | Purpose |
|---|---|
| `theme/AnDesignTokens.h/.cpp` | Token definitions, resolution pipeline, theme preference API |
| `theme/StyleProfile.h` | The style profile a shell names, `Observatory` (see [Profiles](#profiles)) |
| `theme/ObservatoryPalette.h/.cpp` | The Observatory profile's tables, derivations and contrast rules (see [The surface ladder](#the-surface-ladder)), its sizes (see [Density](#density)) and Night's tones and rules (see [Night](#night)) |
| `theme/NightImage.h/.cpp` | Night's form of a colour and of a picture: `nightColor`, `colorAsShown`, `nightImage` and its cache, `NightPicture` (see [Night](#night)) |
| `theme/NightImageWidgets.h` | Every widget that paints a picture, and how it shows it under Night |
| `widgets/NightPictureLabel.h/.cpp` | A label showing a picture in its Night form under Night |
| `controls/settings/ThemePresetTile.h/.cpp` | A colour preset's tile and a theme's on the Interface page (see [Presets](#presets)) |
| `controls/settings/ThemeSwatch.h/.cpp` | An accent's disc and a surface tint's square on the Interface page (see [Presets](#presets)) |
| `theme/AnProxyStyle.h/.cpp` | Global `QProxyStyle` for all standard Qt widgets (~1500 LOC): polish, the palette, the sizes and metrics, and the dispatch to the Observatory painters |
| `theme/AnProxyStyleObservatory.cpp` | The Observatory painters: how the proxy style draws every standard widget (see [The Observatory look](#the-observatory-look)) |
| `theme/Elevation.h/.cpp` | A raised part's shadow and edge line: the kept nine-patch images (see [Elevation](#elevation)) |
| `theme/KddwProxyStyle.h/.cpp` | The style of the dock tab strips, and the dock main window's palette |
| `theme/ObservatoryDock.h/.cpp` | The dock decorations' sizes, layout and painters (see [The dock decorations](#the-dock-decorations-kddwproxystyle-the-an_-views)) |
| `controls/KDDockWidgetsHelper.h/.cpp` | The dock decorations (`AN_TabBar`, `AN_Stack`, `AN_TitleBar`, `AN_Group`, `AN_FloatingWindow`, `AN_Separator`, `AN_DockButton`), the view factory, a tab's adornment |
| `controls/DockDropIndicators.h/.cpp` | The dock library's drop indicators and band (`AN_DropIndicators`, `AN_DropBand`) |
| `theme/AnimationUtils.h/.cpp` | Global animation toggle (accessibility) |
| `theme/PainterGuard.h` | `an::ui::PainterGuard`, the RAII `QPainter` save/restore guard |
| `theme/ComponentParts.h/.cpp` | The small parts' fixed sizes and what they paint the same way (see [Small parts](#small-parts)) |
| `components/AnLayoutUtils.h` | Layout spacing/margin normalization to design tokens |
| `app/UiStyleTokens.h/.cpp` | Palette-based semantic color bridge utilities |
| `app/IconManager.h/.cpp` | SVG icon loading with theme-aware colorization |
| `app/ThemeManager.h/.cpp` | Applies a theme change: preference, both proxy styles, icons, open windows |
| `src/AfterNightStylePlugin/` | The `afternight` Qt style plugin; creates an `AnProxyStyle`, initial variant from `AN_THEME` |

---

## Design Tokens (`AnDesignTokens`)

Design tokens are the single source of truth for all visual parameters in the application. They live in `namespace an::ui` and are accessed through free functions.

### Token Categories

#### ColorTokens
Organized into semantic groups accessible via helper methods:

| Group | Accessor | Members |
|---|---|---|
| **Background** | `colors.bg()` | `primary`, `surface`, `card`, `cardPrimary`, `cardSecondary`, `input`, `hover` |
| **Text** | `colors.text()` | `primary`, `secondary`, `tertiary`, `accent`, `onAccent` |
| **Border** | `colors.border()` | `primary`, `subtle`, `focus` |
| **Status** | `colors.status()` | `success`, `warning`, `error`, `info`, plus `*Soft` variants |
| **Accent** | `colors.accent()` | `primary`, `hover`, `pressed`, `disabled`, `pinned`, `surfaceTint`, `surfaceBorderTint` |
| **Effects** | `colors.effects()` | `shadowOverlay` |
| **Observatory roles** | members only | `bgCanvas`, `bgWell`, `bgSnack`, `textOnSnack`, `stateLayer`, `scrim`, `scrimSoft`, `edge`, `textOnImage`, `textOnImageSecondary`, `accentOnImage`, `textOnAccentImage`, `accentContainer`, `textOnAccentContainer`, `accentTrack`, `accentSoft`, `accentSofter`, `accentLine`, `channelRed`/`Green`/`Blue`/`Gray`, `plotRed`/`Green`/`Blue`/`Gray`, `plotGrid` |

The Observatory roles are the roles the Observatory profile's design added to AfterNight 1.1's: the view's background
around an image, the histogram's well, the selected row's fill, the channel selectors' dots, the histogram's curves,
and so on. The profile resolves each from its tables ([The surface ladder](#the-surface-ladder)).

#### SpacingTokens
```cpp
struct SpacingTokens {
    int xs = 4;   // Tight spacing (indicator margins, small gaps)
    int sm = 8;   // Default element spacing
    int md = 12;  // Layout margins
    int lg = 16;  // Section spacing, tab padding
    int xl = 24;  // Dialog margins, large separations
};
```

#### RadiusTokens
```cpp
struct RadiusTokens {
    int none = 0;   // Sharp corners (never used for interactive controls)
    int sm   = 4;   // Buttons, inputs, combo boxes, tabs, menus
    int md   = 8;   // Group boxes, cards
    int lg   = 12;  // Process shell cards
    int xl   = 14;  // Large overlay panels
};
```

These are the struct's defaults. Every token set - the resolution's base and every resolution - carries the profile's radii,
which its sizes step fills in: `sm` 6 (small parts: tooltips, palette rows), `md` 8 (controls), `lg` 12 (cards and
popups), `xl` 16 (sheets); a pill is half its height.

#### LayerTokens
The five steps of the surface ladder ([The surface ladder](#the-surface-ladder)), which the background colours are set
from:
```
surface0 → bgPrimary                 (the window's ground)
surface1 → bgSurface                 (a page, a panel)
surface2 → bgCard, bgCardPrimary     (a card)
surface3 → bgCardSecondary, bgInput  (a field, a raised part of a card)
surface4 → bgHover                   (a hovered part, a popup's rows)
```

#### MaterialTokens
Deterministic fallbacks for native backdrop effects (blur/acrylic/mica):
- `solidSurface` — opaque surface (toolbar, status bar)
- `micaSurface` — window/palette background
- `acrylicSurface` — translucent card background

#### TypographyTokens
```cpp
struct TypographyTokens {
    QFont heading1;   // body.pointSize + 4, Bold
    QFont heading2;   // body.pointSize + 2, DemiBold
    QFont heading3;   // body.pointSize + 1, DemiBold
    QFont body;       // System default (10pt)
    QFont caption;    // body.pointSize - 1 (min 8pt)
    QFont monospace;  // "Cascadia Mono", Monospace hint
};
```

These are the fonts the resolution's base is made with, from the platform's interface font. The sizes step then sizes
the type scale by the density ([Density](#density)) in every resolution.

#### MetricTokens
The sizes of the interface in logical pixels: what a control, a row and a bar are high, the font sizes, a panel's
padding and gaps, a scroll bar's thickness (`fontBody`, `fontSmall`, `fontCaption`, `control`, `controlSmall`,
`controlXSmall`, `controlLarge`, `rowTable`, `rowDense`, `rowKeyValue`, `rowSettings`, `rowPalette`, `barTop`, `strip`,
`statusLine`, `rail`, `pad`, `gap`, `sectionHeader`, `chip`, `tag`, `floatingToolbar`, `scrollBar`). They are the
density's column; the themes' sets of the default choices (`darkTokens()`, `lightTokens()`) carry the Compact one.
See [Density](#density).

### Token Resolution Pipeline

Tokens go through a multi-stage resolution before becoming active. The resolution of one combination is a pure function,
`resolveDesignTokens(const ThemeChoices&)`: its inputs are a struct - the theme, the contrast profile, the accent family,
the surface tint, the tint strength, the density, Night and whether the native backdrop is used - and it reads and writes
no global, so a test resolves any combination without touching the application's state. `refreshTokens()` builds the
choices in force for each theme, resolves both and publishes them. The stages are these:

```
Base Tokens (createBaseTokens: the type scale and the Compact density's sizes; no colour)
       │
       ▼
Resolve the colours (resolveObservatoryColors: the surface ladder, the accent family,
                     the surface tint and its strength, the contrast profile)
       │
       ▼
Resolve Material Tokens (native vs. fallback backdrop)
       │
       ▼
Resolve the sizes (resolveObservatorySizes: the density's metrics, the radii, the type scale)
       │
       ▼
Map to Night (mapToNight, while Night is on)
       │
       ▼
Validate Contrast Ratios (debug builds only: observatoryContrastFailures)
       │
       ▼
Publish Snapshot (lock-free atomic pointer swap)
```

The colour and size stages are the tables and derivations of `theme/ObservatoryPalette.cpp`
([The surface ladder](#the-surface-ladder), [Density](#density)); the validation runs the profile's own rules.

### Profiles

A **style profile** is the look the tokens resolve to, and a shell names the one it is drawn in. There is one,
`Observatory`: the user's choices - the theme, the contrast profile, the accent family, the surface tint and its
**tint strength** - resolved by its tables ([The surface ladder](#the-surface-ladder)), and its sizes by the density
([Density](#density)). `ThemeChoices` carries no profile: every resolution is the profile's. The profile stays a name
a shell states so that a later shell drawn in a look of its own can name a profile of its own (`theme/StyleProfile.h`).
The Observatory tokens are held by their own cases in `Test_ThemeSystem`: `ObservatoryLadder.*`,
`ObservatoryAccents.*`, `ObservatoryStatus.*` and `ObservatoryValidation.*` (`ObservatoryTokensTest.cpp`),
`Presets.*`, `Night.*`, and `Density.*`, `ObservatoryRadius.*` and `Typography.*` (`DensityTest.cpp`).

- **The shell names the profile.** `ShellDescriptor::styleProfile` (`core/IShell.h`) says which profile a shell is drawn
  in; the application puts it in force with `setStyleProfile()` from the style step of `startApplication`, after the
  settings stores open and before the first widget exists. No environment variable starts a shell under another
  profile (`ShellSelection.NoVariableStartsTheShellUnderAnotherProfile`).
- **A profile is fixed once a widget exists.** A widget is sized and painted under one profile for its life. One
  profile exists, in force from the start, so `setStyleProfile()` has none to refuse and returns true; a profile that
  sized or painted apart from it would be refused once a widget exists. `styleProfile()` answers the profile in force,
  `Observatory`.
- **A suite that needs only token values** calls `resolveDesignTokens()` with the choices it means and reads no global.
- **The tint strength** - `ThemeTintStrength {Off, Subtle, Balanced, Strong}`, `setThemeTintStrength()`, stored as
  `interface/themeTintStrength` (`off`, `subtle`, `balanced`, `strong`; default `balanced`) and read at start with the
  other theme choices - is an input of every resolution.

### The surface ladder

The Observatory profile builds its surfaces as a **ladder**: five neutral steps per theme and contrast profile, each with
its share of a softened tint. Everything below is data in `theme/ObservatoryPalette.cpp`; `mixColors(a, p, b)` is `p`
of `a` and the rest of `b` per channel in sRGB with premultiplied alpha, as CSS `color-mix(in srgb)` mixes them, each
component rounded to the nearest 8-bit value.

- **Neutrals and text.** Each theme and contrast profile has five neutral surfaces `n0`-`n4`, three text tones and the
  opacity of its line and outline (white in the dark theme, `#18181B` in the light one). OLED is the dark theme's: the
  light theme resolves it as Balanced. The Soft profile's secondary text is set by its third surface
  under the Strong tint, the most tinted that surface gets: it is the lightest tone (dark theme) or the darkest (light
  theme) that keeps 4.5 : 1 there.
- **The softened tint.** A tint's hue is first mixed with a lift grey (`#808086` dark, `#8A8A90` light), keeping a share
  of itself: all of it for Ocean, and in the dark theme 66 % for Mint, 78 % for Amethyst, 44 % for Rose and 40 % for
  Amber (78 % and 72 % for Rose and Amber in the light theme). A raw warm hue turns a dark neutral brown or maroon; pulled
  toward the grey first, it warms the graphite instead.
- **The strength's shares.** Off gives the tint no share, Subtle 5 % to surfaces and 8 % to lines, Balanced 8 % and 12 %
  (1.1's blend), Strong 12 % and 18 %. The Neutral tint is Off whatever the strength.
- **The ladder.** Surface `i` is `mixColors(tint, share x k_i, n_i)` with `k` = 1, 1.5, 2, 2.5, 2.5 in the dark theme
  (a tint shows less on dark) and 0.75, 1, 1.5, 1.75, 2 in the light one. Under OLED surfaces 0 and 1 take no tint:
  black stays black. The line and the outline take the line share; the well and the canvas the surface share; the
  transient message's fill two and a half times it.
- **The existing roles read the ladder**, so every widget repaints under the profile without an edit: `bgPrimary` is
  surface 0, `bgSurface` 1, `bgCard` and `bgCardPrimary` 2, `bgCardSecondary` and `bgInput` 3, `bgHover` 4;
  `borderSubtle` is the line and `borderPrimary` the outline; `borderFocus` is the accent's text tone;
  `cardSurfaceTint` and `cardSurfaceBorderTint` are the softened tint while the surfaces carry any of it.
- **Accents.** The five families keep their 300-800 steps. The dark theme fills with 400, hovers 300, presses 500 and
  writes accent text in 300, with `#0B1020` on the fill; the light theme uses 600, 700, 800 and 700 with white on the
  fill, a tone darker for Teal and Amber so white keeps 4.5 : 1. The container is the accent mixed into the third
  neutral, untinted (28 % dark, 18 % light), its text the accent's text tone at 45 % over the primary text, the track
  the accent at 30 % over the fourth neutral, and the soft forms the accent at 16 %, 8 % and 45 %. Mixed over the bare
  neutrals, the container and the track read the same whatever the tint, and the container's text keeps 4.5 : 1 under
  every tint and strength, which over the tinted steps it did not.
- **Status, channels, images.** The status colours, the pinned colour and the channels' dots are per theme; a curve is
  drawn in a well, dark in both themes, so the plot colours are the dark ones in both. What is laid over an image - the
  text, the accent's 300 step, the text on it - is the same in both themes: an image is judged against dark.
- **The rules.** `observatoryContrastFailures()` holds a resolved set to the profile's rules: primary and secondary text
  4.5 : 1 and tertiary 3 : 1 against surfaces 0 to 3; the text on the accent and on the container 4.5 : 1; text over
  an image 4.5 : 1 on the scrim over black and over white, and - the canvas and the well being dark in both themes -
  4.5 : 1 on the canvas (both of its tones) and on the well, which is what a page's canvas writes its message in and a
  plot draws its guide line and curve in; the outline 3 : 1 against surfaces 1 to 3 in High and 1.6 : 1 elsewhere, and
  a plot's grid (`plotGrid`, the dark theme's outline in both themes) 1.6 : 1 on the well; adjacent surfaces different
  (except OLED's black pair); status colours 3 : 1 against surfaces 1 and 2. `ObservatoryValidation.EveryCombinationMeetsTheContrastRules` enumerates every combination a user can choose; a
  combination that fails is a test failure. Where one fails, a table value moves, never the rule.

### Density

The interface is laid out at one of two **densities**: `ThemeDensity {Compact, Comfortable}`,
`setThemeDensity()`, stored as `interface/density` (`compact`, `comfortable`; default `compact`) and read at start with the
other theme choices. A density is a column of `MetricTokens` (`tokens().metrics`), in logical pixels:

| Metric | Compact | Comfortable |
|---|---|---|
| `fontBody`, `fontSmall`, `fontCaption` | 13, 12, 11 | 14, 13, 12 |
| `control`, `controlSmall`, `controlXSmall`, `controlLarge` | 32, 28, 24, 40 | 36, 32, 26, 44 |
| `rowTable`, `rowDense`, `rowKeyValue`, `rowSettings`, `rowPalette` | 30, 28, 24, 38, 30 | 36, 32, 28, 42, 34 |
| `barTop` | 44 | 48 |
| `strip` (a tab strip, the history strip, a task's header) | 34 | 40 |
| `statusLine` | 26 | 28 |
| `rail` | 44 | 44 |
| `pad`, `gap` | 12, 8 | 14, 10 |
| `sectionHeader` | 32 | 36 |
| `chip`, `tag` | 24, 20 | 26, 22 |
| `floatingToolbar` | 40 | 44 |
| `scrollBar` | 8 | 8 |

- **The proxy style answers sizes from them.** `AnProxyStyle` makes a push button, a field (a
  line edit with a frame), a combo box and a spin box `control` high, a button's text padded 14 at each side; a tool
  button and a push button with no text a `control` square; a tab `strip` high, or `controlSmall` in a tab bar with
  `anTabCompact` (a panel's tabs); a row of a table, a list or a tree, and a table's header, `rowTable` high (the
  vertical header's default section size included); a menu's item, and so a combo box's popup row, `rowDense` high;
  a scroll bar `scrollBar` thick. A control is never smaller than its contents need: a large icon grows it, and a
  combo box is as wide as its text field - past the border and the field's padding, short of the arrow's column - needs
  for its contents, a box sized to its items measuring each by the advance its label is elided by (Qt measures the
  ink, which can be narrower), so no item it can show is cut. Its list, opened, is at least as wide as the box and as
  wide as its widest row needs (`SC_ComboBoxListBoxPopup`): a row is painted as a menu item - 8 px of padding, the
  check's column, 6 px, the text, the padding again - which Qt, sizing the list from the box, does not leave room for.
  The column is the 16 px check's own, so the text leads the row, unless the box's items have icons: then it is the
  row's decoration (the list's icon size or `PM_ListViewIconSize`) and 4 px. A menu's items keep their icon column and
  10 px gap. A line
  edit with no frame is a spin box's or a combo box's text and keeps its own size. Every other size is the style's
  own or the base style's, the same in both densities; the drawing is not the density's.
- **The type scale follows the density.** The body and the third heading are `fontBody`, the caption `fontCaption`,
  the first two headings 24 and 17 in both, every heading semibold; the font is the platform's interface font, the one
  the resolution base's body is, with tabular figures; the monospace is the first of Cascadia Mono, Cascadia Code and Consolas
  the platform has, or its own monospace, at `fontBody`. Sizes are set as points at the 96 logical dots per inch Qt 6
  presents to an application, which is the same size, so that code that makes a font from another by its point size
  keeps working. The application's font is the body.
- **A density changed while windows are shown sizes them again.** `AnProxyStyle::refreshThemeTokens()` - which
  `ThemeManager::applyTheme()` calls - compares the sizes and the type scale it held with the new ones; when they
  moved, it makes the body the application's font and sends every widget the `StyleChange` event Qt sends when a style
  is set: a widget drops the size hint it keeps (a button, a combo box, a spin box, a tab bar, a header) and asks its
  layout to run again, and a shown window grows to hold its controls. The new font reaches only the widgets that take
  the application's; a widget given a font of its own, and what it holds, hears of the density through the style change
  alone. A top-level widget's `updateGeometry()` would do nothing: a window has no layout above it to ask.
- **A new widget sizes itself from `tokens().metrics`** in its `sizeHint()`, read there and never kept from a
  constructor, and is checked in both densities ([Checklist for New Controls](#checklist-for-new-controls)).

### Presets

A **colour preset** (`ThemePreset`) names an accent, a surface tint and a tint strength chosen together; the theme and
the contrast profile stay the user's:

| Preset | Setting | Accent | Tint | Strength |
|---|---|---|---|---|
| Slate Blue (the default) | `slate` | Blue | Neutral | Balanced |
| Observatory | `observatory` | Amber | Ocean | Strong |
| Deep Sea | `deepsea` | Teal | Ocean | Balanced |
| Graphite | `graphite` | Amber | Neutral | Balanced |
| Nebula | `nebula` | Rose | Amethyst | Balanced |
| Aurora | `aurora` | Teal | Mint | Subtle |

- **A preset is a name for its three parts.** `applyThemePreset()` puts them in force with one resolution;
  `themePreset()` is the preset the parts in force make, `themePresetOf()` the one any three parts make, and a
  combination no preset names is `Custom`. So a part changed by hand leaves the preset, and nothing has to remember that
  it did: there is one source of truth, the parts.
- **The setting `interface/themePreset`** is what the Interface page last saved. Read at start, a preset it names puts
  its parts in force, so a preset whose parts change in a later version brings its users the new ones; `custom`, or no
  setting at all, leaves the parts stored as they are. The settings of AfterNight 1.1 hold an accent and a tint and no
  strength (Balanced): they are the preset they make, or `Custom`.
- **The Interface page** holds the appearance's choices in one group, in their order: the presets'
  tiles, the theme as tiles (`ThemeModeTile`: the system's choice, light, dark, each a window's miniature in the parts in
  force), the contrast as segments, the accent as discs and the surface tint as squares (`ThemeSwatch`, each its colour
  as the theme in force resolves it, asked at each paint), the tint strength and the density as segments
  (`AnSegmentedControl`), Night, starting in it, the animations and the menu bar as switches (`AnSwitch`), then the
  Shell row - shown only while the application registers more than one shell - above the image viewing, the file
  browser and the window layout. Every one acts at once. Combo boxes for the theme, the contrast, the accent and the
  tint are the page's record of those four, not shown: a picker chooses in its combo box, and the combo box's change is
  what previews, is kept by Apply and is put back by Cancel.

### Night

**Night** keeps the eyes dark-adapted: everything on screen is red. `setNightMode()` sets it; `isNightMode()` says
whether it is in force. Night is never kept with the other choices: it is off at every start unless `interface/startInNight` asks
to start in it. It is three things, and none of them is an effect laid over the window:

- **The tokens' last step.** `ThemeChoices::night` makes the resolver resolve the dark theme whatever the preference,
  with the tint off whatever the tint and its strength - a hue cannot be seen in red, and a tinted surface would leave
  red text under its contrast - and then give Night's tones: the primary text white, the secondary and tertiary text
  raised until they reach 3 : 1 against the second surface once in red (they may meet), the accent's fill its 300 step
  under black text. Then every colour - every role, surface and material - is mapped by `nightColor()` to
  `(Y, 0, 0)` with `Y = 0.299 R + 0.587 G + 0.114 B` on the 8-bit components, its alpha kept. Red carries a fifth of
  white's luminance, so the rules are Night's own: the primary text 4.5 : 1 against surfaces 0 to 3, the secondary and
  tertiary text and the text on the accent 3 : 1, the status colours 2 : 1 against surfaces 1 and 2 - which is why a
  status never goes without its icon. `Night.*` (`Test_ThemeSystem`) holds every combination to them, and to having no
  green or blue. The user's tint and strength are kept, and return when Night goes; `isDarkTheme()` answers dark while
  it lasts.
- **Every picture in its Night form, made off the GUI thread.** The viewer maps its presented bytes as the
  presentation's last stage, on the worker that presents (`ViewPresentationSettings::night`); the mask layer is mapped
  with it, once. Any other picture goes through `nightImage()` (`theme/NightImage.h`) - or a `NightPicture`, or a
  `NightPictureLabel`, which hold one - which keeps the form per picture and makes it on the thread pool when the GUI
  thread asks: the widget paints the picture's place empty until the form is kept, and is told to paint again then.
  The form is kept by the picture (its `cacheKey`), so a widget keeps its picture rather than make it at each paint: a
  `QIcon` made again gives another key every time, its form is never found, nothing is drawn, and each form made asks
  for another paint (the top bar's logo, `Night.TheLogoIsDrawnInRedAndItsFormIsMadeOnce`). The forms are kept in a
  cache of 128 MiB, which deletes a form larger than that: such a form is told to no one, since a caller told would ask
  again, find nothing and have the picture mapped again without end. A picture that large - a whole image a
  comparison lays over a view - keeps its form with the widget that shows it (`NightImageForm`, made once on the
  pool), as `ComparisonDisplayModule` and `SplitComparisonDisplayModule` do. A
  picture is never mapped on the GUI thread; a colour no token holds - a user's choice, a fixed colour of a plot, a
  selection's line - is drawn through `colorAsShown()`, and the dark theme's tokens, which Night does not map, are read
  only where the line maps them or takes Night's tokens under Night (`SourceGuards.NoLiteralHueEscapesNight`). Switching Night reaches a widget as a change of the application's palette
  (`QEvent::PaletteChange`), which is where a widget that shows a picture asks for it again. Qt never hands a widget
  `QEvent::ApplicationPaletteChange`: a widget that refreshes what it paints when the theme changes listens for its own
  `PaletteChange`, which `NightImage.AWidgetThatListensForTheApplicationsPaletteHearsItsOwn` holds across Controls and
  Processes. A widget that shows a colour it was given keeps what the colour means and resolves it when it paints - a
  view's banner keeps its `ViewOverlayTone` - so Night switched on later reaches it. The icon manager loads its
  coloured icons in their Night form, as it tints the others.
- **Where hue told things apart, shape does.** The histogram draws its curves in the plot's colours, which Night makes
  red, and strokes them red solid, green dashed, blue dotted (`HistogramWidget::channelStroke`).
- **A text field's caret is drawn in its text's colour.** Qt draws a caret as the inverse of the pixels under it - on
  Night's dark red a cyan no token reaches - but only on a paint engine that says it can invert
  (`QPaintEngine::RasterOpModes`); on another it fills the caret with the pen it writes the text in. Under Night the
  style paints each text field it polishes - a line edit, a spin box's among them, and the viewport of a text edit or of
  a plain text edit - itself, the engine saying for the length of that paint that it cannot invert and saying what it
  said before once the field has painted (`theme/NightCaret.h`). The caret is Qt's in all but its colour: where Qt
  places it, as wide and blinking as Qt draws it, shown when Qt shows one; by day nothing changes. `NightCaret.*`
  (`Test_ThemeSystem`) holds a focused field of each kind to no hue at every ratio, its caret to standing where Qt's
  stands by day, blinking and as bright as its text, and the engine to inverting again afterwards.
- **What the system draws follows where it can.** Under Night the built-in file browser is used whatever
  `interface/useSystemFileBrowser` says (`useSystemFileBrowser`, `app/FileDialogUtils.h`), since only it is drawn in
  Night's red; and on Windows the Observatory window asks the window manager for a caption in the darkest surface with
  the primary text (`DWMWA_CAPTION_COLOR`, `DWMWA_TEXT_COLOR`, where the system has them), and for its own again when
  Night goes. The window asks when it is shown - a start in Night included - and after every change of the look,
  whoever made it: its Night action, the Interface page, a change the page discarded; the Night action's check follows
  Night there too (`ObservatoryWindow::followNight`). What the title bar is given is the shell core's
  (`views/WindowCaption.h`, `giveTitleBarNightsForm`), so any shell's window asks it.

**A widget that paints a picture is on the list.** `theme/NightImageWidgets.h` names every widget of Controls that
draws an image or a pixmap, sets a label's pixmap or hands a picture to a `NightPicture`, and says how it shows the
picture under Night: a presentation's Night stage, a Night picture, a picture its owner hands it already in Night's
form, an icon of the icon manager, colours Night maps, or never (a file written, not shown).
`NightImage.EveryWidgetThatPaintsAPictureIsOnTheList` fails a widget that paints a picture and is not listed.

### Accessing Tokens

```cpp
#include "theme/AnDesignTokens.h"

// Current active theme tokens (dark or light depending on preference)
const auto& t = an::ui::tokens();
QColor bg = t.colors.bgSurface;
int pad = t.spacing.md;
int r = t.radius.sm;
QFont font = t.typography.body;

// Force a specific variant
const auto& dark = an::ui::resolvedDarkTokens();
const auto& light = an::ui::resolvedLightTokens();

// Semantic color API (for palette-agnostic code)
QColor successBg = an::ui::semanticColor(an::ui::SemanticColorRole::SuccessBackground);

// Query current theme state
bool isDark = an::ui::isDarkTheme();
```

### Thread Safety

Token access is thread-safe. The resolution pipeline uses atomic pointer swaps and old snapshots are kept alive in a history vector. Reading `tokens()` never blocks.

---

## Proxy Style (`AnProxyStyle`)

`AnProxyStyle` is a `QProxyStyle` subclass that sits on top of Fusion (Qt's cross-platform base style). It overrides **every significant paint path** so that all standard Qt widgets rendered in the application use design tokens instead of platform defaults.

### Installation

Called once at startup:
```cpp
an::ui::AnProxyStyle* style = an::ui::installAnProxyStyle();
```
Qt takes ownership of the style object. Access the currently installed instance:
```cpp
an::ui::AnProxyStyle* style = an::ui::installedAnProxyStyle();
```

The full extension host loads the same style through the `afternight` style plugin
(`QStyleFactory::create("afternight")`) and registers it with `registerInstalledAnProxyStyle()`,
or calls `installAnProxyStyle()` when the plugin is not found. The application always installs the
style.

The host draws under the application's style profile, which the application passes it at its start
(`--style-profile`) and the host sets before its first widget, and under the application's choices: the
theme state the application sends carries the theme, the contrast profile, the accent, the surface tint,
its strength, the preset, the density and Night with the tokens they resolve to, and the host applies the
choices to its own tokens, so a host told the state resolves the tokens the application resolved
(`HostLook.HostResolvesTheApplicationsTokens`). See `EXTENSION_HOST_MODES_AND_LICENSING.md`, "The Host's
Window In The Application".

### What It Overrides

Every element below is drawn by the Observatory painters (`theme/AnProxyStyleObservatory.cpp`, [The Observatory
look](#the-observatory-look)) unless the row says it is the style's own code (`theme/AnProxyStyle.cpp`); what neither
draws or answers falls to the base style, Fusion.

| Override | Widgets/Elements |
|---|---|
| `drawPrimitive()` | `PE_PanelLineEdit`, `PE_FrameLineEdit`, `PE_IndicatorCheckBox`, `PE_IndicatorRadioButton`, `PE_IndicatorItemViewItemCheck`, `PE_PanelItemViewItem`, `PE_PanelItemViewRow`, `PE_PanelTipLabel`, `PE_FrameGroupBox`, `PE_Frame` (cards, banners, context messages, item views), `PE_FrameFocusRect`, `PE_FrameTabWidget`, `PE_FrameTabBarBase`, `PE_FrameMenu`, `PE_PanelMenu`, `PE_PanelMenuBar`, `PE_PanelStatusBar`, `PE_PanelToolBar`, `PE_IndicatorToolBarSeparator`, `PE_IndicatorToolBarHandle`, `PE_PanelButtonCommand`, `PE_PanelButtonTool`, `PE_IndicatorTabClose`; the style's own: the rounded card a `QFrame` asks for by `anFrameRadius` (`PE_Frame`) |
| `drawControl()` | `CE_PushButton`, `CE_PushButtonBevel`, `CE_PushButtonLabel`, `CE_CheckBoxLabel`, `CE_RadioButtonLabel`, `CE_TabBarTabShape`, `CE_TabBarTabLabel`, `CE_ProgressBar`, `CE_HeaderSection`, `CE_HeaderLabel`, `CE_HeaderEmptyArea`, `CE_MenuItem`, `CE_MenuEmptyArea`, `CE_MenuHMargin`, `CE_MenuVMargin`, `CE_MenuBarItem`, `CE_MenuBarEmptyArea`, `CE_ComboBoxLabel`, `CE_ToolButtonLabel`, `CE_ToolBar`, `CE_Splitter`, `CE_SizeGrip`, `CE_RubberBand`, `CE_ItemViewItem`; the style's own: `CE_DockWidgetTitle` |
| `drawComplexControl()` | `CC_ComboBox`, `CC_SpinBox`, `CC_Slider`, `CC_ScrollBar`, `CC_GroupBox` |
| `sizeFromContents()` | `CT_PushButton`, `CT_ToolButton`, `CT_LineEdit`, `CT_ComboBox`, `CT_SpinBox`, `CT_TabBarTab`, `CT_HeaderSection`, `CT_ItemViewItem`, `CT_MenuItem`, all from the metric tokens ([Density](#density)) |
| `subControlRect()` | `CC_SpinBox`, `CC_ComboBox`, `CC_ScrollBar`; the style's own: `CC_GroupBox` |
| `subElementRect()` | The style's own: `SE_LineEditContents` |
| `pixelMetric()` | From the tokens: the scroll bar's extent and its handle's least length, a table's row height, the slider's handle, a menu's panel and margins, a tooltip's frame, a tab's close button. The style's own: margins, frame widths, tab spacing, layout spacing, toolbar metrics, splitter width, indicator sizes |
| `styleHint()` | The dialog button layout, the menu and tooltip masks, a table's grid line colour, a tooltip's opacity. The style's own: tooltip delay, etch-disabled-text, item-view decoration, the scroll bar's context menu, an anchored combo box popup |
| `standardIcon()` | The style's own: maps Qt standard pixmaps to themed SVG icons from `IconManager` |
| `polish()` | The style's own: sets `WA_Hover` on interactive widgets, applies palette colors to `QLabel`, configures `QDialogButtonBox` roles/icons, normalizes layout spacing to tokens, promotes process-shell frames, sets the palette; then the Observatory polish of the windows and parts it decides |

### The Observatory look

The proxy style draws every standard widget in the Observatory look. Each of `drawPrimitive()`, `drawControl()` and
`drawComplexControl()` hands an element to the Observatory painters (`theme/AnProxyStyleObservatory.cpp`) in one line at
its top; `subControlRect()`, `styleHint()` and `polish()` do the same for the geometry, the hints and the windows they
decide. What the painters leave is the style's own code in `theme/AnProxyStyle.cpp` - its polish, the palette, the
pixel metrics and hints the painters do not answer, the rounded card a `QFrame` asks for by `anFrameRadius`, a group
box's geometry and a dock widget's title - and everything else falls to the base style, Fusion.

Every colour is a token read when the element paints, so the look follows a theme, a preset, a density and Night without
a widget's help. The rules, which `ProxyStyleObservatory.*` holds in dark, light and a tinted preset, at both densities
and at four device pixel ratios:

- **A control** is its fill, its outline and its text from the colour tokens, its corners `radius.md` (8). Hovered it
  lays `stateLayer` over its fill at 8 %, pressed at 12 %. Disabled, the whole control - fill, outline, text, icon - is
  painted at 38 % opacity in its own colours; a control whose parts overlap paints each part once, so the 38 % is the
  control's.
- **The focus ring** - two pixels of `borderFocus` at the control's edge - is drawn only for focus that came from the
  keyboard (`State_KeyboardFocusChange`), on a button, a tool button, a check box's or a radio button's text, a tab and a
  slider's knob. A tab's is the style's own, where its state layer lies: the base style draws a tab's focus frame
  itself, in its own colours and for any focus, so the label is painted without it. A field shows its focus as a
  two-pixel `borderFocus` border whatever brought it there, as a browser shows `:focus-visible` on a text field it was
  clicked into: its caret is in it. `FocusRing.KeyboardOnly` (`Test_ThemeSystem`) holds both through real widgets, the
  focus given by the pointer and by Tab. The parts that paint their own ring (the rail, the switch, the chip, the
  buttons, the segmented control, the stage list, the toolbar, Home's cards) ask `parts::focusShowsRing` as the focus
  comes in: a keyboard reason, or a focus that comes back from a popup or another window while the window's last
  focus change was the keyboard's - the same flag - so the ring is not lost on the way back from a menu
  (`FocusRing.APartTheKeyboardFocusedShowsItsRingWhenTheFocusComesBack`).
- **A control in a strip that holds no more** than the extra-small control's height - the status line's combo box -
  says so with the property `parts::kControlHeightProperty` set to `parts::kControlHeightExtraSmall`, and the style
  sizes it `controlXSmall` high.
- **Buttons** have five roles, named by the variant properties ([Button Properties](#button-properties)): primary
  (`accentPrimary` under `textOnAccent`, hovering and pressing in `accentHover` and `accentPressed`), tonal
  (`accentContainer` under `textOnAccentContainer`), outlined (no fill, a one-pixel `borderPrimary` outline; the default),
  quiet (neither; its text `textAccent`) and destructive (`statusError` under the better contrasted of `textOnAccent`,
  `textPrimary` and `bgPrimary`). A checked outlined or quiet button is tonal. Their text is semibold, which their width
  allows for. A filled button's icon is painted in its text's colour. A tool button is quiet until hovered and tonal
  when checked, unless it is quiet itself (a section's toggle, whose arrow says whether it is open).
- **Fields** - a line edit with a frame, a combo box, a spin box - are `bgInput` (the third surface) with a one-pixel
  `borderPrimary` outline; a read-only line edit has no fill and a `borderSubtle` outline. A combo box's arrow has a
  column of 28 pixels inside the field and its text starts past the border and 10 of padding; a spin box's buttons have
  a column of 20 inside the border, the hovered one the state colour. A combo box that opens a list answers the pointer
  as a button does.
- **Check boxes and radio buttons** are 16 pixels: unchecked, a two-pixel `textSecondary` border (`textPrimary`
  hovered) with a radius of 4, or a ring; checked, filled with the accent under a `textOnAccent` mark, or an accent ring
  round an accent dot of 8.
- **A slider** is a four-pixel `accentTrack` track filled with the accent up to a 14-pixel accent knob; hovered or
  dragged, an `accentSoft` halo lies round the knob, which is why its handle is 22 pixels.
- **A progress bar** is the accent's track filled with the accent, or with the status colour its `anUsageTone` names over
  that colour's soft share. Without its text it is a four-pixel track across its middle; with it, its text is
  `textPrimary` over the track and `textOnAccent` over the fill.
- **Tabs** are text, semibold: the selected one `textPrimary` over a three-pixel accent bar, ten pixels in from each
  end, on the side that meets the pages (`anTabAccentLinePosition` = `top` moves it); the others `textSecondary`, the
  state colour when hovered. A tab bar's base and a tab widget's pane are a `borderSubtle` hairline where the tabs meet
  the pages: no frame.
- **A group box** is a card - `bgCard`, `radius.lg`, no border - under a semibold `textSecondary` title; a flat one is a
  hairline over the window.
- **Item views.** A selected row is `accentSoft` laid over the view's base, opaque, with a three-pixel accent bar at the
  row's start; its text stays `textPrimary`. A hovered row lays the state colour. A header is `bgInput` with a hairline
  under it, its labels the caption in small capitals of `textSecondary`, which its width allows for; a grid line is a
  hairline; an item view's frame a square hairline.
- **A scroll bar** has no arrows: its groove is its whole length and lies over the content with no fill; its handle is
  `textTertiary` at 40 %, 70 % hovered or dragged.
- **Menus and tooltips** are raised parts ([Elevation](#elevation)): a menu `bgInput` with a hairline and `radius.md`,
  its items `rowDense` high with `radius.sm` corners, the one under the pointer `accentContainer` under its text, a
  shortcut in the monospace at the caption's size in `textTertiary`, a separator a hairline; a tooltip `surface4` with a
  hairline and `radius.sm` in the small text. A combo box's list lies on the menu's surface.
- **Bars and frames.** A menu bar, a tool bar and a status bar are flat - `solidSurface` (a tool bar asking for
  `anUseCardBackground`, `bgCard`) - with a hairline toward the window; a splitter's handle is a hairline, `accentLine`
  hovered, a process splitter's a grip. The process windows' card (`anProcessShellCard`) is `bgCard` with no border, and
  their banner and a context message are a note: their tone's soft share with a three-pixel bar of the tone at its
  start.
- **A window that stays a window** - a dialog, a tool window - lies on the first surface, its cards on the second:
  as the style polishes a top-level `QDialog`, or a window that carries `anDialogSurface`, it gives it
  `layers.surface1` as its `Window` colour. It opens with a heading (`AnWindowHeading`,
  [Reusable Components](#reusable-components-components)); the process windows' own header is one, and its title and
  description take the heading's fonts. Its footer puts the button that accepts at the right: a `QDialogButtonBox`
  lays its buttons out as `QDialogButtonBox::GnomeLayout` does (`SH_DialogButtonLayout`), and one whose only
  accepting button is Apply as `WinLayout` does, where Apply follows the button that rejects - the style writes the
  order it chose on the box (`anDialogButtonOrder`) as it polishes it and tells the box, which reads the hint only
  when it is made and when its style changes. A footer a window lays out by hand puts its primary button last.

### Elevation

A raised part - a menu, a tooltip, and the palette, the transient message and the popovers the shells add - stands off
what is under it by a one-pixel line of `edge` under its bottom edge and a shadow of `shadowOverlay` ten pixels down
whose edge fades over 28 pixels (`theme/Elevation.h`). Nothing behind it is blurred and no gradient is drawn: the shadow
is a nine-patch image, rendered once per corner radius, device pixel ratio and colour, kept, and drawn round the part as
nine images; `AnProxyStyle::refreshThemeTokens()` lets the kept images go, and the next part renders its shadow in the
new colour. A raised part that is a window of its own keeps the room its shadow needs from a translucent background
(`elevationWindowMargins()`: half the spread at the sides, less the offset above, more below); a menu so made is moved
by that room when it is shown, so its surface - not its window - is where it was placed. `paintElevation()` draws both
under a part that then paints its surface over them. `Elevation.*` (`Test_ThemeSystem`) holds it.

### PainterGuard Pattern

All drawing methods use `an::ui::PainterGuard` (`theme/PainterGuard.h`). It calls `QPainter::save()` when
constructed and `restore()` when destroyed, ignores a null painter, and cannot be copied. Code outside the style
includes the same header.
```cpp
#include "theme/PainterGuard.h"

// Usage in every draw method:
void AnProxyStyle::drawSomething(...) const {
    const PainterGuard guard(painter);
    painter->setRenderHint(QPainter::Antialiasing, true);
    // ... paint using m_tokens->colors, m_tokens->radius, etc.
}
```

### State Helper Functions

The Observatory painters (`theme/AnProxyStyleObservatory.cpp`) read a state through these file-local helpers:

```cpp
bool enabled(const QStyleOption* opt);        // State_Enabled
bool hovered(const QStyleOption* opt);        // State_MouseOver && enabled
bool pressed(const QStyleOption* opt);        // State_Sunken && enabled
bool on(const QStyleOption* opt);             // State_On
bool focused(const QStyleOption* opt);        // State_HasFocus && enabled
bool keyboardFocus(const QStyleOption* opt);  // focused && State_KeyboardFocusChange: the focus a ring is drawn for
```

---

## The dock decorations (`KddwProxyStyle`, the `AN_*` views)

The dock library's parts are the product's own classes, which `AN_ViewFactory` makes (`controls/KDDockWidgetsHelper.h`):
`AN_TabBar` (a group's tab strip), `AN_Stack` (the group's tab widget, and the buttons at the strip's right),
`AN_TitleBar`, `AN_Group`, `AN_FloatingWindow`, `AN_Separator` (the line between two groups) and `AN_DockButton`.
`KddwProxyStyle` is a secondary `QProxyStyle`, installed on each dock main window:

```cpp
auto* kddwStyle = an::ui::installKddwProxyStyle(dockMainWindow);
// On theme change:
kddwStyle->refreshThemeTokens();
```

A style set on a widget is that widget's alone - Qt hands it to no child - so what `KddwProxyStyle` gives the parts inside
a dock area is the palette it sets on the main window; the parts are drawn by their own paint events and by the
application's style, and the library gives its tab strips a style of its own (one that turns their animation off).

Each part paints in the Observatory look through the painters of `theme/ObservatoryDock.h`, handed over in one line at
the top of its paint event, as the proxy style does ([The Observatory look](#the-observatory-look)). `KddwProxyStyle`
draws a tab strip through its strip code, and hands every other element to the application's style:

- **A tab strip** is `metrics.strip` high (34 / 40), the first surface with a `borderSubtle` hairline under it, which the
  stack paints across the group's width. `AN_TabBar` takes a `KddwProxyStyle` as its style in place of the library's -
  the style keeps the library's rule (no tab animation) - so that what the library paints itself, the tabs and the
  picture of a tab dragged along its strip, is drawn in the profile's look; the strip tells the style what each tab
  shows (`ObservatoryDockTabSource`). A tab is its icon (14 px, the tertiary text), its name in the small text, semibold,
  the secondary text, a star in `textAccent` when the image has unsaved changes (its title ends in ` *`), its adornment
  and its close button (16 px, a cross in the tertiary text, drawn by the application's style for every tab of the
  application). The current tab's name is the primary text and a three-pixel bar with rounded top corners stands under
  it, ten pixels in from each end: the accent in the active view's group, the tertiary text in the others
  (`forceUnselected`). A name too long is elided in the middle and a tab is never cut under twelve characters; the tab's
  tooltip is the whole name, the image's summary after it.
- **The strip's buttons** - the tab list (shown with more than one tab; its menu makes a tab current), Float / Detach
  (Dock, in a floating window) and Close Tab Group - are quiet `metrics.controlSmall` squares centred above the
  hairline, their glyph the secondary text.
- **A tab's adornment**, set by `an::ui::setTabAdornment(dockWidget, {iconKey, toolTip, locked, activated})`, is an icon in
  an 18 px square of `accentContainer` after the name, with its own tooltip; a click on it runs `activated` and neither
  selects nor drags the tab. `locked` disables the tab's close button and, while the tab is current, the strip's buttons:
  a disabled button is painted whole at 38 %, its glyph one path so that where its strokes cross is no brighter.
- **A floating image window** is the first surface inside a one-pixel frame, `borderPrimary`, the accent while the
  window is active, and its strip is the smaller one (`metrics.strip` less four: 30 / 36); docked again, its strip is the
  density's. The library's title bar, where the platform shows it instead of its own, is that smaller strip with the
  title in the primary text.
- **Groups** lie two pixels apart: `applyDockDecorationsProfile()` gives the library the decorations' separator
  (`kObservatoryDockSeparator`) when the application starts (the library takes it only while no dock widget exists),
  and the separator is the dock area's ground (`surface0`), `accentLine` under the pointer. A docked group's ground is
  the first surface.
- **The drop indicators** are the product's window (`AN_DropIndicators`, `controls/DockDropIndicators.h`), which the
  factory makes in place of the library's: a cross of five 32 px targets over the group under the cursor, 36 px apart,
  and four at the dock area's edges, 12 px in. A target is a raised square of the third surface with a `borderPrimary`
  outline whose half it stands for is filled with `accentLine` - the accent itself while the cursor is over it. The band
  over the place the view would take (`AN_DropBand`) is `accentSoft` inside a two-pixel accent border; how much room the
  view would take is the library's to say.

`TabStrip.*`, `FloatingWindow.*`, `DockArea.*` and `DropIndicators.*` (`Test_ControlsDocking`) hold these in dark, light
and a tinted preset, at both densities. Every colour is a token read as the part paints; a density change reaches a strip
that exists through the theme's refresh (`applyThemeColors()` lays the tabs out again and places the buttons).

---

## Layout Utilities (`AnLayoutUtils`)

Header-only (`components/AnLayoutUtils.h`). Provides:

### `normalizeSpacingValueToTokens(int value, SpacingTokens)`
Maps hardcoded spacing values to the nearest design token:
```
4       → spacing.xs
6-9     → spacing.sm
10-13   → spacing.md
14-18   → spacing.lg
20-24   → spacing.xl
```

### `normalizeLayoutSpacingToTokens(QLayout*, SpacingTokens)`
Recursively walks a layout tree and normalizes all spacing and margins to design tokens. **Called automatically by `AnProxyStyle::polish()`** on every widget's root layout. The polish keeps the density's gap and a panel's padding (`KeptSpacings`): a layout a widget sizes from `metrics.gap` or `metrics.pad` - 10 and 14 in the Comfortable density - is not moved to the nearest spacing token.

Layouts can opt out with dynamic properties:
- `anKeepLayoutSpacing` — skip spacing normalization
- `anKeepLayoutMargins` / `anKeepPreviewLayoutMargins` — skip margin normalization

### `reparentLayoutWidgets(QLayout*, QWidget*)`
Utility for reassigning widget parents when transferring layouts.

---

## Animation Utilities (`AnimationUtils`)

The global toggle for all UI animations (accessibility support). The switch lives in the Controls library
(`AnimationUtils.cpp`), so every library and executable that reads or sets it reaches the same one - a shell, a process
or a suite turning animations off turns them off in every control:

```cpp
#include "theme/AnimationUtils.h"

// Gate every animation:
m_animation->setDuration(an::ui::AnimationUtils::duration(170));

// Check before complex animation setup:
if (!an::ui::AnimationUtils::animationsEnabled()) {
    applyInstantly();
    return;
}
```

Every animated component **must** use `AnimationUtils::duration()` instead of hardcoded durations. This ensures the global "Disable animations" preference is respected.

A movement on a timer of its own - a run's turning arc, a task header's sliding bar, the history strip's spinner, a rail
item's arc, a hosted process's starting arc - starts only while animations are on, and at its next step after they are
turned off stops where it would stand drawn with them off: with animations off nothing moves, whether they were off
before the movement began or turned off during it (`Motion.*` in `Test_ShellObservatory`).

---

## Icon Management (`IconManager`)

SVG icons are loaded and colorized at startup per the current theme tokens:

```cpp
IconManager iconMgr;
iconMgr.setColors(tokens.colors.textPrimary, tokens.colors.textTertiary);
iconMgr.setSemanticColors(
    tokens.colors.statusInfo,
    tokens.colors.statusWarning,
    tokens.colors.statusError,
    /* question */ tokens.colors.textPrimary,
    tokens.colors.statusSuccess);
iconMgr.loadIcons(":/AfterNight/icons/SVG/");
```

Icons named `info`, `warning`, `priority_high`, `help` automatically receive their semantic color. All other icons get the normal text color.

The `AnProxyStyle::standardIcon()` override maps Qt's `SP_*` standard pixmaps to icons from `IconManager`, so system dialogs (file dialogs, message boxes) display themed icons.

---

## Semantic Color Bridge (`UiStyleTokens`)

`app/UiStyleTokens.h` provides palette-based utilities for code that doesn't directly include theme headers:

```cpp
#include "app/UiStyleTokens.h"

// Determine theme variant from a widget's palette
bool dark = an::ui::styling::isDarkPalette(widget->palette());

// Get a semantic color against a specific palette
QColor bg = an::ui::styling::semanticColor(widget->palette(),
    an::ui::SemanticColorRole::SuccessBackground);
```

---

## Reusable Components (`components/`)

The `components/` directory contains pre-themed composite widgets that follow all theme rules. **Prefer reusing these** over creating one-off widgets:

| Component | Purpose |
|---|---|
| `AnButtonGroup` | Grouped exclusive/non-exclusive button set |
| `AnCardWidget` | A tonal card: `bgCard` over its whole rectangle with `radius.lg` corners, no border and no shadow, an optional title |
| `AnCollapsibleSection` | Expandable/collapsible section with smooth animation |
| `AnElidedLabel` | Label of a set number of lines: wraps its text, cuts it with an ellipsis past the last line - at its end, or in its middle (`setElideMode(Qt::ElideMiddle)`) so a name keeps its start and its end - and puts the whole text in its tooltip, so what lies around it never moves |
| `AnInfoBanner` | Status-toned info/warning/error banner |
| `AnInputField` | Labeled input with validation styling |
| `AnProgressCard` | Card with embedded progress bar and status |
| `AnSectionHeader` | Section heading with optional action widgets |
| `AnWindowHeading` | The heading of a window that stays a window: an optional eyebrow in small capitals, the title at 19 px in semibold, an optional description in the small text of `textSecondary`, one under the other (`parts::windowHeading*Font`). `headWindow()` puts one at the head of a window's column and `headWindowInPlaceOf()` in the place of the header the window had, `setWindowEyebrow()` renames its eyebrow, and `scrollWindowBody()` makes the part of the column between the heading and the footer scroll (`anWindowBody`), so the window can be lower than its content; each answers null where the window is not laid out as it needs. The title is the heading's accessible name |
| `AnSliderControl` | Labeled slider with value display |
| `AnStatusBadge` | Colored status indicator chip |
| `AnStyledTable` | Pre-themed `QTableWidget`: row selection, alternating rows, token palette and header font; `refreshTheme()` re-applies them |
| `AnTag` | A short text on a fill of its tone, `metrics.tag` high, 4 px corners, the caption in semibold: neutral (`surface4`, `textSecondary`), the accent's container, the four status tones' soft shares - a warning outlined in its colour too. Static text to assistive technology |
| `AnKeyHint` | The keys of a shortcut ("Ctrl K") in the monospace at the caption's size, `metrics.tag` - 2 high: raised (`surface2` in a hairline, `textSecondary`) or on a coloured part (an outline and keys in its palette's `WindowText`) |
| `AnChip` | A pill button `metrics.chip` high with an outline, an optional icon and count; its toggle form, checked, is `accentContainer`. Space and Enter click it; a button (a check box when checkable) to assistive technology |
| `AnSwitch` | A 32 x 18 track and a knob (10 px off, 14 px on with a check), an optional label, `metrics.controlXSmall` high; toggled by the pointer anywhere on it, Space and Enter; a check box to assistive technology |
| `AnSegmentedControl` | Segments of equal width in one outline, the chosen one `accentContainer` with a check; `metrics.control`, `controlSmall` or `controlXSmall` high. One keyboard stop: Left, Right, Home, End move, Space and Enter choose; `currentIndexChanged`. Each segment a radio button to assistive technology |
| `AnLabeledField` | A field with its label beside it (in a column as wide as asked) or above it, and an optional hint; the row at least `metrics.control` high. The label names the field to assistive technology, the hint describes it, a click on the label focuses it |
| `AnBreadcrumb` | Where the user is: parts with a chevron between, the last `textPrimary` semibold; short of room the last part is elided in the middle first, then the others, and the whole path is the tooltip; `partActivated(index)` |
| `AnSnackbar` | A transient message: a `bgSnack` bar `metrics.controlLarge` high on its elevation, an icon, a text, a mono detail and one action in `accentOnImage`; placed in an area narrower than its parts (`placeIn`), it keeps `kSnackbarSideMargin` from each side and elides its text in the middle, the whole text its tooltip. `present()` shows it for its lifetime (6 s), which pauses under the pointer; `actionTriggered`, `dismissed`. The clock is injectable for the suites |
| `AnIconRail` | The rail: places, tasks and foot items given as `RailItem`s (`components/RailItem.h`), the selected one with a 3 x 20 accent bar; badges, the overflow item and its list of every task, tooltips at an item's right, the keyboard, the menu request, the drag of a task with its ghost. A list to assistive technology (see [The rail](#the-rail)) |
| `AnTaskThumbnail` | A task's 38 px box in the rail: its target's picture (in its Night form under Night), the run's ring - progress, or a quarter that turns - the process's glyph and the dot of an unseen result |
| `AnStageList` | Rows of a status mark (never colour alone: a ring to come, a ring of the accent with a dot when ready, the accent filled while running, a check when done, an exclamation mark, a cross, a ring of the warning with a check when out of date), a title and a mono line, an optional progress bar and tooltip, the marks joined by a line; the selected row `accentContainer`. Up, Down and a click select; `selectedStageChanged(id)`. A list to assistive technology |
| `AnCommandPalette` | The command palette's popup: 640 px of `surface3` in a hairline with the cards' corners on its elevation, a 48 px query row, groups under caps headers with `metrics.rowPalette` rows (the selected one `accentContainer` with an accent bar), a 36 px `surface2` footer. Shows what an `ICommandSource` answers (`components/ICommandSource.h`); a combo box with a list to assistive technology (see [The command palette](#the-command-palette)) |
| `AnIconButton` | A square `metrics.controlXSmall` button of a 16 px icon in `textSecondary` (`textPrimary` hovered); its toggle form, checked, is `accentContainer`. Its text is its tooltip and accessible name and is never drawn |
| `AnFlowLayout` | A layout that places widgets in a row at their size hints and wraps them onto the next row; its height follows its width |
| `AnReadoutCard` | A card of the readout: `surface2` with `kReadoutCardRadius` corners, a `metrics.sectionHeader` header (`AnReadoutCardHeader`: a caps title, a summary at the right, tools) that folds it, a body padded by `metrics.pad`; its values drawn at 55 % while stale |
| `AnReadoutGrid`, `AnReadoutText`, `AnReadoutWell` | Read-outs in a grid (a caps label in `textTertiary` over a mono value, an optional unit and note); a line of text in a readout style; the `bgWell` well a plot is drawn in, with an optional tag over the plot |
| `AnHistogramCard`, `AnStatisticsCard`, `AnAstrometryCard`, `AnImageFactsCard` | The readout's four cards (see [The readout](#the-readout)) |
| `AnReadoutColumn` | The readout column: `surface1` with a hairline at its left, 360 px wide (320 in a window under 1200 px), a header row and the four cards; its folds as a line of names |
| `AnCompactReadout` | A task's compact readout: `surface2`, the preview's histogram in a 92 px well tagged "Preview", the mode and the clipping, five cells with the change against the original; side by side from 480 px wide |
| `AnActionButton` | A square button that is someone else's `QAction` - enabled, shown, checked and worded as the action is, triggering it - its icon in one colour: in its surface tone `textSecondary` (`textPrimary` hovered, checked `accentContainer`), in its tone over images `textOnImageSecondary` (`textOnImage` hovered, checked `accentOnImage`) |
| `AnFloatingToolbar` | A view's actions and choices on a rounded `scrim` floating over its image, in a full form `metrics.floatingToolbar` high and a small one 32 px high; a host places it (see [The view's chrome](#the-views-chrome)) |
| `AnHistoryStrip` | A view's history as chips on `surface1` under a hairline, the step shown `accentContainer` with a check, the pending chip dashed, the oldest giving way to "..."; the view's Undo, Redo and Image History at its right (see [The view's chrome](#the-views-chrome)) |
| `AnTaskHeader` | A task page's header: `metrics.strip` high (34 / 40) on `surface1` over a `borderSubtle` hairline; the target's 22 px thumbnail (radius 5; its Night form under Night), the process's name semibold, "on" in `textTertiary`, the target's name elided in the middle, the state with a 13 px icon (up to date in `statusSuccess`, a run in `textAccent` semibold, a failure in `statusError`), Float as window (Attach) and Close; during a run a 2 px `accentPrimary` bar along its foot, sliding when the run cannot tell its progress |
| `ViewProcessingNotice` (`controls/`) | What covers a view a run writes: `scrimSoft` over the canvas and a pill of `scrim` at its centre (see [The view's chrome](#the-views-chrome)) |

The components read the tokens and sizes: a card is `bgCard` over its whole rectangle with
no border and no drop shadow, padded by `metrics.pad`, its title `textPrimary`; a collapsible section is a hairline over
a `metrics.sectionHeader` header whose title is the caption in small capitals of `textSecondary`; a section header's
description is the small text and its action a quiet button; a status badge is a tag - `metrics.tag` high, its status
colour's soft share with no border; an info banner is a note (its tone's soft share, a bar of the tone, the message in
`textPrimary`, padded by `metrics.pad` and `metrics.gap`); a progress card is a card holding a thin bar `metrics.gap`
high; a styled table lies on the first surface with its selection the accent's soft share; the slider control's and
the button group's parts lie `metrics.gap` apart. `Components.Observatory*` (`Test_Widgets`) renders each.

The small parts from `AnTag` to `AnStageList` are made for the Observatory interface and know no shell: each takes its
data through setters, emits what the user does, reads no setting and no model of the application, sizes itself from
`tokens().metrics` in its `sizeHint()` and paints from `tokens()` in its `paintEvent()`. A part that holds child
widgets lays them out with a Qt layout whose margins and spacing it marks `anKeepLayoutMargins` and
`anKeepLayoutSpacing`, and sizes it from the tokens when it is polished or told of a change of style
(`QEvent::Polish`, `QEvent::StyleChange`) - never in its constructor. Each has its cases in `Test_Widgets`
(`AnTag.*` to `AnStageList.*`): its size in both densities, its states, what it emits, its keyboard, its accessible name
and role, and a render case under dark, light and a tinted preset at both densities and four device pixel ratios
(`Test_Widgets/RenderTestSupport.h`); `SmallParts.PaintNoGreenOrBlueAtNight` paints every part under Night, an icon of
another colour handed to it.

### The rail

`AnIconRail` paints its items itself: a place or a foot item is a 36 px row with a 32 px square and a 20 px icon, a task
a 42 px row with its `AnTaskThumbnail`, rows 2 px apart and 6 px from the rail's ends, the short hairline (24 px, the
outline at 60 %) between the places and the tasks only when there are tasks. It knows nothing of what an item stands for:
its owner hands it `RailItem`s (`setItems`, `updateItem`) and hears `itemActivated`, `itemMenuRequested` (a right click,
the menu key, a press held 500 ms, on an item whose `menu` says it has one; held on one without, the press is a click),
and for a task `itemDragStarted`, `itemDragMoved`, `itemDragReleased` and
`itemDragCancelled` (Esc); `endDrag()` clears a drag another hand took over. An item's tooltip and its name to assistive
technology are `railItemDescription` - its text, and for a task where its run stands. The tooltip and the ghost are
windows of the rail's own, painted from the tokens on their elevation. A run's progress repaints its row at most every
100 ms and lays nothing out (`Rail.ProgressRepaintsAreCoalesced` counts it); a run without progress turns a quarter arc
once in 1.2 s from the rail's clock (`setClock`), still when the animations are off, and a run that stops telling its
progress turns it. When the tasks do not fit the wheel scrolls them; places that would leave the tasks no row scroll the
same way, so a task or the item counting them always has its row; a precision touchpad's small turns add up to a row a
notch. Icons are read by key from the
product's files unless the owner sets a resolver (`setIconResolver`), and drawn in the rail's colours. Assistive
technology reads a list through an interface the rail installs for its class (`AnIconRailAccessible`): its children are
the items it shows, top to bottom, the overflow item among them.

### The command palette

`AnCommandPalette` is a window of its own (`Qt::Popup`, translucent, its margins `elevationWindowMargins()`) that paints
its surface and lays out three children: the query field (a `QLineEdit` with no frame, which the Observatory style
leaves bare, at 15 px), the rows (a `QListView` with no frame and no background of its own, painted by the palette's
delegate) and the footer (key hints, captions and the "all menus" button). The surface is `surface3` inside a
`borderSubtle` hairline with `radius.lg` corners; the hairlines under the query row and over the footer are
`borderSubtle`; the footer is `surface2` inside the surface's corners; the search icon is `textSecondary`. A group's
header is the caption in semibold capitals, letter-spaced 0.08 em, in `textTertiary`, 9 px above it and 3 below on a
14 px line, with "N more" at its right while the group hides rows. A row is `metrics.rowPalette` high with 6 px corners:
a 16 px icon, the title in the body size (semibold when selected) in `textPrimary`, and at its right the subtitle in the
small size in `textSecondary` - at most 45 % of the room, elided in the middle - the command's keys as a raised key hint
and, for a favoritable row, its star. The selected row is `accentContainer` with a 3 px `accentPrimary` bar at its left
edge, and everything on it is `textOnAccentContainer` (its key hint on colour); a hovered row lays the state layer
over itself; a command that cannot run now is drawn at 38 %. The star is drawn while the row is hovered or selected, and
always - filled, in `textAccent` - for a favourite: the state is the shape, not the colour alone. Every size is in
`theme/ComponentParts.h` (`kPalette*`); the fonts are read where the palette paints, and the query's when it opens or is
told of a change of style. The palette knows no command and reads no setting: its owner hands it a source and places it
(`open(anchor, windowHeight)`: centred under the point, 12 px below it, the body at most 60 % of the height given).
Assistive technology reads a combo box (an interface the palette installs for its class) holding the editable query
and the list, whose rows are named by their title and subtitle, a dimmed one as "unavailable" with its reason.
`CommandPalette.*` (`Test_Widgets`) holds its geometry in both densities, its keyboard, its colours under every look and
ratio, the star, a dimmed command and its accessible structure.

### The readout

The readout is the column of the active view's figures and a task's compact readout. Its parts know no shell and
measure nothing: the shell core's `readout/ReadoutController` hands them what it measured on the thread pool
(`docs/dev/guides/PRODUCT_ARCHITECTURE.md`, "The readout"), and they tell what the person asks for - a fold, a range, a
resolution, a window, an overlay. Each card is an `AnReadoutCard`: `surface2` with 12 px corners on the column's
`surface1`, 8 px apart, a `metrics.sectionHeader` header whose title is the caption in semibold capitals,
letter-spaced 0.08 em (`parts::capsFont`), in `textSecondary`, with the card's summary in the small size at its right
before its tools (`AnIconButton`s); a click, Space or Enter on the header folds the card. A value being measured again
is drawn at 55 % (`kReadoutStaleOpacity`) until the new one lands - a card never blanks it - and a plot, a child widget,
through an opacity effect at the same share. A card's vertical policy is `Preferred` and its body has no stretch: a
card whose rows wrap is as high as its width needs (a `Maximum` policy capped it at its unwrapped hint, and a solved
Astrometry card's chips covered its read-outs), and no card grows past that, the column's room going to the histogram
and under the last card. No row of a card may be wider than the column, or the card's height is reckoned at that width.

- **Histogram** (`AnHistogramCard`): the histogram window's widget in a `bgWell` well of 8 px corners at least 100 px
  high, which takes the height the other cards leave up to a card 248 px high (`kReadoutHistogramCardMaximum`, the
  mock's): in a taller column the room under the last card is left empty, so the plot is not stretched, and a folded
  card is its header alone. Under the well the window's tools with the window's defaults (Zoom in, Zoom out, Zoom
  reset; Show grid, Show clipping info, Absolute scales, Draw histogram areas) acting on the widget as the window's do,
  and its resolution. The header says "RGB" or "Grayscale"; its tool opens the window.
- **Statistics** (`AnStatisticsCard`): Min, Max, Mean, Median, StdDev and MAD - the statistics window's figures
  (`components/ReadoutFigures.h`) - in three columns of read-outs for a grey image, a table of a column per colour
  channel headed by its dot (`channelRed`, `channelGreen`, `channelBlue`) for a colour one; the header's segments choose
  Normalized, 8-bit or 16-bit, which writes the figures again without measuring anything.
- **Astrometry** (`AnAstrometryCard`): the field centre, the scale and the rotation as read-outs; a toggle `AnChip` per
  overlay (Grid, Annotations, Star labels, Detected stars, SIP map) in an `AnFlowLayout`, bound to the action that draws
  it so the chip follows the view's menu and shortcut; Plate Solve (tonal), Annotate... and Info (quiet), in an
  `AnFlowLayout` too, so a wide font wraps them rather than widening the card; the header says "Solved", the solver and
  the distortion, and its tool opens the view's astrometry settings. Not solved, "No astrometric solution" and Plate
  Solve.
- **Image** (`AnImageFactsCard`): Dimensions, Format, Size in memory and Channels in `metrics.rowKeyValue` rows; the
  FITS Header, EXIF Viewer and Summary tools; folded, the facts in one line in its header.

`AnReadoutColumn` lays the header row (the caps "Readout" in `textTertiary`, the view's name elided in the middle, the
collapse button) and the cards in a `surface1` column with a `borderSubtle` hairline as its first pixel. `AnCompactReadout`
is a task's: `surface2`, padding 6 12 8, a 20 px header (the caps "Readout · preview", the target's solution in one line,
a chevron that asks for the full readout), the preview's histogram in a 92 px well with a "Preview" `AnTag` over it, an
84 px column of the mode and Clip low and Clip high, and five cells each with "Δ +0.0123" - or "Δ ±0" under 0.00005 -
under its value; under 480 px wide the cells take a row of their own, wider they sit beside the histogram. Every size is
in `theme/ComponentParts.h` (`kReadout*`, `kCompactReadout*`, `kIconButton*`). `ReadoutCard.*` to `CompactReadout.*`
(`Test_Widgets`) hold them, with their render cases, and `ReadoutColumn.PaintsNoGreenOrBlueAtNight` paints the filled
column and the compact readout under Night.

### The view's chrome

What a view shows around its image can be shown outside it, over the image: a part a shell places reads the view's own
actions and choices (`ImageViewControl::chromeActions`, `docs/dev/guides/PRODUCT_ARCHITECTURE.md`, "The view's
chrome"), so it shows their states and does what they do, and draws them in the colours made to lie over an image -
the scrims, the text and the accent over images - which keep one look whatever image is under them.

- **The floating toolbar** (`AnFloatingToolbar`): a bar of `scrim` `metrics.floatingToolbar` high (40 / 44), its corners
  10 px, a 1 px `edge` under it drawn only outside the bar, padding 0 5 and 2 px between its parts; nothing is drawn
  outside the rounded shape. Its buttons are `AnActionButton`s in the tone over images, 10 px less than the bar, with
  18 px icons; its choices 12 px less than the bar, outlined in `textOnImage` at 34 %. From the left: with more than
  one view, the view's name (a mark outlined in `accentOnImage`, then the name in semibold `textOnImage` elided in the
  middle, at most 220 px) and a separator; Fit To Window, Zoom Out, the zoom in the monospace (62 px, "25.36 %" as the
  status bar writes it), Zoom In, Zoom 100 %, Maximize; the channel (a 104 px field listing the view's channels in a
  menu that opens upwards), the display mode as segments (the chosen one `accentOnImage` with `textOnAccentImage`),
  Autostretch Settings; Take snapshot, the statistics overlay, Show Astrometry; More. A separator is 1 x 20 px of
  `textOnImage` at 22 % with 4 px at each side, and stands only between two groups shown. The small form, on a floating
  image window, is 32 px high with 8 px corners, padding 0 3 and 26 px buttons: Fit, Zoom Out, the zoom (54 px), Zoom
  In, a separator, the display mode as one toggle, More. A host places it centred over the bottom of the area it
  floats over, its bar 12 px (8 in the small form) above the area's bottom (`placeOver`), and it places itself again
  when what it shows changes its width. A host also hands it what to keep clear of - a sequence's player strip, which
  a sequence keeps at the bottom of its own view - and where the bar would cover one it is lifted until it is 8 px
  above the highest it covers (`parts::kFloatingToolbarClearance`, in either form), never above the area.
- **The history strip** (`AnHistoryStrip`): `metrics.strip` high (34 / 40) on `surface1`, a `borderSubtle` hairline as
  its first row, padding 0 6 0 12: the caps "History" in `textTertiary`, then the steps as chips `metrics.chip` high
  (pills, padding 0 10, the name in the small size in semibold), a 12 px chevron in `textTertiary` between two. A step is
  outlined in `borderPrimary` in `textPrimary`; the step shown is `accentContainer` with a check before its name in
  `textOnAccentContainer`; an inherited one is outlined in `borderSubtle` in `textTertiary` and asks for nothing. The
  pending chip of a task open on the image is outlined in dashes of `textAccent`, an eye in `textAccent`, the process
  in `textPrimary` and "pending" in the caption in `textSecondary` - or, while a run writes the image, a spinner (still
  when animations are off) and "writing". When the steps do not fit, the oldest give way to a "..." chip that opens the
  Image History window; a chip that still finds too little room is narrowed and its name elided. At its right, small
  controls square with 16 px icons in the surface tone: the view's Undo, Redo and Image History.
- **A blocked view** (`ViewProcessingNotice`): the canvas under `scrimSoft`, the image still seen, and at its centre a
  pill 36 px high of `scrim` with 10 px corners and the `edge` under it, padding 0 5 0 12, 8 px between its parts: a 14
  px lock in `accentOnImage`, what runs in `textOnImage`, the share done ("42 %") in the monospace in
  `textOnImageSecondary`, a 48 x 4 px bar (`textOnImage` at 24 % under `accentOnImage`), and a button 26 px high,
  padding 0 10, its outline `textOnImage` at 40 %, 4 px after the bar. With no progress the share and the bar are not
  drawn; with no action there is no button, and the pill closes as it opens.

Every size is in `theme/ComponentParts.h` (`kFloatingToolbar*`, `kOnImage*`, `kHistory*`, `kNotice*`).
`FloatingToolbar.*` and `HistoryStrip.*` (`Test_Widgets`) hold the two parts, with their render cases;
`ProcessingNotice.*` (`Test_ImageViewControl`) holds the notice over a real view.

### Small parts

`theme/ComponentParts.h` holds what the parts are made of beyond the tokens, so that no component writes a size of its
own: the sizes that are no metric of a density (a tag's 4 px corners and padding, a switch's 32 x 18 track and its 10 and
14 px knob, a chip's and a segment's padding, the snackbar's, the stage list's, the rail's, the palette's, the readout's and the view's chrome's parts, the
focus ring's 2 px, the state layer's 8 and 12 %, the disabled 38 %), and what every part paints the same way -
`sizedFont` (a font of the type
scale at a metric's size, set as points at 96 logical dots per inch), `capsFont` (the caption in semibold capitals,
letter-spaced), `textWidth` (a text's exact width rounded up, the
room a part gives a text it may later elide), `paintStateLayer`, `paintFocusRing` (drawn at the part's edge, inside it,
for keyboard focus only), `paintIcon` (an icon in one colour, the part's text's), the check, cross, exclamation and
chevron glyphs (`paintIcon` is on `theme/NightImageWidgets.h`: it fills an icon's shape with a token, which Night
maps), and `contrastingTextColor` (a preferred text colour, or white or black when it does not stand out). The
shell's icons the rail, the top bar and the strips draw are SVG files in `icons/SVG/` tinted by `IconManager`: `home`,
`images`, `layers`, `moon`, `window`, `chevron_right`, `chevron_down`, `tune`, `image`, `information`, `more_horiz`,
`open_in_new` and `panel_right`, stroked on a
960 grid at the weight of the others (`ShellIcons.*` in `Test_Widgets`).

All components use `paintEvent()` with design tokens for custom drawing, and standard Qt widgets (via proxy style) for embedded controls.

---

## ABSOLUTE RULES — What Is Forbidden

### 1. QSS / `setStyleSheet()` Is FORBIDDEN

**Never use `setStyleSheet()`, `QWidget::setStyleSheet()`, or any form of Qt Style Sheets (QSS).**

Reasons:
- QSS is parsed and selector-matched at every paint event — significant performance cost.
- QSS overrides `QProxyStyle` rendering unpredictably, breaking the token-driven pipeline.
- QSS strings are opaque to the compiler, lose type safety, and are impossible to validate at build time.
- QSS does not participate in the token resolution pipeline (contrast profiles, accent families, surface tints).

**No code under `src/` calls `setStyleSheet()`: `SourceGuards.NoStyleSheetsInSrc` in `Test_ImageIntegration` reads the product's sources for a stylesheet set or read, the stylesheet style and a `.qss` file, and the process-window tests assert that a window and its children carry no style sheet (`expectNoStyleSheet` in `src/AfterNightTests/Test_ProcessFramework/ProcessWindowCaseSupport.h`). Meet a styling need with an `AnProxyStyle` override or a custom `paintEvent()`.**

### 2. No Hardcoded Colors

**Never write literal color values** (hex, RGB, or named constants) in widget code. Always reference design tokens.
Across the interface - the shell core, the shell, `components/`, Controls' controls, services, widgets and dialogs,
the processes, the application and the full extension host, but the older sources each guard names as keeping 1.1's
look - `SourceGuards.NoLookLiteralsInShellsAndComponents` (`Test_ImageIntegration`) fails a
`QColor` made from numbers, a name or a string, a Qt colour constant but `Qt::transparent`, a `"#RRGGBB"` string and a
point or pixel size set from a number, and `SourceGuards.TokensAreNotCachedInConstructors` fails a `tokens()` call in a
constructor there:

```cpp
// ❌ WRONG
painter->setPen(QColor(96, 165, 250));
label->setStyleSheet("color: #60A5FA;");

// ✅ CORRECT
const auto& c = an::ui::tokens().colors;
painter->setPen(c.accentPrimary);
```

### 3. No Hardcoded Spacing or Radii

**Always use `SpacingTokens` and `RadiusTokens`:**

```cpp
// ❌ WRONG
layout->setContentsMargins(12, 12, 12, 12);
painter->drawRoundedRect(rect, 4, 4);

// ✅ CORRECT
const auto& t = an::ui::tokens();
layout->setContentsMargins(t.spacing.md, t.spacing.md, t.spacing.md, t.spacing.md);
painter->drawRoundedRect(rect, t.radius.sm, t.radius.sm);
```

### 4. No Direct Font Construction for UI Text

**Use `TypographyTokens`** for all fonts:

```cpp
// ❌ WRONG
label->setFont(QFont("Arial", 14, QFont::Bold));

// ✅ CORRECT
label->setFont(an::ui::tokens().typography.heading2);
```

### 5. No Animations Without `AnimationUtils`

```cpp
// ❌ WRONG
animation->setDuration(200);

// ✅ CORRECT
animation->setDuration(an::ui::AnimationUtils::duration(200));
```

---

## How to Style a New Widget or Control

### Decision: AnProxyStyle Override vs. Custom `paintEvent()`

| Use `AnProxyStyle` override | Use custom `paintEvent()` |
|---|---|
| Standard Qt widget (QPushButton, QComboBox, etc.) | Composite widget with unique visual structure |
| The widget already has a `PrimitiveElement`, `ControlElement`, or `ComplexControl` enum | No existing Qt style element matches the widget |
| You want Fusion fallback for states you don't handle | Full control over every pixel is needed |
| The widget appears in many places with the same look | The widget is a one-of-a-kind composite |

### Path A: Adding to AnProxyStyle

1. **Identify the correct override point** — is it a primitive (`drawPrimitive`), a control (`drawControl`), a complex control (`drawComplexControl`), or a size/metric override?

2. **Add a private helper method** to `AnProxyStyle`:
   ```cpp
   // In AnProxyStyle.h:
   void drawMyWidget(const QStyleOption* option, QPainter* painter, const QWidget* widget) const;
   ```

3. **Implement the helper** using the established pattern:
   ```cpp
   void AnProxyStyle::drawMyWidget(const QStyleOption* option,
                                    QPainter* painter,
                                    const QWidget* widget) const
   {
       const PainterGuard guard(painter);
       painter->setRenderHint(QPainter::Antialiasing, true);

       const auto& c = m_tokens->colors;
       const auto r = m_tokens->radius.sm;

       // Determine state
       const bool enabled = isEnabled(option);
       const bool hovered = isHovered(option);
       const bool pressed = isPressed(option);

       // Compute colors based on state
       QColor bgColor = enabled ? c.bgCard : c.bgSurface;
       QColor borderColor = hovered ? c.borderFocus : c.borderSubtle;

       // Draw
       painter->setPen(QPen(borderColor, 1));
       painter->setBrush(bgColor);
       const QRectF rect = QRectF(option->rect).adjusted(0.5, 0.5, -0.5, -0.5);
       painter->drawRoundedRect(rect, r, r);
   }
   ```

4. **Wire the dispatch** in the appropriate switch statement:
   ```cpp
   case PE_MyElement:
       drawMyWidget(option, painter, widget);
       return;
   ```

5. **Add `polish()` setup** if the widget needs hover tracking or palette adjustments.

### Path B: Using Dynamic Properties for Variants

When the same widget type needs different visual treatments, use Qt dynamic properties instead of subclassing:

```cpp
// In widget setup code:
button->setProperty("anButtonVariant", "primary");
button->setProperty("anProcessButtonRole", "danger");
frame->setProperty("anFrameRadius", tokens().radius.md);
progressBar->setProperty("anUsageTone", "high");
label->setProperty("anStatusTone", "success");
```

The proxy style checks these properties:
```cpp
const bool isPrimary = hasProperty(widget, "anButtonVariant", "primary");
```

Naming convention for custom properties: **`an` prefix + PascalCase descriptor** (e.g., `anStatusTone`, `anFrameRadius`, `anSplitterVariant`).

---

## Custom Widget with `paintEvent()` — Step by Step

Use this approach for widgets that don't map to standard Qt style elements.

### Template

```cpp
#pragma once

#include <QWidget>

#include <verdigris/wobjectdefs.h>

namespace an::ui {

struct DesignTokens;

class MyCustomWidget : public QWidget
{
    W_OBJECT(MyCustomWidget)

public:
    explicit MyCustomWidget(QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    // No m_tokens pointer needed — call an::ui::tokens() directly
};

} // namespace an::ui
```

```cpp
#include "stdafx.hpp"
#include "MyCustomWidget.h"

#include "theme/AnDesignTokens.h"

#include <QPainter>
#include <QPaintEvent>

#include <verdigris/wobjectimpl.h>

W_OBJECT_IMPL(an::ui::MyCustomWidget)

namespace an::ui {

MyCustomWidget::MyCustomWidget(QWidget* parent)
    : QWidget(parent)
{
    // Enable styled background if needed
    setAttribute(Qt::WA_StyledBackground, true);

    // Use size policy for responsive layouts
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void MyCustomWidget::paintEvent(QPaintEvent* /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const auto& t = an::ui::tokens();
    const auto& c = t.colors;

    // Background
    const QRectF bounds = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    painter.setPen(QPen(c.borderPrimary, 1));
    painter.setBrush(c.bgCard);
    painter.drawRoundedRect(bounds, t.radius.md, t.radius.md);

    // Text
    painter.setPen(c.textPrimary);
    painter.setFont(t.typography.body);
    painter.drawText(bounds.adjusted(t.spacing.md, t.spacing.sm, -t.spacing.md, -t.spacing.sm),
                     Qt::AlignVCenter | Qt::AlignLeft, tr("My Widget"));
}

} // namespace an::ui
```

### Key Practices

1. **Always call `an::ui::tokens()`** inside `paintEvent()` (not cached in constructor) so the widget automatically picks up theme changes.
2. **Use `QRectF` adjusted by 0.5px** for anti-aliased borders so pen strokes don't exceed widget bounds.
3. **Enable `Qt::WA_StyledBackground`** if you want the widget to participate in palette-based background filling.
4. **Handle disabled state:** Check `isEnabled()` and use `textTertiary` / `bgSurface` colors accordingly.
5. **Respect surface tints** for card-like backgrounds:
   ```cpp
   QColor bg = c.bgCard;
   if (c.cardSurfaceTint.isValid()) {
       const bool dark = an::ui::isDarkTheme();
       bg = blendRgb(bg, c.cardSurfaceTint, dark ? 0.52 : 0.40);
       if (dark) bg = blendRgb(bg, QColor(0, 0, 0), 0.22);
   }
   ```

---

## Dynamic Properties for Variant Styling

The proxy style uses dynamic properties to differentiate visual variants without subclassing:

### Button Properties

| Property | Values | Effect |
|---|---|---|
| `buttonVariant` | as `anButtonVariant` | Read where `anButtonVariant` is not set |
| `anButtonVariant` | `"primary"`, `"tonal"`, `"outlined"`, `"quiet"`, `"destructive"` | The five roles ([The Observatory look](#the-observatory-look)), outlined being a button with none; on a tool button, `"quiet"` keeps it unfilled when checked |
| `anProcessButtonRole` | `"primary"`, `"secondary"`, `"neutral"`, `"danger"` | Dialog/process button roles (set automatically on `QDialogButtonBox`): primary, outlined, quiet and destructive |

### Frame / Card Properties

| Property | Values | Effect |
|---|---|---|
| `anFrameRadius` | integer (e.g., `8`) | Generic rounded card via `PE_Frame`: the palette's `Window` inside a border of its `Mid` |
| `anFrameBorderDashed` | `true` | Dashed border style |

### Label Properties

| Property | Values | Effect |
|---|---|---|
| `anStatusTone` | `"success"`, `"warning"`, `"error"`, `"secondary"` | Semantic text color + DemiBold |

### ProgressBar Properties

| Property | Values | Effect |
|---|---|---|
| `anUsageTone` | `"high"`, `"medium"`, `"low"` | Fill color: error/warning/success, over that colour's soft share |

### Splitter Properties

| Property | Values | Effect |
|---|---|---|
| `anSplitterVariant` | `"process"` | Wider handle (8px) with a grip |

### Tab Properties

| Property | Values | Effect |
|---|---|---|
| `anTabCompact` | `true` | A panel's tabs: `controlSmall` high instead of `strip` |
| `anTabMinWidth` | integer | Minimum tab width |
| `anTabAccentLinePosition` | `"top"` | Place accent line on top instead of bottom |
| `forceUnselected` | `true` | A dock tab strip whose group is not the active view's (KDDW): the current tab keeps a bar in the tertiary text instead of the accent |

### Spin Box Properties

| Property | Values | Effect |
|---|---|---|
| `anSpinBoxFitsItsText` | `true` | As wide as its text needs, not the least every spin box is given (`parts::kSpinBoxFitsItsText`): a sequence player's frame counter |

### Toolbar Properties

| Property | Values | Effect |
|---|---|---|
| `anUseCardBackground` | `true` | A tool bar on `bgCard` instead of `solidSurface` |

### Context Message Properties

| Property | Values | Effect |
|---|---|---|
| `anContextMessageTone` | `"info"`, `"warning"`, `"error"` | The note's tone: its soft share and the bar at its start |

### Banner, Group Box and Combo Box Properties

| Property | Values | Effect |
|---|---|---|
| `anProcessMessageTone` | `"info"`, `"warning"`, `"error"` | The note's tone of an `anProcessShellBanner` |
| `anGroupVariant` | `"flat"` | Flat (process-shell) group box, as `QGroupBox::isFlat()`: a hairline over the window |
| `anComboPopupAnchored` | `"true"` | Drop-down list opens below the combo box (`SH_ComboBox_Popup` = 0) |

### Window Properties

| Property | Values | Effect |
|---|---|---|
| `anDialogSurface` | `true` | A window that is not a `QDialog` lies on the first surface as a dialog does (`parts::kDialogSurfaceProperty`; the process windows set it) |
| `anDialogButtonOrder` | a `QDialogButtonBox::ButtonLayout` | Written by the style on a `QDialogButtonBox`: the order its buttons are laid out in. Not set by a window |

### Layout Opt-Out Properties

| Property | Values | Effect |
|---|---|---|
| `anKeepLayoutSpacing` | `true` | Skip spacing normalization |
| `anKeepLayoutMargins` | `true` | Skip margin normalization |
| `anKeepPreviewLayoutMargins` | `true` | Skip margin normalization (preview layouts) |

### Named Object Identifiers

Some widgets are identified by `objectName()` for specific styling:

| Object Name | Applied To | Effect |
|---|---|---|
| `anProcessShellCard` | `QFrame` | `bgCard` with no border, rounded `radius.lg` |
| `anProcessShellBanner` | `QWidget`/`QFrame` | Status-toned note |
| `anProcessShellHeaderTitle` | `QLabel` | The window heading's title font |
| `anProcessShellHeaderDescription` | `QLabel` | `textSecondary` color, the window heading's description font |
| `anWindowHeadingEyebrow` | `QLabel` | `textSecondary` color, the caption in small capitals |
| `anWindowHeadingTitle` | `QLabel` | 19 px, semibold |
| `anWindowHeadingDescription` | `QLabel` | `textSecondary` color, the small text |
| `anProcessShellBannerMessage` | `QLabel` | `body` font |
| `anContextMessage` | `QFrame` | Generic semantically-toned info card |
| `anMessageBox` | `QMessageBox` | Styled message box variant |

---

## Theme Switching & Refresh Flow

```
Settings applies contrast/accent/tint (set*()) and the theme
       ▼
ThemeManager::applyTheme(themeId)              (app/ThemeManager.cpp)
  ├─ setThemePreference(...) → refreshTokens() → publishResolvedTokenSnapshot()
  ├─ installedAnProxyStyle()->refreshThemeTokens()
  │     refreshTokens(); re-reads tokens(); app palette via setupPalette(); polish()+update() every widget;
  │     when the sizes or the type scale moved (a density): the body as the app font, StyleChange to every widget
  ├─ installedKddwProxyStyle()->refreshThemeTokens()
  │     re-reads tokens(); dock-window palette; polish()+update() its children
  ├─ clears the KDDW view factory's icon cache
  ├─ loadIcons(): IconManager recoloured from the new tokens; action icons reset
  └─ refreshCascade(): image views, dock tabs/stacks, open processes; native backdrop
the shell, told of the theme, takes its icons again (Home, the Integration hub, the top bar) and refreshes its own parts
```

Under the System preference the dark or the light set is the system's colour scheme (`QStyleHints::colorScheme`,
`systemPrefersDark`), which `applyTheme` hands back to the platform before the tokens resolve again. The
application's palette decides only where the platform states no scheme - a headless platform among them: it is
what the style fills from the tokens, so read first it made the theme depend on the theme before it, and a light
system stayed dark after Night or after a dark theme previewed and discarded.

The same flow applies for accent family, contrast profile, surface tint, tint strength and density changes. Each `set*()` function calls `refreshTokens()` internally.

### Environment Variable

Set `AN_THEME_TOKEN_DEBUG_DUMP=1` to log the resolved token values each time the tokens are resolved, once the logger is initialized, in any build configuration.

---

## Responsiveness & Resolution Policy

### Target Resolutions

| Resolution | Status | Priority |
|---|---|---|
| **1080p** (1920×1080) | **Must work perfectly** | Primary target |
| **1440p** (2560×1440) | Should work well | Secondary |
| **4K** (3840×2160) with scaling | Should work well | Secondary |
| **720p** (1280×720) | **Best effort** — must remain usable | Tertiary |

### Principles

1. **Use Qt layout managers exclusively.** Never use absolute positioning (`setGeometry()`, `move()`) for layout. Use `QVBoxLayout`, `QHBoxLayout`, `QGridLayout`, `QFormLayout`, and `QStackedLayout`.

2. **Set appropriate size policies.** Every custom widget must declare a meaningful `QSizePolicy`:
   ```cpp
   setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
   ```

3. **Use `minimumSize()` / `minimumSizeHint()` conservatively.** Keep minimum sizes small enough that the UI remains usable at 720p. Prefer `setMinimumWidth()/setMinimumHeight()` over `setFixedSize()`.

4. **Avoid fixed sizes.** Use `setMinimumSize()` and `setMaximumSize()` to constrain rather than `setFixedSize()`. Fixed-size widgets break responsiveness.

5. **Use stretch factors** in layouts for proportional resizing:
   ```cpp
   layout->addWidget(sidebar, 1);     // 25% of space
   layout->addWidget(content, 3);     // 75% of space
   ```

6. **Use `QSplitter`** for user-resizable panel divisions. Set minimum sizes on child widgets to prevent collapse below usable dimensions.

7. **Elide text** when space is constrained:
   ```cpp
   const QString elided = fontMetrics().elidedText(text, Qt::ElideMiddle,
       (std::max)(0, availableWidth));
   ```

8. **Use scroll areas** for content that may overflow at low resolutions:
   ```cpp
   auto* scroll = new QScrollArea(this);
   scroll->setWidgetResizable(true);
   scroll->setWidget(contentWidget);
   ```

9. **Spacing tokens are your friend.** The token values (4/8/12/16/24px) are designed to work at 1080p. At 720p, the automatic layout normalization keeps spacing consistent and compact.

10. **Test at 1080p AND 720p.** Before submitting UI changes, resize the window to approximately 1280×720 and verify everything is still usable — controls reachable, text readable, no overlapping elements.

### Size Guidelines for 720p Compatibility

| Element | Maximum recommended minimum size |
|---|---|
| Dialogs | 640×400 (avoid larger minimums) |
| Sidebar panels | 200px minimum width |
| Toolbar height | 32-36px |
| Button minimum width | 70px (standard), 90px (dialog) |
| Input field minimum height | 24px |
| Tab bar tab | No fixed minimum (use `sizeFromContents`) |

### What NOT to Do

```cpp
// ❌ WRONG: Fixed size breaks responsive layout
widget->setFixedSize(400, 300);

// ❌ WRONG: Absolute positioning
widget->move(100, 200);
widget->setGeometry(50, 50, 300, 200);

// ❌ WRONG: Large minimum sizes that break at 720p
dialog->setMinimumSize(1200, 800);

// ✅ CORRECT: Flexible sizing
widget->setMinimumSize(200, 150);
widget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
```

---

## Spacing, Radius, and Typography Token Reference

### Spacing Usage Guide

| Token | Value | When to Use |
|---|---|---|
| `xs` (4px) | Tight gaps: indicator-to-label, checkbox-to-text, inner padding |
| `sm` (8px) | Default spacing between controls, horizontal padding in inputs, layout element spacing |
| `md` (12px) | Layout margins, card internal padding, section separations |
| `lg` (16px) | Tab horizontal padding, section headers, group box title horizontal offset |
| `xl` (24px) | Dialog margins, large panel separations |

### Radius Usage Guide

| Token | Value | When to Use |
|---|---|---|
| `none` (0px) | Never use for interactive controls |
| `sm` (6px) | Small parts: tooltips, palette rows, a menu's items |
| `md` (8px) | Controls - buttons, inputs, combo boxes, spin boxes - and menus |
| `lg` (12px) | Cards, group boxes, process shell cards and popups |
| `xl` (16px) | Sheets, large overlay panels |

### Typography Usage Guide

| Token | When to Use |
|---|---|
| `heading1` | Page/process titles |
| `heading2` | Section headings |
| `heading3` | Subsection headings, header views |
| `body` | All body text, default application font |
| `caption` | Secondary info, timestamps, footnotes |
| `monospace` | Code, paths, technical values |

---

## Color Token Reference

### State-Based Color Selection

The proxy style follows consistent patterns for widget states. Follow these when implementing new controls:

| State | Background | Border | Text |
|---|---|---|---|
| **Normal** | `bgCard` / `bgInput` | `borderPrimary` / `borderSubtle` | `textPrimary` |
| **Hover** | `bgCard` (border-only highlight) | `textAccent` | `textPrimary` |
| **Pressed** | `bgCardSecondary` | `borderPrimary` | `textPrimary` |
| **Focused** | (unchanged) | `borderFocus` | `textPrimary` |
| **Disabled** | `bgSurface` / `bgCard` | `borderSubtle` | `textTertiary` |
| **Selected** | `accentPrimary` (alpha-blended) | `borderFocus` | `textAccent` |

### Primary (Accent) Button States

| State | Background | Border | Text |
|---|---|---|---|
| Normal | `accentPrimary` | `accentPrimary` | `textOnAccent` |
| Hover | `accentHover` | `accentHover` | `textOnAccent` |
| Pressed | `accentPressed` | `accentPressed` | `textOnAccent` |
| Disabled | Computed blend | Computed blend | Best-contrast auto |

### Danger Button States

| State | Background | Border | Text |
|---|---|---|---|
| Normal | `statusError` | `statusError` | Auto (white/black by contrast) |
| Hover | `statusError.lighter(112)` | Same | Auto |
| Pressed | `statusError.darker(112)` | Same | Auto |
| Disabled | Computed blend | Computed blend | Best-contrast auto |

---

## Contrast Validation & Accessibility

### WCAG Compliance

In debug builds, the token resolution pipeline validates contrast ratios against WCAG 2.1 guidelines:

| Pair | Minimum Ratio |
|---|---|
| `textPrimary` on `bgSurface` | 4.5:1 |
| `textPrimary` on `bgCardPrimary` | 4.5:1 |
| `textSecondary` on `bgSurface` | 3.0:1 |
| `textSecondary` on `bgCardPrimary` | 3.0:1 |
| `textAccent` on `bgSurface` | 3.0:1 |
| `textOnAccent` on `accentPrimary` | 4.5:1 |
| Status text on status background (all 4) | 3.0:1 |

**`textOnAccent` is auto-computed** — white when white reaches 4.5:1 against `accentPrimary`, otherwise whichever of white and black contrasts more.

### Best-Contrast Text Helper

For situations where you need to pick the best text color against an arbitrary background, use `an::ui::bestContrastTextColor`, exported from `theme/AnDesignTokens.h` with `compositeOver` and `contrastRatio`:

```cpp
QColor textColor = bestContrastTextColor(
    background,
    preferred,     // try this first
    fallbackA,     // if preferred fails minimum ratio
    fallbackB,     // if fallbackA also fails
    minimumRatio   // default 3.0
);
```

---

## Checklist for New Controls

Before submitting a new control or widget, verify:

- [ ] **No `setStyleSheet()` calls anywhere in the implementation**
- [ ] **All colors from `an::ui::tokens().colors`** — no hardcoded hex/RGB values
- [ ] **All spacing from `an::ui::tokens().spacing`** — no hardcoded pixel values (except for sub-pixel antialiasing adjustments like `0.5`)
- [ ] **All radii from `an::ui::tokens().radius`**
- [ ] **All control, row and bar sizes from `an::ui::tokens().metrics`**, read in `sizeHint()` — never kept from a constructor
- [ ] **Both densities tested** — Compact and Comfortable each size the widget from their metrics
- [ ] **All fonts from `an::ui::tokens().typography`** — no `QFont` constructed with literal family/size
- [ ] **Animations gated through `AnimationUtils::duration()`**
- [ ] **Disabled state handled** — uses `textTertiary`, `bgSurface`, `borderSubtle`
- [ ] **Hover state handled** (if interactive) — `WA_Hover` enabled
- [ ] **Focus state handled** (if focusable) — uses `borderFocus`
- [ ] **`QSizePolicy` set appropriately** — no `setFixedSize()` without strong justification
- [ ] **Tested at 1080p resolution** — fully functional
- [ ] **Tested at 720p resolution** — remains usable (no overflow, no inaccessible controls)
- [ ] **Theme switch tested** — widget updates correctly when dark↔light is toggled
- [ ] **Surface tint tested** — card backgrounds reflect the active tint family (if applicable)
- [ ] **Accent family tested** — accent-colored elements reflect the active accent (if applicable)
- [ ] **Contrast profiles tested** — widget remains readable in High and Soft profiles
- [ ] **Night tested** — with Night on, the widget paints no green or blue; a widget that paints a picture shows its Night form (`nightImage`, `NightPicture`, `NightPictureLabel`) and is on `theme/NightImageWidgets.h`, and a colour no token holds goes through `colorAsShown()`
- [ ] **`PainterGuard` used** for all `QPainter::save()`/`restore()` cycles
- [ ] **`QPainter::Antialiasing` enabled** for all rounded shapes

---

## Appendix: Helper Utilities Available in AnProxyStyle

These helpers are file-local and can be reused when adding new draw methods; outside the style use the exported `compositeOver`, `contrastRatio` and `bestContrastTextColor` from `theme/AnDesignTokens.h`:

| Function | File | Purpose |
|---|---|---|
| `contrastRatio(a, b)` | `AnProxyStyle.cpp` | WCAG relative luminance contrast ratio |
| `hasProperty(widget, name, value)` | `AnProxyStyle.cpp` | Check dynamic property string equality |
| `hasParentProperty(widget, name, value)` | `AnProxyStyle.cpp` | Walk ancestors checking dynamic property |
| `intPropertyOrDefault(widget, name, default)` | `AnProxyStyle.cpp` | Read integer property with fallback |
| `iconFromManager(iconName)` | `AnProxyStyle.cpp` | Get a themed icon through `appContext()->getIconProvider()` |
| `enabled/hovered/pressed/on/focused/keyboardFocus` | `AnProxyStyleObservatory.cpp` | State flag checks ([State Helper Functions](#state-helper-functions)) |
| `propertyText(widget, name)` | `AnProxyStyleObservatory.cpp` | A dynamic property as text, empty for a null widget |
| `atShare(colour, share)` | `AnProxyStyleObservatory.cpp` | A colour at a share of its own opacity |
| `fillRounded`, `strokeRounded` | `AnProxyStyleObservatory.cpp` | Fill or stroke a rounded rect |
| `tinted(source, colour)` | `AnProxyStyleObservatory.cpp` | Recolor a pixmap in one colour |
| `toneColour(tone, colors)` | `AnProxyStyleObservatory.cpp` | The status colour a tone property names |
