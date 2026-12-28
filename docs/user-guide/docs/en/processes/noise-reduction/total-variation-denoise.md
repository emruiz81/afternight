---
kind: process
menu: Process > Noise Reduction > Total Variation Denoise Filter
search: [denoise, reduce noise, tv denoise, noise]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A calibrated and stacked master, linear or early in the stretch, after gradient removal and color calibration and
    before a strong stretch raises its noise.
derived: false
---
# Total Variation Denoise Filter

Reduces noise in smooth areas and keeps strong edges.

```figure
image: ../../assets/images/processes/noise-reduction/total-variation-denoise.webp
alt: >-
  The settings of the Total Variation Denoise Filter: Algorithm, Weight, Epsilon, Max Iterations, Isotropic and Channel.
```

1. Open the Total Variation Denoise Filter on your image, and zoom to 100 %.
2. If the image is not stretched yet, set **Algorithm** to **Chambolle** and **Weight** near 0.005.
3. Raise **Weight** until the grain is gone. Lower it when faint areas turn into flat patches.
4. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Algorithm | **Chambolle** can be gentler and suits a stack. **Bregman** suits a stretched image. |
| Weight | How strong the smoothing is. The same number means another strength in the other algorithm. |
| Epsilon | Lower is more exact and slower. |
| Max Iterations | The most rounds it works. |
| Isotropic | Treats all directions alike. On by default. |
| Channel | What to clean. |

## Good to know

- Choose the **Algorithm** first: it changes the other values.
- Too strong a **Weight** makes faint stars vanish.
- To keep more fine detail, use the [Non-Local Bayes Filter](nl-bayes.md).

```figure
images:
  - image: ../../assets/images/processes/noise-reduction/noise-crop-before.webp
    alt: The background before, with grain.
    label: Before
  - image: ../../assets/images/processes/noise-reduction/total-variation-denoise-after.webp
    alt: The same background, smoother.
    label: After
```
