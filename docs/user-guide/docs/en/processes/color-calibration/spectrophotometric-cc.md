---
kind: process
menu: Process > Color Calibration > Spectrophotometric Color Calibration
search: [spcc, gaia, spectrophotometric]
preview: none
sequences: true
masks: post-blend
external: A Gaia DR3 XP spectra catalog and camera response curves, downloaded from the settings or when a run needs them
glance:
  state: >-
    A stacked, gradient-corrected and plate-solved linear RGB master of broadband filters, before any stretch and before
    any other color calibration.
derived: true
---
# Spectrophotometric Color Calibration

Gives an image its true colors, from the spectra of its stars and the response of your camera and filters.

```figure
image: ../../assets/images/processes/color-calibration/spectrophotometric-cc.png
alt: >-
  The settings of Spectrophotometric Color Calibration: the readiness banner, the sensor, its filters and the white
  reference, the catalog, and the star detection and fit settings.
```

1. Open Spectrophotometric Color Calibration on your color stack, before you stretch it.
2. If a banner shows, press its button. It names what is missing.
3. Choose your camera's **Sensor** and the filters you used.
4. Choose **Apply**.

The first run downloads the star data it needs, so it takes longer. If the image has no plate solution, run [Plate
Solve](../registration-alignment/plate-solving.md) first.

## Settings

### Camera and filters

| Setting | What it does |
| --- | --- |
| Sensor | The sensor of your camera. The filter boxes below change with it. |
| Red filter, Green filter, Blue filter | The filters of a mono camera. |
| OSC filter | A filter in front of a color camera, if you used one. |
| DSLR LPF | The filter built into a DSLR, if yours still has it. |
| Response profile | A camera and its filters as one ready choice, when the data offers it. |
| White reference | What counts as white. Choosing the sensor fills it in, and that suits most images. |

### Star data

| Setting | What it does |
| --- | --- |
| Open Catalogs & Data... | Opens the settings where the star data is installed. |
| Download Offline Catalog | Goes to the download of the whole catalog, to work without a network. |
| Download Needed Region | Goes to the download of the part your image needs. |
| Download Response Profiles | Downloads the list of cameras and filters. |
| Assign Image State | Tells AfterNight that the image is not stretched, when its file does not say. |

### Stars and fit

The defaults suit most images.

| Setting | What it does |
| --- | --- |
| Choose magnitude limit automatically | Finds how faint the stars must be. On by default. |
| Magnitude cap | The faintest stars to use. |
| Match radius (arcsec) | How far a star may lie from its place in the catalog. |
| Max detected stars | How many stars to use, the brightest first. |
| Detected star SNR | How clearly a star must stand out. |
| Max residual (px), Max residual (arcsec) | How exact the plate solution must be. |
| Minimum samples | The fewest stars that will do. |
| FWHM aperture scale | How wide around each star its light is measured. |
| Annulus sigma clip | How strictly neighbors are left out of the sky around a star. |
| Outlier policy, Fit outlier sigma, Fit iterations | How stars with odd colors are left out. |
| Apply background neutralization | Also makes the sky neutral. On by default. |

## Good to know

- Choose the camera and the filters you really used. A wrong choice gives wrong colors without a warning.
- It is for ordinary red, green and blue filters or a color camera, not for narrowband images.
- It refuses an image that is already color calibrated. Press ++ctrl+z++ first.
- When a nebula fills the frame, uncheck **Apply background neutralization** and use [Background
  Neutralization](background-neutralization.md) on a patch of empty sky.
- Too few stars? Uncheck the automatic limit and raise **Magnitude cap**.

```figure
images:
  - image: ../../assets/images/processes/color-calibration/spectrophotometric-cc-before.webp
    alt: The stack before, with a color cast.
    label: Before
  - image: ../../assets/images/processes/color-calibration/spectrophotometric-cc-after.webp
    alt: The same stack with the true colors of its stars.
    label: After
```

Credits: star data from [Gaia Data Release 3](https://www.cosmos.esa.int/gaia), by ESA/Gaia/DPAC. The camera and filter
data are from the [Siril SPCC Database](https://gitlab.com/free-astro/siril-spcc-database), by its contributors, under
GPL-3.0. The neutral sky is adapted from [Siril](https://gitlab.com/free-astro/siril), by Francois Meyer and team
free-astro, under GPL-3.0-or-later.
