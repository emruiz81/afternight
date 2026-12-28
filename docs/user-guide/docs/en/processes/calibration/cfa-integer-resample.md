---
kind: process
menu: Process > Geometry > CFA Integer Resample
search: [bin raw frames, binning]
preview: none
sequences: true
masks: none
external: none
glance:
  state: >-
    A raw or calibrated mosaic of a one-shot color camera, before the debayer, to bin for less noise in each pixel or to
    enlarge by whole blocks.
derived: false
---
# CFA Integer Resample

Makes a raw frame of a color camera a whole number of times smaller, and keeps it raw.

```figure
image: ../../assets/images/processes/calibration/cfa-integer-resample.webp
alt: >-
  The settings of CFA Integer Resample: Resample Factor, Downsample Mode, the choice between Downsample and Upsample,
  and the frame's size before and after.
```

1. Open the raw frame. When AfterNight asks whether to debayer it, answer **No**.
2. Open CFA Integer Resample and leave **Downsample** chosen.
3. Set **Resample Factor**. With 2, the frame becomes half as wide and half as high.
4. Choose **OK**.

You can still debayer the result. On a sequence, every frame changes in the same way.

## Settings

| Setting | What it does |
| --- | --- |
| Resample Factor | How many times smaller or larger. Default **2**. |
| Downsample Mode | How pixels are joined. **Average** lowers the noise most. **Median** also drops hot pixels. |
| Downsample / Upsample | Smaller, or larger. |
| Original Px, Target Px | Shows the size before and after, in pixels. |
| Current Size, New Size | Shows the memory the frame takes before and after. |

## Good to know

- Only pixels of the same color are joined.
- Making a frame larger adds no detail.
- For a color or grayscale image, use [Integer Resample](../geometry/integer-resample.md).
