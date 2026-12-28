---
kind: process
menu: Process > Color Spaces > Merge CFA
search: [merge bayer channels]
preview: real-time
sequences: true
masks: none
external: none
glance:
  state: >-
    The four positional planes Split CFA Channels made of a mosaic, unchanged or changed alike, before the debayer.
derived: false
---
# Merge CFA

Joins four grayscale images into one raw frame of a color camera. It undoes [Split CFA](split-cfa.md).

```figure
image: ../../assets/images/processes/calibration/merge-cfa.webp
alt: >-
  The settings of Merge CFA: CFA Pattern and the four boxes CFA0 to CFA3.
```

1. Keep the four images of Split CFA open, and open Merge CFA.
2. Choose the **CFA Pattern** of the original frame.
3. Choose each image in the box of its name: the one called CFA0 in **CFA0**, and so on.
4. Choose **OK**. The raw frame opens as a new image.

## Settings

| Setting | What it does |
| --- | --- |
| CFA Pattern | The order of the colors on the sensor. |
| CFA0, CFA1, CFA2, CFA3 | The four images, from Split CFA. |

## Good to know

- Change the four images in the same way, or not at all. Never crop or align one alone.
- For a quick check, [debayer](debayer.md) the result and look at its colors.
