---
kind: process
menu: Process > Details > Local Contrast Enhancement
search: [lhe, bring out detail, sharpen, clarity]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A stretched image, after noise reduction, whose broad structures - nebula and dust lanes - need more contrast.
derived: true
---
# Local Contrast Enhancement

Brings out the shapes of a nebula or a galaxy by raising the contrast of its larger structures.

```figure
image: ../../assets/images/processes/sharpening/local-contrast-enhancement.webp
alt: >-
  The settings of Local Contrast Enhancement: Spatial Radius, Weight, Darkness Level, Lightness Level, Amount and
  Channel.
```

1. Open Local Contrast Enhancement on a stretched image.
2. Set **Spatial Radius** to about the size of the structures you want, in pixels.
3. Raise **Weight** until they stand out.
4. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Spatial Radius | The size of the structures. Higher for broader ones. |
| Weight | How strong the effect is. |
| Darkness Level | How much the dark parts darken. Lower it if stars get dark rings. |
| Lightness Level | How much the bright parts brighten. Lower it if bright parts turn white. |
| Amount | How much of the effect to keep. |
| Channel | What to change. **CIE L* (Lightness)** avoids colored edges. |

## Good to know

- Reduce the noise first: this process brings it out.
- If stars get halos, lower **Weight**, or protect the stars with a mask.
- For fine detail, use [Unsharp Mask](unsharp-mask.md).

```figure
images:
  - image: ../../assets/images/processes/sharpening/local-contrast-enhancement-before.webp
    alt: The nebula before, a little flat.
    label: Before
  - image: ../../assets/images/processes/sharpening/local-contrast-enhancement-after.webp
    alt: The same nebula with stronger shapes.
    label: After
```

Credits: adapted from the Local Contrast Enhancement filter of the [G'MIC
community](https://github.com/GreycLab/gmic-community), by Arto Huotari and PhotoComiX, with code by David Tschumperlé,
under the CeCILL license.
