---
kind: process
menu: Process > Filters > Cosmetic Correction Filter
search: [hot pixels, cold pixels, dead pixels]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A raw or calibrated light, or a master, with isolated hot and cold pixels, before the debayer and registration. A
    stretched image is accepted too.
derived: true
---
# Cosmetic Correction Filter

Removes hot and cold pixels.

```figure
image: ../../assets/images/processes/calibration/cosmetic-correction.webp
alt: >-
  The settings of the Cosmetic Correction Filter: Hot Pixels and Cold Pixels with their thresholds, Method, Kernel Size,
  Amount and Channel.
```

1. Open the Cosmetic Correction Filter on your frame or sequence, and zoom to 100 %.
2. If hot pixels remain in the preview, lower the **Sigma** under **Hot Pixels** a little at a time.
3. Choose **Apply**.

If you calibrate with dark frames, [Image Calibration](image-calibration.md) can do this at the same time.

## Settings

| Setting | What it does |
| --- | --- |
| Hot Pixels, Cold Pixels | Which ones to remove. Both on by default. |
| Sigma | How much a pixel must stand out. Lower removes more. |
| Fraction | The same, for the **Fraction** method. |
| Method | **Sigma** spares the stars. **Fraction** also finds groups of hot pixels that touch, but can harm small stars. |
| Kernel Size | How far around a pixel it looks. Leave it at **3x3**. For groups of hot pixels, use **Fraction** with **5x5**. |
| Amount | How much of the correction to keep. |
| Channel | What to correct. |

## Good to know

- Correct a raw color frame before you debayer it. Debayering spreads each hot pixel over its neighbors.
- It does not remove satellite trails, dust shadows or amplifier glow.

```figure
images:
  - image: ../../assets/images/processes/calibration/cosmetic-correction-before.webp
    alt: The frame before, with hot pixels.
    label: Before
  - image: ../../assets/images/processes/calibration/cosmetic-correction-after.webp
    alt: The same frame without them.
    label: After
```

Credits: the median code is adapted from [RawTherapee](https://github.com/Beep6581/RawTherapee), by Flössie and Ingo
Weyrich, as [librtprocess](https://github.com/CarVac/librtprocess) carries it, under GPL-3.0-or-later.
