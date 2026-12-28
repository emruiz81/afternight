---
kind: process
menu: Process > Adjustments > Gamma Correction
search: [gamma, brighten midtones]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A stretched image, mono or RGB, whose midtones need a last adjustment. A linear image is accepted too, and its
    result is recorded as nonlinear all the same.
derived: false
---
# Gamma Correction

Brightens or darkens the middle tones, and leaves black and white where they are.

```figure
image: ../../assets/images/processes/stretching/gamma-correction.webp
alt: >-
  The settings of Gamma Correction: a histogram with its clipping figures, the Gamma slider and Channel.
```

1. Open Gamma Correction on a stretched image.
2. Move **Gamma**. Above 1 is brighter, below 1 is darker.
3. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Gamma | How much brighter or darker the middle tones become. At 1 nothing changes. |
| Channel | What to change. Leave it at **RGB**. **HSL Lightness** changes the brightness and disturbs the colors less. |

## Good to know

- Stay near 1: try 1.1 to brighten and 0.9 to darken.
- Brighter middle tones also lift the noise of the background.
- Use it after the stretch, not on a dark stack.

```figure
images:
  - image: ../../assets/images/processes/stretching/gamma-correction-before.webp
    alt: The stretched nebula before the change.
    label: Before
  - image: ../../assets/images/processes/stretching/gamma-correction-after.webp
    alt: The same nebula with other middle tones, its black and white unchanged.
    label: After
```
