# Generalized Hyperbolic Stretch Provenance

Source snapshots reviewed: 2026-12-23.

AfterNight Engine's stretch family (`Algorithms/Pointwise/Stretch.h`) is a derived work of two works: Siril's
generalized hyperbolic transforms and automatic stretch, and GeneralisedHyperbolicStretch, a PixInsight script by Mike
Cranfield. The Generalized Hyperbolic Transformation process is its window, and ArcSinh Stretch, the Histogram
Transformation's automatic stretch and the view's Autostretch are computed with it. Both works rest on the generalized
hyperbolic stretch equations of David Payne and Mike Cranfield.

## Siril

- Upstream work: Siril, <https://gitlab.com/free-astro/siril> (<https://siril.org>): `src/filters/ght.c` (`GHTsetup`,
  `GHT`, `GHTp`, `apply_linked_ght_to_fbuf_lum`, `apply_linked_ght_to_fbuf_indep`), `src/filters/ght.h` (the
  `STRETCH_*` and `COL_*` numbers and `ght_compute_params`), the `rgbblend` of `src/core/arithm.c`, and
  `find_linked_midtones_balance` and `find_unlinked_midtones_balance` of `src/filters/mtf.c`.
- Version: commit `72503e4be1b1cc355272fc61da2f1cb603d0c47d` (2024-01-23, `git describe` 1.2.0-rc1-455-g72503e4be) of
  Siril's development line; its first-parent commit of 2024-05-21 holds the same four files. No release holds these
  exact files: the 1.2 releases have an earlier `ght.c`, and 1.3.3 a later one. The automatic stretch is the same
  arithmetic in Siril 1.0.6, where it was `src/gui/histogram.c`.
- Authors: Francois Meyer and team free-astro, as the files' copyright lines state. Siril's generalized hyperbolic code
  and `rgbblend` are Adrian Knagg-Baugh's ("Generalised hyperbolic transforms based on David Payne's algorithms", in
  Siril's AUTHORS); the automatic stretch is Cyril Richard's and Vincent Hourdin's.
- Copyright, verbatim, lines 3 and 4 of `ght.c`, `arithm.c` and `mtf.c`:

  ```text
  Copyright (C) 2005-2011 Francois Meyer (dulle at free.fr)
  Copyright (C) 2012-2024 team free-astro (see more in AUTHORS file)
  ```

  `ght.h` states no notice.
- Licence: the GNU General Public License, "either version 3 of the License, or (at your option) any later version"
  (GPL-3.0-or-later), lines 9 and 10 of each of the three files.

| File at `72503e4be` | Git blob | SHA-256 |
|---|---|---|
| `src/filters/ght.c` | `1f769a64cbd07ca068e2df3742c0e208ad9f9725` | `6d0c466fd2da0e80910d8afb6f60b321723df4b8b85141780da08f4e1fbb74d4` |
| `src/filters/ght.h` | `7dcc8a5dc9c9b3f0c19bdddac6101944d36a22dc` | `c6c286aab488696e1eb8889262db837618b2e206bb9161cd48eb4c2f83a890a2` |
| `src/core/arithm.c` | `bead73cbf4db14988b2fc1cc2166f40ceb0b0fbb` | `af3168afe64b1de887f14e930eeac4bd3326348a675fb082a628f47dc31b33af` |
| `src/filters/mtf.c` | `c3f5e98aa9916acd1269b65788f71fd965ce72fb` | `0f0193445056aa206972d353b744d0ee1ceee63ee2f2efc8dc2029651850a6da` |

## GeneralisedHyperbolicStretch

