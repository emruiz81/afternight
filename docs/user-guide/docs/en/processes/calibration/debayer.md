---
kind: process
menu: Process > Color Spaces > Debayer
search: [demosaic, bayer pattern, raw to color]
preview: none
sequences: true
masks: none
external: none
glance:
  state: >-
    A calibrated linear mosaic, or a raw one, before registration, stacking and color calibration.
derived: true
---
# Debayer

Turns a raw frame of a color camera into a color image.

```figure
image: ../../assets/images/processes/calibration/debayer.webp
alt: >-
  The settings of Debayer: Bayer/mosaic pattern, Demosaicing method and Output mode.
```

1. Open the raw frame. When AfterNight asks whether to debayer it, answer **No**.
2. Open Debayer and choose **OK**. The color image opens as a new one.

If you only want to look at a frame, answer **Yes** instead: AfterNight debayers it as it opens.

## Settings

| Setting | What it does |
| --- | --- |
| Bayer/mosaic pattern | The order of the colors on the sensor. **From metadata** reads it from the file. |
| Demosaicing method | How the missing colors are filled in. **RCD** suits most images. |
| Output mode | One color image, three grayscale images, or both. |

## Good to know

- Calibrate the frames before you debayer them.
- Wrong colors or a checkerboard mean a wrong pattern. If the file does not name it, look it up in your camera's manual.
- [Image Integration](../stacking-integration/image-integration.md) debayers by itself. You do not need this process
  before it.

```figure
images:
  - image: ../../assets/images/processes/calibration/debayer-before.webp
    alt: The raw frame, in gray.
    label: Before
  - image: ../../assets/images/processes/calibration/debayer-after.webp
    alt: The same frame in color.
    label: After
```

Credits: the methods are adapted from [RawTherapee](https://github.com/Beep6581/RawTherapee), as
[librtprocess](https://github.com/CarVac/librtprocess) packages it, by Emil Martinec, Ingo Weyrich, Gabor Horvath,
Jacques Desmis, Luis Sanz Rodriguez and Frank Markesteijn, under GPL-3.0-or-later.
