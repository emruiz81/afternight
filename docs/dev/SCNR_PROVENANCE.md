# SCNR Provenance

Source snapshot reviewed: 2026-12-23.

The native AfterNight SCNR process is a derived work of the SCNR of Siril. Its four green ceilings, the amount of its
two mask methods and the order in which it keeps lightness are Siril's; the engine's chromatic noise reduction computes
them. The method itself - subtractive chromatic noise reduction with its four protection methods - is the one
PixInsight's SCNR documentation describes, which is prose rather than code.

## Upstream Source

- Upstream work: Siril, <https://gitlab.com/free-astro/siril> (<https://siril.org>): `scnr()` of
  `src/filters/scnr.c` and the `scnr_type` enumeration of `src/filters/scnr.h`.
- Version: commit `0f6fe646298d29651a2c11eaed2cb6a11d957006` (2023-01-16, "Improving post-processing commands",
  `git describe` 1.0.0-1008-g0f6fe6462), which named the methods and counted the samples above one. The first release
  with the same arithmetic is 1.2.0-beta1 (tag commit `f3611ada24853cb3870b604621b355d70d06719d`); Siril 1.0.6 numbered
  its methods instead and did not count.
- Authors: Francois Meyer and team free-astro, as the file's copyright lines state. Siril's SCNR was written by Cyril
  Richard and reworked by Vincent Hourdin.
- Copyright, verbatim, lines 3 and 4 of `scnr.c`:

  ```text
  Copyright (C) 2005-2011 Francois Meyer (dulle at free.fr)
  Copyright (C) 2012-2023 team free-astro (see more in AUTHORS file)
  ```

  `scnr.h` states no notice.
- Licence: the GNU General Public License, "either version 3 of the License, or (at your option) any later version"
  (GPL-3.0-or-later), lines 9 and 10 of `scnr.c`. AfterNight distributes the derived files under that licence.

| File at `0f6fe6462` | Git blob | SHA-256 |
|---|---|---|
| `src/filters/scnr.c` | `4e239b2c947c210ce41f704efeb1f15afa2680fc` | `e8586e2e3d0371e5831ec57ba778ad0b1964987da4cf3b0fb52195af9ae06786` |
| `src/filters/scnr.h` | `ac9a2aa7708d893cbe0899fc31dc00b8063481e3` | `6e4c26d77ee1e0807c72ed35796af83c3688e905bd2b247ba69233a5a8f02981` |

## What is upstream's and what is AfterNight's

Upstream's:

- The four ceilings and their order: Average Neutral holds green at or below the mean of red and blue; Maximum Neutral
  at or below the larger of them; Maximum Mask and Additive Mask take the larger of red and blue, or their sum clipped
  at one, as a mask `m` and write `green * ((1 - amount) * (1 - m) + m)`. The amount is read by the two mask methods
  only.
- Lightness kept by saving the pixel's L*, suppressing green, taking the result's Lab, putting the saved L* back and
  returning to RGB.
- The clamp of the result.

AfterNight's, written independently: the engine's code, rewritten from the first port - Lab planned once under the
image's white point through the engine's colour plans, the white level, the compiled rows of the two neutral ceilings,
which store the scalar row's bits, the validity rule and the mask, the planes gathered and scattered, and the count of
what changed - and the window, its preview, its labels and its history.

The arithmetic today's code keeps is also the published SCNR's; the credit is due because AfterNight's first form of
this code was a port of Siril's, and a notice travels with the logic through a rewrite.

## Where the derived code lives

- `src/AfterNightEngine/include/AfterNightEngine/Algorithms/NoiseReduction/NoiseReduction.h` and
  `src/AfterNightEngine/src/algorithms/noisereduction/NoiseReduction.cpp`: `reduceImageChromaticNoise` and its
  ceilings; `src/AfterNightEngine/src/backends/cpu/SimdKernelTables.cpp` and
  `src/AfterNightEngine/src/kernels/reference/AlgorithmKernels.h`: the compiled row of the two neutral ceilings and its
  contract. The `ported` record `siril-scnr` in `build/scripts/tools/dependencies.txt` keeps the copyright line in all
  four, and `check_dependency_provenance.py` fails a file that loses it.
- `src/AfterNightBench/common/NoiseReductionOracle.h` and `NoiseReductionOracle.cpp`: the benchmark's
  average-neutral oracle, `computeAverageNeutralOracle`, which restates the Average Neutral ceiling; the record
  keeps the copyright line in both, and the other oracles there are AfterNight's own.
- `src/AfterNightProcesses/processes/SCNRProcess.h`, `SCNRProcess.cpp` and `SCNRProcessUiBuilder.h`, the window, and
  `src/AfterNightProcesses/processes/ColorToolsSupport.h` and `ColorToolsSupport.cpp`, which list the methods and run
  the suppression.
- The About dialog's licence page (`AboutDialog::getLicenseText`), under "SCNR Provenance", and the user guide's page,
  `docs/user-guide/docs/en/processes/color-calibration/scnr.md`, under `## Credits`.
