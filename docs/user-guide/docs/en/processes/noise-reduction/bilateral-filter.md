---
kind: process
menu: Process > Filters > Bilateral Filter
search: [smooth, reduce noise]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A calibrated and stacked linear master, after gradient removal and color calibration, with its hot pixels already
    removed.
derived: false
---
# Bilateral Filter

Smooths the noise and keeps the edges of stars and nebulae.

```figure
image: ../../assets/images/processes/noise-reduction/bilateral-filter.webp
alt: >-
  The settings of the Bilateral Filter: Diameter, Sigma Space, Sigma Color with From the image, Amount and Channel.
```

1. Open the Bilateral Filter on your stack, before you stretch it, and zoom to 100 %.
2. Leave **From the image** checked: AfterNight measures the noise and sets the strength.
3. If some grain remains, raise **Sigma Color** a little.
4. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Diameter | How far around each pixel it looks. Raise it to 7 or 9 for coarse grain. |
| Sigma Space | How much the farther pixels count. |
| Sigma Color | How strong the smoothing is. Too high blurs faint stars. |
| From the image | Sets **Sigma Color** from the noise of the image. On by default. |
| Amount | How much of the effect to keep. |
| Channel | What to smooth. |

## Good to know

- Remove hot pixels first: this filter keeps them, as it keeps stars. Use the [Cosmetic Correction
  Filter](../calibration/cosmetic-correction.md).
- If faint detail looks flat, lower **Amount**.

```figure
images:
  - image: ../../assets/images/processes/noise-reduction/noise-crop-before.webp
    alt: The background before, with grain.
    label: Before
  - image: ../../assets/images/processes/noise-reduction/bilateral-filter-after.webp
    alt: The same background, smoother, with its stars as sharp as before.
    label: After
```
