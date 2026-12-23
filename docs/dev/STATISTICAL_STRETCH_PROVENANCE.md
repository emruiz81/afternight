# Statistical Stretch Provenance

Source snapshot reviewed: 2026-12-23.

The native AfterNight Statistical Stretch process is a derived work of the Statistical Stretch of Seti Astro Suite Pro
(SASPro) by Franklin Marek. Its black point, the curve that sends the median to the target, the highlight curve, the
normalization, and the controls with their ranges and defaults are SASPro's; the engine's statistical stretch computes
them.

## Upstream Source

- Upstream work: Seti Astro Suite Pro, <https://github.com/setiastro/setiastrosuitepro>
  (<https://www.setiastro.com>): `stretch_mono_image`, `stretch_color_image`, `_compute_blackpoint_sigma`,
  `_compute_blackpoint_sigma_per_channel`, `_robust_sigma_lower_half_fast`, `_sample_flat`,
  `_calculate_curve_points` and `apply_curves_adjustment` of `src/setiastro/saspro/imageops/stretch.py`, and the
  `StatisticalStretchDialog` of `src/setiastro/saspro/stat_stretch.py`.
- Version: 1.16.6.post2, as `pyproject.toml` states it, at commit `7b98bbb45695cebfab760e61e74e9ef8c73f0e2f`
  (2026-05-20, the merge of "post2" into `main`). It is the snapshot
  [NARROWBAND_PALETTE_COMPOSER_PROVENANCE.md](NARROWBAND_PALETTE_COMPOSER_PROVENANCE.md) hashes: its `stretch.py` and
  `pyproject.toml` hashes are of the same two blobs checked out with Windows line endings. The arithmetic of the
  stretch is unchanged in `stretch.py` from 1.15.0 (tag commit `70cb62e03d`) to the snapshot.
- Authors: Franklin Marek, the package's only author in `pyproject.toml`.
- Copyright: none stated. No file of the snapshot carries a copyright line; the `LICENSE` file is the text of the GNU
  General Public License, version 3, with its template lines unfilled. The `ported` record's marker is therefore the
  author's name, as AGENTS.md asks for a work that states no copyright line.
- Licence: `license = "GPL-3.0"` in `pyproject.toml`, with no "or later", and the GNU General Public License,
  version 3, in `LICENSE` (GPL-3.0-only). AfterNight distributes the derived files under that licence, and states it in
  their SPDX lines.

| File at `7b98bbb4` | Git blob | SHA-256 |
|---|---|---|
| `src/setiastro/saspro/imageops/stretch.py` | `af667e10e4c6deceb8d6c09975d2ad3dbc4967a9` | `d97f3908eef2115cd0a51f80e4586e13d4149e6a5de1838af2aec43065724b10` |
| `src/setiastro/saspro/stat_stretch.py` | `fc74bd0bba9f0d6f4d7b71b9a38edaa14f1b2be1` | `ac9295eaef3be10def28fb92610c65054f6cb6062f66c403aed2b3ec8831b0eb` |
| `pyproject.toml` | `b471290c9d41f8677fca1ef5b8c9f1046e7a6a0d` | `481e806a800d8e91d3d37758cccf4b1d239d11de6b5499f7da211b944509dabd` |
| `LICENSE` | `f288702d2fa16d3cdf0035b15a9fcbc552cd88e7` | `3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986` |

## What is upstream's and what is AfterNight's

Upstream's:

- The curve: a sample `v` rescaled to `r = (v - b) / (1 - b)` over the black point `b`, the divisor at least 1e-12,
  maps to `(m - 1) t r / (m (t + r - 1) - t r)`, with `m` the median rescaled the same way and `t` the target median,
  and a denominator nearer zero than 1e-12 is replaced by 1e-12.
- The black point: the median less the black point's sigma times the lower half's robust sigma, raised to the minimum
  and held at or below 0.99; the minimum itself when black clipping is off.
- The lower half's robust sigma: 1.4826 times the median absolute deviation, about their own median, of the sampled
  values at or below the sample's median, over a strided sample of at most 400,000 values.
- Linked channels measured as one set of samples and unlinked ones each on its own.
- The highlight curve: six points - zero, half the target, the target, the points a quarter and three quarters of the
  way from the target to one raised to `1 - boost` (the upper one twice), and one - read by linear interpolation.
- The normalization by the largest stretched value, and the final clamp to `[0, 1]`.
- The controls - the target median from 0.01 to 0.99 at 0.25, the linked channels, the black point's sigma from 0.5
  to 10 at 5, the switch that turns black clipping off, the normalization, the highlight curve with its boost at 0.2 -
  and the clipping figures.

AfterNight's, written independently: the engine's code - the exact minimum and median of every selected value found by
counting rather than sorting; the sample's stride rounded up, with the first selected value kept; the lower half read
whatever its size, where SASPro falls back to the whole sample's deviation below 16 values; the rescaled sample held to
the unit interval before the curve; the arithmetic in double, narrowed to the working image's representation; the
validity rule and the mask; the clip count taken while the destination is written; the analysis a preview reuses; and
the working memory bounded and taken from the engine context - and the window, its preview, its charts and its history.
SASPro's highlight compression, high-range rescale and luminance-only modes are not carried. No Python, PyQt or SASPro
asset is carried.

## Where the derived code lives

- `src/AfterNightEngine/include/AfterNightEngine/Algorithms/Pointwise/StatisticalStretch.h` and
  `src/AfterNightEngine/src/algorithms/pointwise/StatisticalStretch.cpp`: the analysis, the black points, the curve,
  the highlight curve and the normalization. The `ported` record `setiastro-statistical-stretch` in
  `build/scripts/tools/dependencies.txt` keeps the author's name in both, and `check_dependency_provenance.py` fails
  either file that loses it.
- `src/AfterNightProcesses/processes/StatisticalStretch.h`, `StatisticalStretch.cpp` and
  `StatisticalStretchUiBuilder.h`: the window, with SASPro's controls, ranges and defaults.
- `src/AfterNightBench/common/StatisticalStretchOracle.h` and `StatisticalStretchOracle.cpp`: the benchmark
  oracle the engine's output is held to, which restates the same black point, spread, curve, highlight curve -
  its upper point raised twice, as SASPro raises it - and normalization outside the engine. The record keeps the
  author's name in both as well.
- Each of the seven files carries the notice in its module comment and states
  `SPDX-License-Identifier: GPL-3.0-only`, which `check_license_headers.py` holds.
- The About dialog's licence page (`AboutDialog::getLicenseText`), under "Statistical Stretch Provenance", and the user
  guide's page, `docs/user-guide/docs/en/processes/stretching/statistical-stretch.md`, under `## Credits`.
