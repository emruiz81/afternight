---
kind: process
menu: Process > Star Processing > Starmask Recombination
search: [put the stars back, add stars, combine starless and stars]
preview: real-time
sequences: false
masks: none
external: none
glance:
  state: >-
    A starless image and a stars image of the same stretched image, aligned and at the same stage, each processed on its
    own; a profile detected before anything cropped, resized or rotated that image.
derived: true
---
# Starmask Recombination

Puts the stars back on an image you worked on without them.

```figure
image: ../../assets/images/processes/star-operations/starmask-recombination.webp
alt: >-
  The settings of Starmask Recombination: the starless image and the stars image, the blend with its strength and edges,
  and the mask.
```

1. Open the image without stars and the image of the stars, then open Starmask Recombination.
2. Choose them in **Starless Image** and **Stars Image**.
3. Set **Blend** as the table below says.
4. Lower **Stars Strength** for fainter stars, and choose **OK**. The result opens as a new image.

| Your stars image is | Blend |
| --- | --- |
| The **Subtractive Mask** of Starnet++ | **Add** |
| The **Unscreen Star Layer** of Starnet++ | **Screen** |
| The reduced stars of Star Reduction | **Screen** |

## Settings

| Setting | What it does |
| --- | --- |
| Starless Image, Stars Image | The two images. They do not change. |
| Blend | How the stars come back. |
| Stars Strength | Lower gives fainter stars. |
| Tighten Edges | Makes halos smaller. |
| Mask, Mask Image | Brings the stars back only where the mask is white. |
| Invert | Swaps the two sides of the mask. Off by default. |

With **Mask** at **Star Profile**, a list saved by [Star Profiler](star-profiler.md) chooses the stars that come back:

| Setting | What it does |
| --- | --- |
| Path, ..., Reload stars profile file, Unload stars profile | The file of the list. |
| Stars Filter | Keeps a part of the list. |
| Show Star Profiles | Shows the stars of the list. On by default. |
| Shape, Scale Factor, Size Factor, Pixel Increase, Soften Edges | The area of each star. |

```figure
images:
  - image: ../../assets/images/processes/star-operations/starmask-recombination-before.webp
    alt: A crop at 100 % of the middle of the starless Carina image, the nebula and its dark lanes with no stars.
    label: Before
  - image: ../../assets/images/processes/star-operations/starmask-recombination-after.webp
    alt: The same crop of the new merged image, the same nebula with its field of stars back in place.
    label: After
```

Credits: the star shapes are adapted from [DeepSkyStacker](https://github.com/deepskystacker/DSS), by Luc Coiffier,
David C. Partridge and the DeepSkyStacker contributors, under the BSD 3-Clause License.
