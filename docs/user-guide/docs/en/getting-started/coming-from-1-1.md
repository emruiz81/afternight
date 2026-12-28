---
kind: reference
search: [what's new, new features, changes, version 2, coming from 1.1, retired processes, where did it go, missing process]
---
# What's new in 2.0

AfterNight 2.0 has one window for everything. This page says what is new, and where to find what you used in 1.1.

Install it over 1.1: your settings and your recent files are kept.

## New

| What | What it does for you |
| --- | --- |
| [One window](../interface/overview.md) | Your images, your processes and the results are in one place, not in many windows. |
| Search | Press ++ctrl+k++ to find any process, command, image or setting. |
| [Image information](../interface/readout.md) | The histogram, the statistics and the position in the sky are always beside your image. |
| [History under the image](../interface/image-history.md) | Click a step to go back to it. |
| [Workspaces](../interface/workspaces.md) | Keep different sets of images apart. |
| [Projects](../interface/projects.md) | Keep the undo steps, the images you had open and your notes from one day to the next. |
| [Integration report](../processes/stacking-integration/integration-report.md) | Every stack comes with a page that tells how it went. |
| Colors and Night | Choose the colors of the window, or turn it all red to protect your night vision. |

## Where it is now

| In 1.1 | In 2.0 |
| --- | --- |
| The dashboard | **Home**, at the top left |
| The menu bar | Hidden. Press ++alt++, or choose the three dots at the top right. |
| The toolbar of an image | Under the image |
| Statistics, Histogram, FITS Header, Plate Solve | At the right of the image |
| A window for each process | A page beside the image. **Float as window** brings the window back. |
| The preview at the right, the controls at the left | The other way around |
| Image Integration's window | **Integration**, at the left |
| The Session Console | **Console**, at the bottom right |

Every key of 1.1 still works.

## Processes that are gone

Another process does the same work. Search for the old name with ++ctrl+k++ and it takes you there.

| Gone | Use instead |
| --- | --- |
| Multiscale Alpha Sharpen | [Multiscale Linear Transform](../processes/multiscale/multiscale-linear.md): raise **Bias** on the first layers. |
| Wavelet Denoise Filter | [Multiscale Linear Transform](../processes/multiscale/multiscale-linear.md): check **Noise Reduction** on the first layers. |
| Local Histogram Equalization | [CLA Histogram Equalization](../processes/sharpening/clahe.md) |
| GRAYCstoration Filter | [Non-Local Bayes Filter](../processes/noise-reduction/nl-bayes.md) |
| Patch PCA Denoise Filter | [Non-Local Bayes Filter](../processes/noise-reduction/nl-bayes.md) |
| Star Profiler v1 and v2 | [Star Profiler](../processes/star-operations/star-profiler.md) |
| Tighten Edges | [Starmask Recombination](../processes/star-operations/starmask-recombination.md): check **Tighten Edges**. |
| Profiled Starmask Recombination | [Starmask Recombination](../processes/star-operations/starmask-recombination.md): set **Mask** to **Star Profile**. |
| Starnet++ Star Mask | [Starnet++](../processes/star-operations/starnet.md): set **Output** to **Star Mask Only**. |
| Convert to FITS, for a sequence | **Image > Sequence > Convert > Convert to Image List** writes each frame as a FITS file. |

## Two things to do again

- **Star profiles.** Files saved by the old Star Profiler do not open. Detect the stars again.
- **Favorites.** A few are lost because their processes have a new name. Mark them again.
