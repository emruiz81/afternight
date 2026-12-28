---
kind: process
menu: Process > Geometry > Integer Resample
search: [bin, binning, downsample]
preview: none
sequences: true
masks: none
external: none
glance:
  state: >-
    Any image: a calibrated linear image to bin for less noise in each pixel, or a duplicate to enlarge by whole blocks.
derived: false
---
# Integer Resample

Makes the image a whole number of times smaller, by joining pixels, or larger, by repeating them.

```figure
image: ../../assets/images/processes/geometry/integer-resample.webp
alt: >-
  The settings of Integer Resample: Resample Factor, Downsample Mode, the choice between Downsample and Upsample, and
  the image's size before and after.
```

1. Open Integer Resample on your image.
2. Leave **Downsample** chosen to make the image smaller.
3. Set **Resample Factor**. With 2, each block of 2 by 2 pixels becomes one.
4. Choose **OK**.

Astronomers call this binning. It lowers the noise of each pixel and makes a large image quicker to work on.

## Settings

| Setting | What it does |
| --- | --- |
| Resample Factor | How many times smaller or larger. Default **2**. |
| Downsample Mode | How a block becomes one pixel. **Average** lowers the noise most. **Median** also drops hot pixels. |
| Downsample / Upsample | Makes the image smaller, or larger. |
| Original Px, Target Px | Shows the size before and after, in pixels. |
| Current Size, New Size | Shows the memory the image takes before and after. |

## Good to know

- Use it when your stars are many pixels wide: you lose little detail and gain a cleaner image.
- Rows or columns left over at the edge are cut off.
- For any other size, use [Resize](resize.md).
- For a raw color frame, use [CFA Integer Resample](../calibration/cfa-integer-resample.md).
