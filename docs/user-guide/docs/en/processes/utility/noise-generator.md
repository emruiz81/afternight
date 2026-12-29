---
kind: process
menu: Process > Utilities > Noise Generator
search: [add noise, grain]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A duplicate of any image, linear or stretched, or a synthetic frame, made into test data. Noise on linear data is
    the easiest to read.
derived: false
---
# Noise Generator

Adds noise to an image, to try out noise reduction or stacking.

```figure
image: ../../assets/images/processes/utility/noise-generator.webp
alt: >-
  The settings of the Noise Generator: Noise Type, Mean, Var, Amount, Salt vs Pepper and Channel.
```

1. Open the Noise Generator on a duplicate of your image.
2. Choose a **Noise Type**, and set its strength with **Var** or **Amount**.
3. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Noise Type | **Gaussian** is ordinary grain. **Speckle** is stronger in bright parts. **Poisson** is the noise of faint light. **Salt**, **Pepper** and **Salt & Pepper** are single white or black pixels. |
| Mean | Makes the image brighter. Leave it at 0. |
| Var | How strong **Gaussian** and **Speckle** noise is. |
| Amount | How many pixels turn white or black. |
| Salt vs Pepper | How many of them are white. |
| Channel | Where the noise goes. |

## Good to know

- The noise cannot be taken out again, and it is different each time you open the process.

```figure
images:
  - image: ../../assets/images/processes/utility/noise-generator-before.webp
    alt: The image before.
    label: Before
  - image: ../../assets/images/processes/utility/noise-generator-after.webp
    alt: The same image with noise.
    label: After
```
