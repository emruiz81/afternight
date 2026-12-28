---
kind: process
menu: Process > Noise Reduction > DeepSNR
search: [denoise, reduce noise, ai noise reduction, noise]
preview: none
sequences: true
masks: none
external: The DeepSNR command-line tool, 1.2.0 or newer, with its ONNX models, installed separately
glance:
  state: >-
    A calibrated and stacked master, linear or stretched, after gradient removal, whose noise changes from one pixel to
    the next rather than in patterns.
derived: true
---
# DeepSNR

Reduces noise with a trained neural network, run by a separate free program that you install.

```figure
image: ../../assets/images/processes/noise-reduction/deepsnr.webp
alt: >-
  The settings of DeepSNR: the line that says whether the program is ready, Configure, Pre-Stretch linear image, Stride
  and Weights.
```

Do this once:

1. Download [DeepSNR](https://starnetastro.com/cli-tools/deepsnr/) and unpack it.
2. In AfterNight, open **Edit > Settings...**, go to **External Tools** and choose **Detect** beside **DeepSNR:**, or
   browse to the program.

Then, for each image:

1. Open DeepSNR on your image.
2. Check **Pre-Stretch linear image** if the image is not stretched yet.
3. Choose **OK**.

## Settings

| Setting | What it does |
| --- | --- |
| Pre-Stretch linear image | Shows the program a stretched copy. The result is not stretched. Off by default. |
| Stride | How closely the pieces it works on overlap. If you see squares in the result, choose **Conservative (256)**, which is slower. |
| Weights | Another model for the program. Leave it empty. |
| Browse | Looks for the model file. |
| Configure | Opens the settings where the program is set up. |

## Good to know

- There is no preview and no strength. To soften the effect, mix the result with a duplicate of the original in [Image
  Blend](../analysis/image-blend.md).
- It works best on the stacks of a mono camera, before other noise reduction.
- It does not remove stripes or slanted streaks.
- The image must be at least 512 pixels on each side.
- DeepSNR has its own license: read `LICENSE.txt` in its folder.

Credits: [DeepSNR](https://starnetastro.com/cli-tools/deepsnr/) is by Mikita Misiura, under its own license; AfterNight
does not include it. The stretch is adapted from [Siril](https://gitlab.com/free-astro/siril), by Francois Meyer and
team free-astro, under GPL-3.0-or-later.
