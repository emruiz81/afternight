---
kind: reference
summary: >-
  The processes AfterNight 2.0 no longer offers, the process that does each one's work now, and the settings to start
  from with it.
---
# Processes Retired In 2.0

AfterNight 2.0 left out the processes whose work another process does. The table names each one as its menu named it,
the process to use instead and where to start with it, in the order of the menus they stood in. Type a retired name in
the [command palette](../interface/command-palette.md): it lists the process that does that work now. Two of them
made or painted a star [mask](glossary.md#mask); that is now an option of the process that covers each.

## Retired processes and their replacements

| Retired | Use instead | Where to start |
| --- | --- | --- |
| Multiscale Alpha Sharpen | [Multiscale Linear Transform](../processes/multiscale/multiscale-linear.md) | A positive **Bias** on the two or three finest layers, with **Deringing** ticked |
| Local Histogram Equalization | [CLAHE](../processes/sharpening/clahe.md) | Its defaults |
| GRAYCstoration Filter | [NL-Bayes](../processes/noise-reduction/nl-bayes.md), or [Total Variation Denoise](../processes/noise-reduction/total-variation-denoise.md) for a flat smoothing that keeps edges | Their defaults |
| Patch PCA Denoise Filter | [NL-Bayes](../processes/noise-reduction/nl-bayes.md) | **Automatic Sigma Estimation** ticked |
| Wavelet Denoise Filter | [Multiscale Linear Transform](../processes/multiscale/multiscale-linear.md) | **Noise Reduction** ticked on the finest layers |
| Star Profiler v1 | [Star Profiler](../processes/registration-alignment/star-profiler.md) | Its defaults, then the **FWHM** range of its **Stars Filter** where v1's **Min Size** and **Max Size** kept stars by width |
| Tighten Edges | [Starmask Recombination](../processes/star-operations/starmask-recombination.md) | **Tighten Edges** on the stars image as you put it back |
| Profiled Starmask Recombination | [Starmask Recombination](../processes/star-operations/starmask-recombination.md) | **Mask** at **Star Profile**, the profile's settings at their defaults |
| Starnet++ Star Mask | [Starnet++](../processes/star-operations/starnet.md) | **Output** at **Star Mask Only**, with **Shape Star Mask** for a gray or black and white mask |

A [sequence](glossary.md#sequence) command is gone too: **Convert to FITS**, of **Image > Sequence > Convert**. It
converted nothing, because AfterNight writes no [FITS](glossary.md#fits) sequence container. To have a sequence's
frames as FITS files, choose [**Convert to Image List**](../processes/utility/non-interactive-processes.md), which
writes each frame as a FITS file of its own.

## What changes for a saved setting

A retired process leaves no setting behind: a favourite or a recent process that names it is dropped from those lists
without a message. An image a retired process changed keeps that step in its [history](glossary.md#history), under the
retired name.

A star profile Star Profiler v1 saved, an `.anspv1` file, is read by no process: Star Profiler and Starmask
Recombination refuse it. Detect the stars again with Star Profiler and save the profile as an `.anstars` file.
