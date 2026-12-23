# Star Reduction Provenance

Source snapshot reviewed: 2026-12-23.

The native AfterNight Star Reduction process is a derived work of StarReduction, a PixInsight script of Cosmic Photons
by Mike Cranfield that implements Bill Blanshan's star reduction methods. Its four reduction equations, their
strengths, the small-star protection mask and the extraction of the reduced stars are the script's; the engine
computes them.

## Source Snapshot

- Upstream work: StarReduction, `#define VERSION "2.1"`, a PixInsight script of Cosmic Photons,
  <https://cosmicphotons.com/scripts/>, distributed through the Cosmic Photons PixInsight update repository rather
  than a public source repository.
- Local source path: `C:\Program Files\PixInsight\src\scripts\CosmicPhotons\StarReduction`.
- Files: `StarReduction.js`, `lib/StarReductionEngine.js` (the methods, the defaults, the protection mask's
  expressions and the reduction equations) and `lib/StarReductionDialog.js` (the controls and the extraction of the
  reduced stars with its reverse stretch).
- Signature metadata: `StarReduction.xsgn`, script id `StarReduction`, developer id `Mike Cranfield`, creation time
  `2026-05-18T15:07:28.543Z`.
- The port was made from an earlier release of the script - its history records 2.0, "Update to run on V8 runtime",
  and 2.1, "Bug fix" - and every expression the engine carries is in 2.1, the copy hashed here.
- Authors: Mike Cranfield (the script) and Bill Blanshan (the methodology). The header reads "Script coding by Mike
  Cranfield." and "Methodology by Bill Blanchan.", and its `#feature-info` spells the name Blanshan.
- Copyright, verbatim: `Copyright (C) 2023-2026 Mike Cranfield` (line 7 of `StarReduction.js`) and
  `Copyright (C) 2023-2026  Mike Cranfield`, with two spaces, in `lib/StarReductionEngine.js`.
- Licence: the GNU General Public License, "version 3 of the License", with no later version (GPL-3.0-only), in every
  file. AfterNight distributes the derived files under that licence, and states it in their SPDX lines.

## SHA-256 Hashes

| File | SHA-256 |
|---|---|
| `StarReduction.js` | `276545dacb8135c98ec95dc4c71fc26a7f27bedbb280229dc0d60acaff06e855` |
| `StarReduction.xsgn` | `b5dc814c8ea71e59fd4f02a5f522c7364da00913c71faab44ac8ce60cc386a65` |
| `lib/ControlPreview.js` | `7a8bc200dcd16c81d5e9d4d4614c345778b0a29991102f2ea89b2edb3ceb1729` |
| `lib/StarReductionDialog.js` | `83a092d734a508e2b892c8dc335c75134b710062f60756617547aedf4ca87033` |
| `lib/StarReductionEngine.js` | `5faa42002e2abb49e07c0f92ed32318717f4f47e9099a385d7bcc0630722e022` |
| `lib/StarlessDialog.js` | `909c3d4d962c794b43862147d90444002de15966a5c27c6ab3775ef5e0d3f7e4` |
| `lib/Utilities.js` | `61cb53fbe9dec6be5dd99ee0a12450800869b92133ef1ca8378bc5646c1062a0` |

## What is upstream's and what is AfterNight's

Upstream's:

- The four methods and their order - Transfer, Halo, Star and Lightness - with Star the default, and the three
  strengths - Strong, Moderate and Soft - with Strong the default; one iteration and a stretch factor of 0.2 by
  default, and the rule of one to three iterations.
- The equations, for a target `t`, a starless `s` and the midtones transfer `M` at `1 - stretchFactor`: Transfer
  `1 - (1 - M(t)) / (1 - M(s)) * (1 - s)`; Halo, the target less half of `(1 + t)` times the difference of the linear
  and the stretched ratios times `(1 - s / 2)`; Star, `t * t + (1 - t) * s` iterated; Lightness, the same blend weighed
  by the target's CIE L*; and the Moderate and Soft forms that soften Star's result.
- The small-star protection mask: the grey mean, a rescale from -0.001 to 1.001, the ratio of the target to the
  starless after an unscreen, a circular median of 11 rescaled to [0, 0.95], the midtones transfer at 0.3 of the
  absolute difference rescaled to [0, 0.75], the mean with a circular dilation of 3, and an inverted box smoothing,
  `~bconv($T,3)`.
- The extraction of the reduced stars, `(r - s) / (1 - s)`, and its reverse stretch.
- The controls and their labels.

AfterNight's, written independently: all the C++ code - a planned engine interface that checks the images' description
and returns typed failures, denominators guarded at 1e-12, the result clamped with a count of what was clamped, a
block path of 256 samples that matches the scalar path bit for bit, parallel rows and cancellation, working planes
taken from the engine context, the frame's edge replicated by each neighbourhood stage, the metadata transitions, the
lightness read from a stated RGB encoding (sRGB and D65 by default), and the reverse stretch taken from the
reduction's own stretch factor where the script measures one from the starless image - and the window, its starless
generation, preview and history. No PixInsight, PJSR or Pleiades code, interface or asset is carried.

One constant of the mask departs from the script: the engine smooths over a box of seven by seven pixels, reading the
3 of `bconv($T,3)` as a radius, while it reads the 11 of the median and the 3 of the dilation as diameters. Read as a
diameter like the other two, the script's box is three by three pixels.

## Where the derived code lives

- `src/AfterNightEngine/include/AfterNightEngine/Algorithms/Stars/StarReduction.h` and
  `src/AfterNightEngine/src/algorithms/stars/StarReduction.cpp`: the equations, the mask and the extraction; the
  `ported` record `cosmic-photons-star-reduction` in `build/scripts/tools/dependencies.txt` keeps the copyright line in
  both, and `check_dependency_provenance.py` fails either file that loses it.
- `src/AfterNightProcesses/processes/StarReductionProcess.h`, `StarReductionProcess.cpp` and
  `StarReductionProcessUiBuilder.h`: the window, with the script's controls, labels and defaults.
- Each of the five files carries the notice in its module comment and states `SPDX-License-Identifier: GPL-3.0-only`,
  which `check_license_headers.py` holds.
- The About dialog's licence page (`AboutDialog::getLicenseText`), under "Star Reduction Provenance", and the user
  guide's page, `docs/user-guide/docs/en/processes/star-operations/star-reduction.md`, under `## Credits`.
