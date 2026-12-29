---
kind: process
menu: Process > Color Spaces > Narrowband Palette Composer
search: [hubble palette, sho, hoo, narrowband, ha oiii sii]
preview: real-time
sequences: false
masks: none
external: none
glance:
  state: >-
    Registered linear narrowband masters of one target, cropped alike, after gradient removal and the noise reduction
    that needs linear data.
derived: true
---
# Narrowband Palette Composer

Makes a color image from Ha, OIII and SII, and shows twelve palettes to choose from.

```figure
image: ../../assets/images/processes/color-composition/narrowband-palette-composer.webp
alt: >-
  The settings of Narrowband Palette Composer: the boxes for Ha, OIII, SII and two color images, the preparation, the
  mode, and the intensity of each image.
```

1. Open your stacks, then open Narrowband Palette Composer.
2. Choose a stack in **Ha**, **OIII** and **SII**. Two are enough, if one is OIII.
3. Click the palette you like. **SHO** is the one of the Hubble pictures.
4. Move the sliders under **Intensities** to give Ha, OIII or SII more or less weight.
5. Choose **Apply**. The color image opens as a new one.

Your stacks do not change.

## Settings

| Setting | What it does |
| --- | --- |
| Ha, OIII, SII | The stacks of a mono camera. |
| OSC1 | A color image taken through a dual-band filter for Ha and OIII. |
| OSC2 | The same, for SII and OIII. |
| Input autostretch | Stretches the stacks for you. Uncheck it if they are stretched already. On by default. |
| Match sizes to reference | Brings stacks of different sizes to one size. It does not align them. On by default. |
| Mode | Shows all the palettes, or one of them large. |

## Good to know

- Align the stacks and crop them the same way first.
- With Ha and OIII only, start with **HOO**.
- Turn the wheel over the pictures to zoom into all of them at once.
- If **SHO** is too green, run [SCNR Filter](../color-calibration/scnr.md) on the result.
- To choose the colors yourself, use [NB Color Mapper](nb-color-mapper.md).

```figure
images:
  - image: ../../assets/images/processes/color-composition/narrowband-palette-composer-before.webp
    alt: The Ha stack, in gray.
    label: Before
  - image: ../../assets/images/processes/color-composition/narrowband-palette-composer-after.webp
    alt: The color image in the chosen palette.
    label: After
```

Credits: the palettes are adapted from [Seti Astro Suite Pro](https://github.com/setiastro/setiastrosuitepro), by
Franklin Marek, under GPL-3.0, and the stretch from [Siril](https://gitlab.com/free-astro/siril), by Francois Meyer and
team free-astro, under GPL-3.0-or-later.
