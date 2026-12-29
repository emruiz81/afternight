---
kind: process
menu: Process > Adjustments > Exposure
search: [exposure correction, brighten, stops]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A stretched image that needs an overall brightening or darkening. On linear data the stops are a change of exposure,
    but the result is recorded as nonlinear, so every step that needs linear data comes first.
derived: false
---
# Exposure

Makes the image brighter or darker, as a longer or a shorter exposure would.

```figure
image: ../../assets/images/processes/stretching/exposure-correction.webp
alt: >-
  The settings of Exposure: a histogram with its clipping figures, the Exposure slider in stops, and Channel.
```

1. Open Exposure on your image.
2. Move **Exposure**. Right is brighter, left is darker.
3. Stop before **Clipping High** in the histogram rises: what it counts has turned white.
4. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Exposure | The change, in stops. +1 makes everything twice as bright, -1 half as bright. |
| Channel | What to change. Leave it at **RGB** for the whole image. |

## Good to know

- A few tenths of a stop are enough on a stretched image.
- It does not stretch. To make a dark stack visible, use [Histogram Transformation](histogram-transformation.md).
- If nothing seems to change, look at the view's display mode. **Autostretch** evens out the brightness again.

```figure
images:
  - image: ../../assets/images/processes/stretching/exposure-correction-before.webp
    alt: The stretched nebula before the change, a little dark.
    label: Before
  - image: ../../assets/images/processes/stretching/exposure-correction-after.webp
    alt: The same nebula, brighter.
    label: After
```
