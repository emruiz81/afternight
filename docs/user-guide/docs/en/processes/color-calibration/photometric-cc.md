---
kind: process
menu: Process > Color Calibration > Photometric Color Calibration
search: [pcc, photometric]
preview: none
sequences: false
masks: post-blend
external: A Gaia DR3 catalog pack, downloaded once from the settings
glance:
  state: >-
    A stacked, gradient-corrected, cropped and plate-solved linear RGB master of broadband filters, before any stretch.
derived: true
---
# Photometric Color Calibration

Gives an image its true colors, from the known colors of its stars.

```figure
image: ../../assets/images/processes/color-calibration/photometric-cc.webp
alt: >-
  The settings of Photometric Color Calibration: the magnitude limit and the match radius, the background and its
  rectangle, and Show matched stars.
```

1. Open Photometric Color Calibration on your color stack, before you stretch it.
2. If a banner shows, press its button: **Plate Solve...** finds where the image is on the sky, **Configure Gaia
   Catalog...** installs the star catalog. You install the catalog once.
3. Choose **Apply**.

Circles mark the stars it used.

## Settings

| Setting | What it does |
| --- | --- |
| Magnitude limit | How faint the stars may be. Raise it if too few stars are found. |
| Match radius (arcsec) | How far a star may lie from its place in the catalog. |
| Apply background neutralization | Also makes the sky neutral. On by default. |
| Background ROI Override | Measures the sky inside a rectangle only. Use it when a nebula fills the frame. Off by default. |
| Left, Top, Width, Height | The place and the size of the rectangle, in pixels. |
| From Selection | Draws the rectangle with the mouse. |
| Show matched stars | Shows the circles. On by default. |

## Good to know

- It is for ordinary red, green and blue filters or a color camera, not for narrowband images.
- Remove the gradient and crop the ragged edges first.
- Run it once. To try other settings, press ++ctrl+z++ first.
- Debayer a raw color frame first.
- If you know your camera and your filters, [Spectrophotometric Color Calibration](spectrophotometric-cc.md) is more
  exact. Use one or the other, not both.

```figure
images:
  - image: ../../assets/images/processes/color-calibration/photometric-cc-before.webp
    alt: The stack before, with a color cast.
    label: Before
  - image: ../../assets/images/processes/color-calibration/photometric-cc-after.webp
    alt: The same stack with the true colors of its stars.
    label: After
```

Credits: star data from [Gaia Data Release 3](https://www.cosmos.esa.int/gaia), by ESA/Gaia/DPAC. The neutral sky is
adapted from [Siril](https://gitlab.com/free-astro/siril), by Francois Meyer and team free-astro, under
GPL-3.0-or-later.