- Upstream work: GeneralisedHyperbolicStretch, `#define VERSION "2.2.9"` (its history: "2.2.9 2024-12-17 added icon
  and CosmicPhotons directory"), a PixInsight script, <https://github.com/mikec1485/GHS>
  (<https://www.ghsastro.co.uk>): `src/scripts/GeneralisedHyperbolicStretch/GeneralisedHyperbolicStretch.js`,
  `lib/GHSStretch.js` and `lib/GHSStretchParameters.js` beside it.
- Version: 2.2.9, the copy PixInsight installs under `src/scripts/CosmicPhotons/GeneralisedHyperbolicStretch`. The
  hashes below are of the files at commit `9a2604c33d4271f366ecef588863bace60c01049` of the repository, which holds
  2.2.9; the repository has no tags.
- Authors: Mike Cranfield (the script) and Dave Payne (the equations and documentation). The header reads: "The script
  has evolved from a collaborative project between Mike Cranfield and Dave Payne. Script coding by Mike Cranfield.
  Equations and documentation by Dave Payne."
- Copyright, verbatim: `Copyright (C) 2021-2024 Mike Cranfield` (line 7 of `GeneralisedHyperbolicStretch.js`) and
  `Copyright (C) 2022-2024  Mike Cranfield`, with two spaces, in `lib/GHSStretch.js` and `lib/GHSStretchParameters.js`.
- Licence: the GNU General Public License, "version 3 of the License", with no later version (GPL-3.0-only), in every
  file; the repository's LICENSE is the GPL version 3.

| File at `9a2604c3` | Git blob | SHA-256 |
|---|---|---|
| `GeneralisedHyperbolicStretch.js` | `7def3ddae66272ee9ff1337efa31c8771fb1f2d0` | `04723545ecfdf19e7cf038f3a59f87fb308212dc81c0a331519e282335950928` |
| `lib/GHSStretch.js` | `c1e3a4b44fb2dd3838adad68fb6b48a41f1766ef` | `f278ef2009e5f817f2b735c45e017f130899e1738e4b8e4f6d5c5fb33c0db332` |
| `lib/GHSStretchParameters.js` | `878e23ba5296054dbd358dd6b87261e7d5d89289` | `e459f9812d82e1c5e499118b09c9b2ec7508420457f9387e1c62380be3292ec5` |

## The licence the derived files carry

`Stretch.h` and `Stretch.cpp` carry code derived from both works. Siril's licence allows the GNU General Public License
version 3 alone, and the script's states nothing else, so the two files - and the Generalized Hyperbolic Transformation
window, which carries the script's lists - state `SPDX-License-Identifier: GPL-3.0-only`, which
`check_license_headers.py` holds. `StretchCpu.cpp` and `AlgorithmKernels.h` carry only the curves' parameterisation,
which is Siril's, and remain GPL-3.0-or-later. Of the benchmark's oracles, the histogram stretch's restates the
script's curve and states GPL-3.0-only, and the automatic stretch's restate only Siril's and remain
GPL-3.0-or-later.

## What is upstream's and what is AfterNight's

From Siril:

- The numbering of the stretch functions, `GeneralizedHyperbolic` 0 to `Linear` 4 (`STRETCH_PAYNE_NORMAL` to
  `STRETCH_LINEAR`), and of the colour modes, `Independent` 0 to `Saturation` 3 (`COL_INDEP` to `COL_SAT`).
- The coefficient scheme of `GHTsetup` - the curves normalized over the unit interval, with tangent lines past the
  protection points - and its names, which the engine's plans still follow. The generalized hyperbolic and modified
  arcsinh curves were ported from `GHTsetup` and `GHT` and have since been rewritten through one exponent or primitive;
  no Siril text remains in them, and the notice stays with the logic.
- The luminance colour stretch of `HumanLuminance` and `EqualLuminance`: the Rec. 709 weights when all three channels
  are selected and equal weights over the selected ones otherwise, the per-pixel scale of the stretched luminance over
  the luminance, and the blend toward the independent stretch, with `m_CB = 1`, that keeps the largest channel at one.
- The automatic screen-transfer stretch, linked and unlinked: the median and the median absolute deviation times
  1.4826, a deviation of zero taken as 0.001, the inversion only when every median is above one half, and the shadows
  and midtones it derives.

From GeneralisedHyperbolicStretch:

- The coefficients of the histogram-transformation curve (`Histogram`), their order and their forms.
- The black-point and white-point rescale of `Linear`.
- The `Lightness` mode, CIE L* stretched; the `Saturation` mode, the HSV-style saturation stretched with the original
  L* restored; and the `Color` mode, the luminance stretched and the channels scaled with a clip, or a rescale by the
  largest ratio.
- In the window: the transformation list and its order, the channel list with its Lightness, Saturation and Colour
  components, the colour clip, and the stretch factor taken as `exp(x) - 1`.

AfterNight's, written independently: all the C++ code - the curves planned in Float64 through one exponent or primitive
per regime, the precision work beside each regime's boundary, the inverses with the rational histogram inverse, the
compiled rows, the validity masks, the colour plans through the engine's own colour conversions, the histogram remap,
the window, its previews, charts and history. No PixInsight, PJSR or Pleiades code, interface or asset is carried.

## Where the derived code lives

- `src/AfterNightEngine/include/AfterNightEngine/Algorithms/Pointwise/Stretch.h` and
  `src/AfterNightEngine/src/algorithms/pointwise/Stretch.cpp`: both works; the `ported` records
  `siril-generalized-hyperbolic-stretch` and `cosmic-photons-generalised-hyperbolic-stretch` in
  `build/scripts/tools/dependencies.txt` keep the two copyright lines in them.
- `src/AfterNightEngine/src/backends/cpu/StretchCpu.cpp` and `src/AfterNightEngine/src/kernels/reference/AlgorithmKernels.h`:
  the compiled rows and the plans of the two curves; the Siril record keeps its line in both.
- `src/AfterNightProcesses/processes/GHTransformationProcess.h`, `GHTransformationProcess.cpp` and
  `GHTransformationProcessUiBuilder.h`: the window.
- The benchmark oracles the engine's output is held to: `src/AfterNightBench/common/AutostretchOracle.h`,
  `AutostretchOracle.cpp`, `PresentationOracle.h` and `PresentationOracle.cpp`, which restate Siril's automatic
  stretch, its zero deviation taken as 0.001 and its mirror about the highlights included; and
  `HistogramStretchOracle.h` and `HistogramStretchOracle.cpp`, which restate the script's histogram curve. Each
  carries the notice, and the record of its work keeps its copyright line in it.
- The headers of the windows that run the family: `ArcSinhStretchProcess.h`, its curve and colour mode;
  `HistogramTransformationProcess.h`, `NarrowbandPaletteComposerProcess.h`, `StarnetProcess.h` and
  `DeepSNRProcess.h`, the automatic stretch.
- The About dialog's licence page (`AboutDialog::getLicenseText`), under "Generalized Hyperbolic Stretch Provenance",
  and the user guide's pages for the Generalized Hyperbolic Transformation, ArcSinh Stretch, Histogram
  Transformation, StarNet++, DeepSNR and Narrowband Palette Composer, under `## Credits`.
