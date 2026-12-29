---
kind: process
menu:
  - Process > Star Processing > Star Profiler
search: [fwhm, psf, star size, eccentricity]
preview: none
sequences: false
masks: none
external: An installed Gaia catalog, optional, for the catalog matches
glance:
  state: >-
    A calibrated linear image to measure widths and shapes. The stretched image itself for a profile that Starmask
    Recombination uses on that image.
derived: true
controls_ignore:
  - label: "0"
    object: zoomDetectedStars
    reason: >-
      The zoom box beside Center Selected Star, shown as x2.00, which the inventory names after the count to its left.
---
# Star Profiler

Finds the stars of an image and measures their size and shape.

```figure
image: ../../assets/images/processes/star-operations/star-profiler.png
alt: >-
  The settings of Star Profiler: the summary, the table of stars with its buttons, and the star detection.
```

1. Open Star Profiler on your stack, before you stretch it.
2. Choose **Detect Stars**.
3. Read the line above the table. **FWHM** is the size of the stars: smaller is sharper. An **Eccentricity** near 0
   means round stars.
4. Click a star in the image or in the table to find it in the other.

Your image does not change.

## Settings

### The stars

| Setting | What it does |
| --- | --- |
| Load Profile, Save Profile | Opens a saved list of stars, or saves this one. |
| Stars Filter | Keeps a part of the list, by brightness or by size. |
| Create Mask | Makes a mask of the stars in the list. |
| Remove selected star, Clear | Removes one star, or all of them. |
| Center Selected Star | Moves the image to the star you select. Off by default. |
| Reset | Puts the settings below back to their defaults. |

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

## Good to know

- Measure before the stretch: a stretch makes stars look larger.
- With a plate solution, sizes are also in arcseconds, and each star has its place on the sky.
- Closing the page discards the list. Save it first if you need it.
- A saved list fits its own image only. After a crop or a resize, detect the stars again.

Credits: the star detection is adapted from [Siril](https://gitlab.com/free-astro/siril), by Francois Meyer and team
free-astro, under GPL-3.0-or-later, and the star shapes from [DeepSkyStacker](https://github.com/deepskystacker/DSS), by
Luc Coiffier and the DeepSkyStacker contributors, under the BSD 3-Clause License. Star data from [Gaia Data Release
3](https://www.cosmos.esa.int/gaia), by ESA/Gaia/DPAC.
