# Color Calibration Background Provenance

Source snapshot reviewed: 2026-12-23.

The sky level Photometric and Spectrophotometric Color Calibration neutralize, and the offsets that make it neutral,
are a derived work of Siril's photometric color calibration. The background reference and the neutralizing offsets
are Siril's; the engine's one colour-calibration apply computes them for both calibrations, and Background
Neutralization applies the same offsets to the levels it measures. This note covers that part
alone. The photometric colour model and its gain fit are AfterNight's own work, ported from no other project; the
spectrophotometric response and synthetic photometry are not part of this note either.

## Upstream Source

- Upstream work: Siril, <https://gitlab.com/free-astro/siril> (<https://siril.org>): `get_stats_coefficients` and
  `apply_photometric_color_correction` of `src/algos/photometric_cc.c`, the window's defaults
  `double t0 = -2.8, t1 = 2.0;` of `src/core/command.c`, and `#define MAD_NORM 1.4826` of `src/core/siril.h`.
- Version: commit `07d942814b1fc1052765cf18fa9c524b4e8a269c` (2026-09-25, `git describe` 1.4.0-rc1-724-g07d942814), the
  commit AfterNight's other Siril notes name. Release 1.4.2 (tag commit `051600402c52ddb92d18350f074f758e6c46a354`), the
  latest release when AfterNight's code was written, has the same arithmetic in both functions; only four of their
  logging calls differ. The code entered Siril in 2024 and is in every release from 1.3.3 on.
- Authors: Francois Meyer and team free-astro, as the file's copyright lines state. Siril's background reference is
  Adrian Knagg-Baugh's.
- Copyright, verbatim, lines 3 and 4 of `photometric_cc.c` at the commit and at 1.4.2:

  ```text
  Copyright (C) 2005-2011 Francois Meyer (dulle at free.fr)
  Copyright (C) 2012-2026 team free-astro (see more in AUTHORS file)
  ```

- Licence: the GNU General Public License, "either version 3 of the License, or (at your option) any later version"
  (GPL-3.0-or-later), lines 9 and 10 of `photometric_cc.c`. AfterNight distributes the derived files under that
  licence.

| File at `07d942814` | Git blob | SHA-256 |
|---|---|---|
| `src/algos/photometric_cc.c` | `b0284f0fe5ed44f69be100bc17f625249e2269d5` | `4d62425de4d80c46e5cab521574eb2e5f114d743a48ba4b4bd40aaf910f8d898` |
| `src/core/command.c` | `c0ae82c41dbebc987ebeeec82d0c67bdf9a869f4` | `9eba9c00facc441a585cfbdf3ec1a0fdc63ea9df5b190c96669243449aa4b7d1` |
| `src/core/siril.h` | `8a50e80bfc0c58961c8658e98ee20fc2376698e4` | `f09eeffb341cd1e739a5307b6be248dfd2aa9761645b79756a23283a3a7f22bd` |

## What is upstream's and what is AfterNight's

Upstream's:

- The background reference: per channel, the median and the median absolute deviation times 1.4826; the window from
  2.8 of those robust sigmas below the median to 2.0 above it; and the median of the samples inside the window as the
  channel's sky.
- The neutralizing apply: each channel's offset is the mean of the three skies less the channel's sky times its gain,
  and a sample becomes `sample * gain + offset`.

AfterNight's, written independently: the photometric colour model - the red and blue a star should have beside its
green as two exponentials of its Gaia BP minus RP colour, with a star of the Sun's colour as white - and its gain fit,
the clipped median of the gains the stars propose one by one; the sky brought to zero as a second background mode; the
statistics taken under the frame's validity rule and an optional mask, over a counting order-statistic; a window left
unclamped to the unit interval; the refusal of integer frames; the clipping policies and their counts; the fused,
parallel row apply; the metadata effect and transition; and one apply that the photometric and the spectrophotometric
calibration share.

## Where the derived code lives

- `src/AfterNightEngine/include/AfterNightEngine/Algorithms/Photometry/ColorCalibrationApply.h` and
  `src/AfterNightEngine/src/algorithms/photometry/ColorCalibrationApply.cpp`: `estimateColorBackground`,
  `colorCalibrationOffsets` and `applyColorCalibration`.
- `src/AfterNightEngine/include/AfterNightEngine/Algorithms/Photometry/PhotometricColorCalibration.h`,
  `src/AfterNightEngine/src/algorithms/photometry/PhotometricColorCalibration.cpp`,
  `src/AfterNightEngine/include/AfterNightEngine/Algorithms/Spectrophotometry/SpectrophotometricColorCalibration.h` and
  `src/AfterNightEngine/src/algorithms/spectrophotometry/SpectrophotometricColorCalibration.cpp`, which take the sky
  and the offsets in Siril's order.
- The `ported` record `siril-color-calibration-background` in `build/scripts/tools/dependencies.txt` keeps the copyright
  line in all six files, and `check_dependency_provenance.py` fails a file that loses it.
- The windows: `src/AfterNightProcesses/processes/PhotometricColorCalibration/PhotometricColorCalibrationProcess.h`,
  `src/AfterNightProcesses/processes/SpectrophotometricColorCalibration/SpectrophotometricColorCalibrationProcess.h`
  and `src/AfterNightProcesses/processes/BackgroundNeutralizationProcess.h`, with
  `src/AfterNightProcesses/processes/ColorToolsSupport.h` and `ColorToolsSupport.cpp`, whose `measureNeutralization`
  takes Background Neutralization's offsets from `colorCalibrationOffsets`.
- The About dialog's licence page (`AboutDialog::getLicenseText`), under "Color Calibration Background Provenance", and
  the user guide's pages, `docs/user-guide/docs/en/processes/color-calibration/photometric-cc.md`,
  `spectrophotometric-cc.md` and `background-neutralization.md`, under `## Credits`.
