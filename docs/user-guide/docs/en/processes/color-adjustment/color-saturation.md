---
kind: process
menu: Process > Intensity Transformations > Color Saturation
search: [more color, vivid colors, saturation]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A stretched RGB image after color calibration, whose colors need a last adjustment. Every Apply records the result
    as nonlinear, at an Amount of 0 too.
derived: false
---
# Color Saturation

Makes the colors of an image stronger or weaker, all of them or one family.

```figure
image: ../../assets/images/processes/color-adjustment/color-saturation.webp
alt: >-
  The settings of Color Saturation: Hue at Global, Amount and Background factor.
```

1. Open Color Saturation on a stretched color image.
2. Leave **Hue** at **Global** for every color, or choose one family.
3. Raise **Amount** a little at a time.
4. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Hue | Which colors change. |
| Amount | How much. Above 0 is stronger, below 0 is weaker, and -1 is gray. |
| Background factor | Keeps the dark sky as it is. Raise it if the sky gains color. Lower it if faint color does not change. |

## Good to know

- Go in small steps: an **Amount** of 1 makes the colors twice as strong.
- If hard color edges appear with one family, use **Global** and a smaller **Amount**.
- Calibrate the colors first. This process does not correct a color cast.

```figure
images:
  - image: ../../assets/images/processes/color-adjustment/color-saturation-before.webp
    alt: The nebula before the change, with pale colors.
    label: Before
  - image: ../../assets/images/processes/color-adjustment/color-saturation-after.webp
    alt: The same nebula with stronger colors and the same dark sky.
    label: After
```
