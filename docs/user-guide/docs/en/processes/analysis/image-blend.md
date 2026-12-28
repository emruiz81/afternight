---
kind: process
menu: Process > Utilities > Image Blend
search: [combine two images, layers, screen blend]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    Two images of the same pixel grid at the same stage: an image and a detail layer made from it, two processings of
    one image, or an image and a second one to add or subtract.
derived: false
---
# Image Blend

Combines two images into one: adds stars, lays a detail layer over a picture, or softens an effect.

```figure
image: ../../assets/images/processes/analysis/image-blend.webp
alt: >-
  The settings of Image Blend: the stretch, the filter and the opacity of the blend image, and the blend mode.
```

1. Open Image Blend on the image to change.
2. Under **Blend image**, choose the second image in **Image**.
3. Choose a **Blend mode**.
4. Lower **Opacity** for a weaker effect, and choose **OK**.

| To | Choose |
| --- | --- |
| Soften a process you applied | A duplicate made before it, **Replace**, and a lower **Opacity** |
| Add stars or a nebula | **Screen** |
| Sharpen with a layer from [High Pass](../sharpening/high-pass-filter.md) | **Overlay**, or **Soft Light** for less |
| See what differs | **Difference**: equal parts turn black |

## Settings

### Base image and blend image

| Setting | What it does |
| --- | --- |
| Image | The image. The base image is the one that changes. |
| Black Point, Highlights, Midtones | Stretches the image for the blend. |

### Filter

| Setting | What it does |
| --- | --- |
| Filter Type | Blurs the blend image, keeps only its fine detail, or gives it one color. |
| Radius | The size of the blur or of the detail, in pixels. |
| Saturation, Hue | The color. |
| Opacity | How much of the blend image shows. |

### Blend parameters

| Setting | What it does |
| --- | --- |
| Blend mode | How the two images join. |
| Preserve lightness | Keeps the brightness of the base image. Off by default. |

## Good to know

- Both images need the same width and height. Align them first, or stars show twice.
- Blend two stretched images, or two that are not. A mix of the two looks wrong.
- A mask on the base image limits the change to what it selects.

```figure
images:
  - image: ../../assets/images/processes/analysis/image-blend-before.webp
    alt: The base image before.
    label: Before
  - image: ../../assets/images/processes/analysis/image-blend-after.webp
    alt: The same image with the second one blended in.
    label: After
```
