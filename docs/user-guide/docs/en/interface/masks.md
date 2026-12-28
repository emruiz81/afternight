---
kind: interface
menu: Image > Mask
search: [mask, protect stars, apply a mask, invert mask, protect the background]
---
# Masks

A mask protects a part of the image: white parts change, black parts stay as they are, gray parts change a little.

```figure
image: ../assets/images/interface/masks.webp
alt: >-
  A picture under a red overlay that shows what the mask protects, with the menu Image > Mask open.
```

1. Make a mask from your image:
     - of its bright or dark parts with [Range Selection](../processes/masking/range-selection.md);
     - of its stars with [Star Mask](../processes/star-operations/star-mask.md);
     - by hand with [Mask Drawing](../processes/masking/mask-drawing.md).
2. Click the image you want to protect, not the mask.
3. Choose **Image > Mask > Select Mask**, pick the mask and choose **OK**.
4. The red parts are protected. If that is the wrong part, choose **Image > Mask > Invert Mask**.
5. Use any process. It changes only the parts that are not red.
6. When you are done, choose **Image > Mask > Remove Mask**.

## The menu

| Choice | What it does |
| --- | --- |
| **Select Mask** | Puts a mask on the image. |
| **Remove Mask** | Takes it off. |
| **Invert Mask** | Swaps what is protected. |
| **Enable Mask** | Off, processes ignore the mask. |
| **Show Mask** | Off hides the red. The mask still protects. |
| **Rendering Mode** | Another color, or the mask itself. |

## Good to know

- The mask must have the same size as the image. Crop first, then make the mask.
- A mask with soft edges leaves no visible border.
- The mask is not saved with the image. Save it as a file of its own.
- Processes that crop, resize, rotate or make a new image ignore the mask.
