---
kind: process
menu: Process > Filters > Banding Reduction Filter
search: [banding, stripes, lines in the image]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A calibrated linear frame or master, before the stretch, whose bands run the whole length of its rows or of its
    columns.
derived: false
---
# Banding Reduction Filter

Removes straight stripes that run across an image or down it.

```figure
image: ../../assets/images/processes/noise-reduction/banding-reduction.webp
alt: >-
  The settings of the Banding Reduction Filter: Amount, Exclude highlights from the measurement, Sigma, Vertical Banding
  and Channel.
```

1. Open the Banding Reduction Filter on your image.
2. Check **Vertical Banding** if the stripes run from top to bottom.
3. Check **Exclude highlights from the measurement** if a nebula, a galaxy or bright stars cross the stripes.
4. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Amount | How much of the stripes goes. At 1, all of it. |
| Exclude highlights from the measurement | Keeps bright objects from counting as stripes. Off by default. |
| Sigma | How much counts as bright. Raise it if a dark stripe appears beside a bright object. |
| Vertical Banding | For stripes that run from top to bottom. Off by default. |
| Channel | What to correct. **CIE L* (Lightness)** suits stripes without color. |

## Good to know

- It removes straight stripes only, not slanted or curved ones.
- Remove the gradient first, or it is evened out as if it were a stripe.
- Debayer a raw color frame first.

```figure
images:
  - image: ../../assets/images/processes/noise-reduction/banding-reduction-before.webp
    alt: The image before, with stripes.
    label: Before
  - image: ../../assets/images/processes/noise-reduction/banding-reduction-after.webp
    alt: The same image without them.
    label: After
```
