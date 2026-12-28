---
kind: process
menu: Process > Details > Unsharp Mask
search: [sharpen, usm, sharpening]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A stretched image after noise reduction, whose fine structure needs more contrast. A linear image works too when its
    noise is low and the settings are tried on it first.
derived: false
---
# Unsharp Mask

Sharpens fine detail.

```figure
image: ../../assets/images/processes/sharpening/unsharp-mask.webp
alt: >-
  The settings of Unsharp Mask: Radius, Amount and Channel.
```

1. Open Unsharp Mask on a stretched image, and zoom to 100 %.
2. Set **Radius** to 1 or 2.
3. Raise **Amount** until the detail is sharp. Lower it when rings appear around the stars.
4. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Radius | The size of the detail to sharpen, in pixels. |
| Amount | How strong the sharpening is. |
| Channel | What to sharpen. **CIE L* (Lightness)** avoids colored edges. |

## Good to know

- Reduce the noise first: this process sharpens it too.
- To leave the sky as it is, use a mask over the nebula or the galaxy.
- It cannot repair stars that are out of focus.

```figure
images:
  - image: ../../assets/images/processes/sharpening/unsharp-mask-before.webp
    alt: The detail before, a little soft.
    label: Before
  - image: ../../assets/images/processes/sharpening/unsharp-mask-after.webp
    alt: The same detail after sharpening.
    label: After
```
