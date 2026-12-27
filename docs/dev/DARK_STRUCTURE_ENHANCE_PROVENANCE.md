# Dark Structure Enhance Provenance

Source snapshot reviewed: 2026-12-23.

The native AfterNight Dark Structure Enhance process is a derived work of DarkStructureEnhance, a script of the
PixInsight JavaScript Runtime scripts repository. Its method - the two smoothings its mask is the difference of, the
mask's grey, rescale and denoise, and the midtones transfer applied through the mask - is the script's; the engine
computes it with its own multiscale calls.

## Upstream Source

- Upstream work: DarkStructureEnhance, `#define VERSION "1.1"`, in the PixInsight JavaScript Runtime scripts
  repository (PJSR), <https://gitlab.com/pixinsight/PJSR>.
- File: `src/scripts/misc/DarkStructureEnhance.js` at commit `d35060ca29699fc70293f7d56af50a4e48d1ab3f`
  (2019-09-30), git blob `1c43fc7a5b3d548958a4b1357d4eaa4891fa44e3`. PixInsight installs the same bytes as
  `src/scripts/misc/DarkStructureEnhance.js` of its own tree. The repository has since moved the file to
  `src/scripts/DarkStructureEnhance/DarkStructureEnhance.js` (commit `1c3c98ec43e7eb9e04ec29f1674f6a89b5397742`), in a
  folder marked as third-party, with its header, its licence notice, its constants and its version unchanged; only its
  `#feature-id` line differs.
- Authors: Carlos Sonnenstein (the original algorithm) and Oriol Lehmkuhl (the JavaScript implementation), both of the
  PixInsight Team, as the script's `#feature-info` states: "Based on an original algorithm created by Carlos
  Sonnenstein (PTeam). JavaScript/PixInsight implementation by Oriol Lehmkuhl (PTeam)."
- Copyright: `Copyright (C) 2009 Carlos Sonnenstein (PTeam) & Oriol Lehmkuhl (PTeam)`.
- Licence: the GNU General Public License, version 3 of the License, with no "or any later version" (GPL-3.0-only).
  AfterNight distributes the derived files under that licence, and states it in their SPDX lines.

## SHA-256 Hashes

| File | SHA-256 |
|---|---|
| `DarkStructureEnhance.js` (commit `d35060ca`, and the installed copy) | `86b49d20c1bf32ee032fe81539e4a953ffeda926bb367b7bcef7f663b353dae0` |

## The upstream notice, verbatim

```text
/*
   DarkStructureEnhance v1.1

   A script for enhancement of dark structures.

   Copyright (C) 2009 Carlos Sonnenstein (PTeam) & Oriol Lehmkuhl (PTeam)

   This program is free software: you can redistribute it and/or modify it
   under the terms of the GNU General Public License as published by the
   Free Software Foundation, version 3 of the License.

   This program is distributed in the hope that it will be useful, but WITHOUT
   ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
   FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
   more details.

   You should have received a copy of the GNU General Public License along with
   this program.  If not, see <http://www.gnu.org/licenses/>.
*/
```

## What is upstream's and what is AfterNight's

Upstream's: the method and its order, with its constants.

- A first smoothing removes six fine scales (`#define nStarMask 6`) and keeps the frame's large ones; a second removes
  the number of layers asked for from that result.
- The second smoothing less the frame is the mask, greyed with equal weights, rescaled to the unit interval and
  denoised by a three-layer transform over the 3x3 linear-interpolation function that drops the finest layer and
  shrinks the second with an amount of 1.00 over five iterations.
- The enhancement is a midtones transfer applied through the mask, once per iteration.
- The mapping of the amount onto the midtones, `0.5 * amount + 0.5`; the defaults - eight layers, the 5x5 B3 spline,
  an amount of 0.40 (midtones 0.70) and one iteration; the ranges - at least seven layers, an amount from 0 to 0.99
  and one to ten iterations; the names of the two scaling functions; and the option to extract the mask.

AfterNight's, written independently:

- All the C++ code. The engine composes its own calls - `smoothImageMultiscaleResidual`, `decomposeImageMultiscale`,
  `shrinkMultiscaleLayer` and `reconstructImageMultiscale` - in
  `src/AfterNightEngine/include/AfterNightEngine/Algorithms/Detail/DarkStructureEnhance.h` and
  `src/AfterNightEngine/src/algorithms/detail/DarkStructureEnhance.cpp`.
- The mask's denoise is a soft threshold at three robust sigmas, from the layer's median absolute deviation, where the
  script's transform reduces the second layer's noise with its own recursive filter.
- The smoothing runs channel by channel rather than through a luminance and chrominance split; no result is truncated
  to the unit interval between the steps; the mask is rescaled a second time after the denoise; at most ten layers are
  removed, the deepest the engine's transform holds; and a mask with no range is reported.
- The white level, the validity rule, progress, cancellation, the bounded working memory and the mask as an output of
  its own, with the preview modes, are AfterNight's.

No PixInsight, PJSR or Pleiades code, interface or asset is carried.

## Where the derived code lives

- `src/AfterNightEngine/include/AfterNightEngine/Algorithms/Detail/DarkStructureEnhance.h` and
  `src/AfterNightEngine/src/algorithms/detail/DarkStructureEnhance.cpp`: the method; the `ported` record
  `pjsr-dark-structure-enhance` in `build/scripts/tools/dependencies.txt` keeps the copyright line in both, and
  `check_dependency_provenance.py` fails either file that loses it.
- `src/AfterNightProcesses/processes/DarkStructureEnhanceProcess.h`, `DarkStructureEnhanceProcess.cpp` and
  `DarkStructureEnhanceProcessUiBuilder.h`: the window, with the script's controls, mapping, defaults and ranges.
- Each of the five files carries the notice in its module comment and states `SPDX-License-Identifier: GPL-3.0-only`,
  which `check_license_headers.py` holds.
- The About dialog's licence page (`AboutDialog::getLicenseText`), under "Dark Structure Enhance Provenance", and the
  user guide's page, `docs/user-guide/docs/en/processes/sharpening/dark-structure-enhance.md`, under `## Credits`.
