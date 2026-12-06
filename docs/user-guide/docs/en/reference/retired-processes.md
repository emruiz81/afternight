---
kind: reference
summary: >-
  The processes AfterNight 2.0 no longer offers, the process that does each one's work now, and the settings to start
  from with it.
---
# Processes Retired In 2.0

AfterNight 2.0 left out the processes whose work another process does. The table names each one as its menu named it,
the process to use instead and where to start with it, in the order of the menus they stood in. Type a retired name in
the [command palette](../interface/command-palette.md): it lists the process that does that work now.

## Retired processes and their replacements

| Retired | Use instead | Where to start |
| --- | --- | --- |
| Multiscale Alpha Sharpen | [Multiscale Linear Transform](../processes/multiscale/multiscale-linear.md) | A positive **Bias** on the two or three finest layers, with **Deringing** ticked |
| Local Histogram Equalization | [CLAHE](../processes/sharpening/clahe.md) | Its defaults |
| GRAYCstoration Filter | [NL-Bayes](../processes/noise-reduction/nl-bayes.md), or [Total Variation Denoise](../processes/noise-reduction/total-variation-denoise.md) for a flat smoothing that keeps edges | Their defaults |
| Patch PCA Denoise Filter | [NL-Bayes](../processes/noise-reduction/nl-bayes.md) | **Automatic Sigma Estimation** ticked |
| Wavelet Denoise Filter | [Multiscale Linear Transform](../processes/multiscale/multiscale-linear.md) | **Noise Reduction** ticked on the finest layers |

## What changes for a saved setting

A retired process leaves no setting behind: a favourite or a recent process that names it is dropped from those lists
without a message. An image a retired process changed keeps that step in its [history](glossary.md#history), under the
retired name.
