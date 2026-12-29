---
kind: process
menu: Process > Details > Dark Structure Enhance
search: [dust lanes, dark nebula]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A stretched image, mono or RGB, whose dust lanes or dark nebulae should stand out more.
derived: true
---
# Dark Structure Enhance

Makes dust lanes and dark nebulae darker, so they stand out.

```figure
image: ../../assets/images/processes/sharpening/dark-structure-enhance.webp
alt: >-
  The settings of Dark Structure Enhance: Layers to Remove, Scaling Function, Amount, Iterations, Channel and Create
  mask image.
```

1. Open Dark Structure Enhance on a stretched image.
2. Set **Preview Mode** to **Generated mask**. The dust lanes must be bright in it.
3. If they are not, change **Layers to Remove**.
4. Go back to **Processed image** and set **Amount**.
5. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Layers to Remove | How broad the dark structures are. Higher for broad clouds, lower for thin lanes. |
| Scaling Function | **5x5 B3 Spline** is softer, **3x3 Linear Interpolation** has harder edges. |
| Amount | How much darker the structures become. |
| Iterations | Repeats the effect. |
| Channel | What to change. **CIE L* (Lightness)** keeps the colors closer. |
| Create mask image | Also opens the mask as an image. Off by default. |

## Good to know

- Remove the gradient first, or the darker side of the sky counts as a dark structure.
- If the whole background darkens, change **Layers to Remove**, or protect the sky with a mask.
- For a last look, uncheck **Preview area**: the whole image is what you get.

```figure
images:
  - image: ../../assets/images/processes/sharpening/dark-structure-enhance-before.webp
    alt: The nebula before, with faint dust lanes.
    label: Before
  - image: ../../assets/images/processes/sharpening/dark-structure-enhance-after.webp
    alt: The same nebula with darker dust lanes.
    label: After
```

Credits: adapted from
[DarkStructureEnhance](https://gitlab.com/pixinsight/PJSR/-/blob/master/src/scripts/misc/DarkStructureEnhance.js), a
PixInsight script by Carlos Sonnenstein and Oriol Lehmkuhl, under GPL-3.0.
