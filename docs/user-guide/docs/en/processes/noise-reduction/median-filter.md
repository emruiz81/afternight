---
kind: process
menu: Process > Filters > Median Filter
search: [remove specks, smooth]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    An image, linear or stretched, with hot or cold pixels or other specks that calibration and Cosmetic Correction
    left, or a mask to clean of specks.
derived: true
---
# Median Filter

Removes small bright or dark specks.

```figure
image: ../../assets/images/processes/noise-reduction/median-filter.webp
alt: >-
  The settings of the Median Filter: Kernel Size, Iterations, Modulation and Channel.
```

1. Open the Median Filter on your image, and zoom to 100 %.
2. Leave **Kernel Size** at **3x3**. Choose **5x5** only if larger specks remain.
3. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Kernel Size | The size of the specks to remove. Larger also removes small stars. |
| Iterations | Repeats the filter. |
| Modulation | How much of the effect to keep. Lower it if faint stars fade. |
| Channel | What to change. |

## Good to know

- It removes small stars along with the specks. Protect them with a mask.
- For hot pixels, the [Cosmetic Correction Filter](../calibration/cosmetic-correction.md) is better: it leaves the rest
  of the image alone.
- For fine grain, use the [Non-Local Bayes Filter](nl-bayes.md).

```figure
images:
  - image: ../../assets/images/processes/noise-reduction/noise-crop-before.webp
    alt: The image before, with specks.
    label: Before
  - image: ../../assets/images/processes/noise-reduction/median-filter-after.webp
    alt: The same image without them.
    label: After
```

Credits: the median code is adapted from [RawTherapee](https://github.com/Beep6581/RawTherapee), by Flössie and Ingo
Weyrich, as [librtprocess](https://github.com/CarVac/librtprocess) carries it, under GPL-3.0-or-later.
