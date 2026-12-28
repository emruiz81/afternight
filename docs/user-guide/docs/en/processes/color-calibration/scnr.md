---
kind: process
menu: Process > Color Calibration > SCNR Filter
search: [green cast, remove green, green noise]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A color-calibrated RGB image with a green cast or green noise left, after every step that needs linear data.
derived: true
---
# SCNR Filter

Removes a green cast from a color image.

```figure
image: ../../assets/images/processes/color-calibration/scnr.webp
alt: >-
  The settings of the SCNR Filter: Protection Type, Amount and Preserve Lightness.
```

1. Open the SCNR Filter on your image.
2. Leave **Protection Type** at **Average Neutral**. The preview shows the image without the green.
3. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Protection Type | How the green is removed. **Average Neutral** removes the most, **Maximum Neutral** only strong green. The two masks let you choose the **Amount**. |
| Amount | How much green goes, with **Maximum Mask** and **Additive Mask**. |
| Preserve Lightness | Keeps the brightness of the image. On by default. |

## Good to know

- Calibrate the colors first. The catalog color calibrations refuse an image that SCNR has changed.
- Use it once. A second time removes green again.
- Oxygen in a nebula can be truly green. If it fades, use **Maximum Neutral**, or a mask over the nebula.

```figure
images:
  - image: ../../assets/images/processes/color-calibration/scnr-before.webp
    alt: The image before, with a green cast.
    label: Before
  - image: ../../assets/images/processes/color-calibration/scnr-after.webp
    alt: The same image without the green.
    label: After
```

Credits: adapted from [Siril](https://gitlab.com/free-astro/siril), by Cyril Richard and Vincent Hourdin for team
free-astro, under GPL-3.0-or-later.
