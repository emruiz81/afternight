---
kind: process
menu: Process > Color Spaces > Split CFA
search: [split bayer channels]
preview: none
sequences: true
masks: none
external: none
glance:
  state: >-
    A raw or calibrated mosaic of a one-shot color camera, before the debayer. A light taken through a dual-band filter
    for Extract Ha/OIII.
derived: false
---
# Split CFA

Takes a raw frame of a color camera apart into grayscale images, one for each filter.

```figure
image: ../../assets/images/processes/calibration/split-cfa.webp
alt: >-
  The settings of Split CFA: Method and Ha/OIII Resampling.
```

1. Open the raw frame. When AfterNight asks whether to debayer it, answer **No**.
2. Open Split CFA and choose the **Method**.
3. Choose **OK**. The new images open beside the frame.

Use it to get Ha and OIII from a color camera behind a dual-band filter.

## Settings

| Setting | What it does |
| --- | --- |
| Method | What you get, as the table below says. |
| Ha/OIII Resampling | Ha comes out at half the size of OIII. Choose **Upsample Ha** or **Downsample OIII** to make them equal. |

| Method | You get |
| --- | --- |
| **Split CFA Channels** | Four images, one for each place of the pattern. |
| **Extract Ha** | The red pixels, as an Ha image. |
| **Extract Ha/OIII** | An Ha image, and an OIII one from green and blue. |
| **Extract Green** | The green pixels. |

## Good to know

- Calibrate the frame first.
- Your frame does not change.
- To put the four images back together, use [Merge CFA](merge-cfa.md).
