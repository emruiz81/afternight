---
kind: process
menu: Process > Intensity Transformations > CLA Histogram Equalization
search: [clahe, local contrast]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A stretched image, after noise reduction, whose structure needs more local contrast than one curve for the whole
    image can give.
derived: false
---
# CLA Histogram Equalization

Brings out contrast in every part of the image, in the dark areas and the bright ones alike.

```figure
image: ../../assets/images/processes/sharpening/clahe.webp
alt: >-
  The settings of CLA Histogram Equalization: Grid Size, Contrast Limit, Amount and Channel.
```

1. Open CLA Histogram Equalization on a stretched image.
2. Lower **Contrast Limit** until the background is no longer grainy.
3. Lower **Amount** until the effect looks natural.
4. Choose **Apply**.

It is also known as CLAHE.

## Settings

| Setting | What it does |
| --- | --- |
| Grid Size | How local the effect is. Higher brings out smaller structures. |
| Contrast Limit | How strong the contrast gets. Higher also brings out noise. |
| Amount | How much of the effect to keep. At 0 the image does not change. |
| Channel | What to change. Leave it at **RGB**, which keeps the colors. |

## Good to know

- Reduce the noise first: this process brings it out.
- A **Contrast Limit** of 1 to 2 with an **Amount** near 0.5 is a careful start.
- If you see blocks or rings around stars, lower **Contrast Limit**, or protect the stars with a mask.
- Judge the whole image. A preview area does not show what you will get.

```figure
images:
  - image: ../../assets/images/processes/sharpening/clahe-before.webp
    alt: The nebula before, a little flat.
    label: Before
  - image: ../../assets/images/processes/sharpening/clahe-after.webp
    alt: The same nebula with more contrast in every part.
    label: After
```
