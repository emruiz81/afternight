---
kind: process
menu: Process > Intensity Transformations > Generalized Hyperbolic Transformation
search: [ghs, hyperbolic stretch, stretch]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A calibrated linear master, mono or RGB, after gradient removal, color calibration and every measurement,
    deconvolution or noise reduction that needs linear data.
derived: true
---
# Generalized Hyperbolic Transformation

Stretches a dark stack with full control: you choose the tones that gain contrast and the ones to protect.

```figure
image: ../../assets/images/processes/stretching/gh-transformation.webp
alt: >-
  The settings of Generalized Hyperbolic Transformation: the histogram of the result above the one of the image with its
  three handles, then the channel, the type of transformation and the sliders of the stretch.
```

1. Open Generalized Hyperbolic Transformation on your image. In the lower histogram the image is a thin peak at the
   left.
2. Drag the middle handle under the peak, or type **Symmetry point (SP)**.
3. Raise **Stretch factor (ln(D+1))** until the faint parts show in the preview.
4. Raise **Local intensity (b)** if the stars get too bright.
5. Choose **Apply**.

For a quick result, set **Transformation type** to **STF Transformation**: it chooses everything by itself.

## Settings

| Setting | What it does |
| --- | --- |
| Channel | What to stretch. **RGB** suits most images. **Color** keeps the colors of the stars better. |
| Color clip | With **Color**, what happens to stars that get too bright. **Rescale** keeps their color. |
| Luminance coeffs, R/G/B | With **Color**, how much each color counts toward the brightness. |
| Transformation type | The kind of stretch. **Generalized Hyperbolic** is the one described here. |
| Invert | Applies the opposite of the stretch. Off by default. |
| Linked STF | With **STF Transformation**, gives all colors the same stretch. Off by default. |
| Stretch factor (ln(D+1)) | How strong the stretch is. |
| Local intensity (b) | Higher puts more of the contrast near the symmetry point and keeps bright stars from turning white. |
| Symmetry point (SP) | The tones that gain the most contrast. |
| Protect shadows (LP) | Tones below it change less. Raise it if the dark parts turn flat. |
| Protect highlights (HP) | Tones above it change less. Lower it if star cores turn flat. |
| Black point (BP), White point (WP) | With **Linear Stretch**, what turns black and what turns white. |
| Pick from image point, Pick from image area, Pick from histogram point | Sets the symmetry point from where you click or drag. Click the button again to stop. |

## Good to know

- If a slider does nothing, raise **Stretch factor (ln(D+1))** first: at 0 there is no stretch.
- If bright stars lose their color, set **Channel** to **Color** and **Color clip** to **Rescale**.
- Remove the gradient and calibrate the colors first.

```figure
images:
  - image: ../../assets/images/processes/stretching/gh-transformation-before.webp
    alt: The stack before the stretch, black but for the brightest stars.
    label: Before
  - image: ../../assets/images/processes/stretching/gh-transformation-after.webp
    alt: The same stack after the stretch, with small stars and a clear nebula.
    label: After
```

Credits: adapted from [GeneralisedHyperbolicStretch](https://github.com/mikec1485/GHS), by Mike Cranfield with equations
by David Payne, under GPL-3.0, and from [Siril](https://siril.org), by Francois Meyer and team free-astro, under
GPL-3.0-or-later.
