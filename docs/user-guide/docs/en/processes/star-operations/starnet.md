---
kind: process
menu: Process > Star Processing > Starnet++
search: [remove stars, star removal, starless, starnet2]
preview: none
sequences: true
masks: none
external: The StarNet2 command-line tool, 2.5.3 or newer, with its ONNX model, installed separately
glance:
  state: >-
    A stacked master, linear with Pre-Stretch linear image checked, or stretched with it off. Star Reduction and
    Starmask Recombination need a starless image of the stretched image.
derived: true
---
# Starnet++

Removes the stars from an image, with a separate free program that you install.

```figure
image: ../../assets/images/processes/star-operations/starnet.webp
alt: >-
  The settings of Starnet++: the line that says whether the program is ready, Configure, the options, the outputs, the
  stride and the weights, and the star mask settings.
```

Do this once:

1. Download [StarNet2](https://starnetastro.com/cli-tools/starnet/) and unpack it.
2. In AfterNight, open **Edit > Settings...**, go to **External Tools** and choose **Detect** beside **StarNet2:**, or
   browse to the program.

Then, for each image:

1. Open Starnet++ on your image.
2. Check **Pre-Stretch linear image** if the image is not stretched yet.
3. Choose **OK**. The image without stars and an image of the stars open as new ones.

Work on the two apart, then join them with [Starmask Recombination](starmask-recombination.md).

## Settings

| Setting | What it does |
| --- | --- |
| Pre-Stretch linear image | Shows the program a stretched copy. Off by default. |
| Upsample x2 | Helps with very small stars, and is slower. Off by default. |
| Highlight protection | Keeps very bright areas as they are. On by default. |
| Generate Stars Output | Also makes an image of the stars. On by default. |
| Output | **Subtractive Mask** gives stars to add back. **Unscreen Star Layer** gives stars to screen back. |
| Stride | How closely the pieces it works on overlap. **Wide-field (384)** is quicker. |
| Weights, Browse | Another model for the program. Leave it empty. |
| Configure | Opens the settings where the program is set up. |

To turn the image of the stars into a mask:

| Setting | What it does |
| --- | --- |
| Shape Star Mask | Makes it gray. Off by default. |
| Binary Mask | Makes it black and white. Off by default. |
| Lower limit, Upper limit | How bright a star must be to turn white. |
| Smoothness | Softens the edges. |

## Good to know

- There is no preview. Look at the result at 100 %: small bright knots of a nebula can vanish with the stars.
- The image must be at least 512 pixels on each side.
- StarNet2 has its own license: read `LICENSE.txt` in its folder.

```figure
images:
  - image: ../../assets/images/processes/star-operations/starnet-before.webp
    alt: The image before, with its stars.
    label: Before
  - image: ../../assets/images/processes/star-operations/starnet-after.webp
    alt: The same image without them.
    label: After
```

Credits: [StarNet2](https://starnetastro.com/cli-tools/starnet/) is by Mikita Misiura, under its own license; AfterNight
does not include it. The stretch is adapted from [Siril](https://gitlab.com/free-astro/siril), by Francois Meyer and
team free-astro, under GPL-3.0-or-later.
