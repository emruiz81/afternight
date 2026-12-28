---
kind: process
menu: Process > Noise Reduction > Non-Local Bayes Filter
search: [denoise, reduce noise, nl-bayes, noise]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A calibrated and stacked linear master after gradient removal and color calibration, before the stretch, whose
    stars, edges and texture repeat across the frame.
derived: true
---
# Non-Local Bayes Filter

Reduces noise and keeps fine detail. It is a good first choice for a stack.

```figure
image: ../../assets/images/processes/noise-reduction/nl-bayes.webp
alt: >-
  The settings of the Non-Local Bayes Filter: Sigma with its automatic estimate, the two homogeneous areas, DA3D, the
  Anscombe transform, the SOS iterations, Amount and Channel.
```

1. Open the Non-Local Bayes Filter on your stack, before you stretch it, and zoom to 100 %.
2. Leave **Automatic Sigma Estimation** checked: AfterNight measures the noise.
3. Lower **Amount** if the image looks too smooth.
4. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Sigma | The noise, when you set it yourself. Higher smooths more. |
| Automatic Sigma Estimation | Measures the noise for you. On by default. |
| 1° Step Homogeneous Area | Smooths empty areas more. On by default. |
| 2° Step Homogeneous Area | Smooths them once more. Off by default. |
| Data Adaptive Dual Domain Denoise (DA3D) | Adds a finishing step. Set **Sigma** by hand for it. Off by default. |
| Anscombe Variance-Stabilizing Transform | For images with very little light, where bright parts are noisier. Off by default. |
| SOS Iterations | Set it to 2 if grain remains. |
| SOS Rho | How strong those extra rounds are. Lower it if halos appear. |
| Amount | How much of the effect to keep. |
| Channel | What to clean. Leave it at **RGB**. |

## Good to know

- Reduce noise before you sharpen or stretch.
- If detail looks smeared, lower **Amount** first.
- It does not remove stripes or slanted streaks.

```figure
images:
  - image: ../../assets/images/processes/noise-reduction/noise-crop-before.webp
    alt: The background before, with noise.
    label: Before
  - image: ../../assets/images/processes/noise-reduction/nl-bayes-after.webp
    alt: The same background with less noise.
    label: After
```

Credits: adapted from the [NL-Bayes](https://www.ipol.im/pub/art/2013/16/) program by Marc Lebrun, from the work of Marc
Lebrun, Antoni Buades and Jean-Michel Morel, under GPL-3.0-or-later.
