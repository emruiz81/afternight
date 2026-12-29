---
kind: process
menu:
  - Process > Details > Gaussian Blur
  - Process > Filters > Gaussian Blur
search: [blur, smooth, soften]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    Any image or mask whose fine structure should be softened, such as a mask, a support layer or one scale of the
    image. On a science master, linear data, with stars and edges protected by a mask when their profiles matter.
derived: false
---
# Gaussian Blur

Blurs the whole image evenly.

```figure
image: ../../assets/images/processes/noise-reduction/gaussian-blur.webp
alt: >-
  The settings of Gaussian Blur: Sigma and Channel.
```

1. Open Gaussian Blur on your image.
2. Raise **Sigma** until it is soft enough.
3. Choose **Apply**.

Use it to soften the edges of a mask.

## Settings

| Setting | What it does |
| --- | --- |
| Sigma | How strong the blur is, in pixels. |
| Channel | What to blur. **CIE L* (Lightness)** blurs the brightness and keeps the colors. |

## Good to know

- It blurs stars and detail as much as noise. To reduce noise, use the [Non-Local Bayes Filter](nl-bayes.md) or the
  [Bilateral Filter](bilateral-filter.md).

```figure
images:
  - image: ../../assets/images/processes/noise-reduction/gaussian-blur-before.webp
    alt: The image before.
    label: Before
  - image: ../../assets/images/processes/noise-reduction/gaussian-blur-after.webp
    alt: The same image, blurred.
    label: After
```
