---
kind: process
menu: Process > Mask Generation > Star Mask
search: [mask stars, protect stars]
preview: real-time
sequences: true
masks: none
external: none
glance:
  state: >-
    A calibrated linear image, debayered and without strong gradients, whose stars are to be protected or treated apart
    from the rest.
derived: true
---
# Star Mask

Makes a mask of the stars, so the next process changes the stars only, or everything but them.

```figure
image: ../../assets/images/processes/star-operations/star-mask.webp
alt: >-
  The settings of Star Mask: the star detection, with its radius, threshold, amplitude and roundness, and the profile
  type.
```

1. Open Star Mask on your stack, before you stretch it.
2. Look at the preview. Raise **Radius** for large stars. Lower **Threshold** if faint stars are missing, or raise it if
   noise is marked as stars.
3. Raise **Size Factor** until the white areas cover the stars.
4. Choose **Apply**. The mask opens as a new image.
5. On the image to protect, choose **Image > Mask > Select Mask** and pick the mask.

White is where the next process works. To protect the stars instead, invert the mask: see
[Masks](../../interface/masks.md).

## Settings

### Finding the stars

| Setting | What it does |
| --- | --- |
| Radius | About half the width of the stars, in pixels. |
| Threshold | How much a star must stand out from the sky. Lower finds fainter ones. |
| Amplitude Range | Keeps only stars of some brightness, between **Minimum** and **Maximum**. Off by default. |
| Minimum, Maximum | The limits of the ranges beside them. |
| Roundness Threshold | How round a star must be. Lower it if your stars are trailed. |
| Roundness Range | Also leaves out stars that are too round. Off by default. |
| Convergence | Tries harder on difficult stars. |
| Relax PSF Checks | Accepts stars with an odd shape, and more noise. Off by default. |
| Profile Type, Minimum Beta | The star shape it looks for. **Gaussian** suits most images. |
| Use Lightness | Looks at the brightness of a color image, not at its green. Off by default. |

### Drawing the mask

| Setting | What it does |
| --- | --- |
| Shaped Areas | Draws soft discs. Unchecked, it draws hard ellipses. On by default. |
| Size Factor | How large a disc is for its star. |
| Pixel Increase | Makes every disc larger by this many pixels, to cover halos. |
| Min Size, Max Size | Leaves out stars that are smaller or larger. |
| Star Shape | How the edge of a disc fades. |

## Good to know

- Remove the gradient and the hot pixels first.
- To cover whole stars with their halos, start with a **Size Factor** of 1.
- If parts of the nebula are marked, raise **Threshold** and **Min Size**.

```figure
images:
  - image: ../../assets/images/processes/star-operations/star-mask-before.webp
    alt: The stack before, with its stars.
    label: Before
  - image: ../../assets/images/processes/star-operations/star-mask-after.webp
    alt: The mask, white on the stars and black elsewhere.
    label: After
```

Credits: the star detection is adapted from [Siril](https://gitlab.com/free-astro/siril), by Francois Meyer and team
free-astro, under GPL-3.0-or-later, and the star shapes from [DeepSkyStacker](https://github.com/deepskystacker/DSS), by
Luc Coiffier and the DeepSkyStacker contributors, under the BSD 3-Clause License.
