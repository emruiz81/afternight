---
kind: interface
search: [apply, preview, target image, channel, real-time preview, process window, reset, float, split view]
---
# Use a process

Every process works the same way. This page says once what the other pages leave out.

```figure
image: ../assets/images/interface/tasks.webp
alt: >-
  Histogram Transformation open on a picture of a nebula: the preview at the left with a toolbar under it, the settings
  in a column at the right, and Reset, Close and Apply at the bottom of the column.
```

1. Click the image you want to change.
2. Press ++ctrl+k++ and type the name of the process, or choose it in the **Process** menu.
3. Change the settings. The picture at the left shows the result.
4. Hold ++space++ to compare it with the original.
5. Choose **Apply**, or press ++ctrl+enter++.

The image has one more step in its [history](image-history.md). ++ctrl+z++ takes it back. The process stays open and its
settings return to their defaults.

## The preview

| Button | What it does |
| --- | --- |
| **Preview** | Turns the preview on or off. Turn it off if your computer is slow. |
| **Preview area** | Computes only a part of the image, which is much faster. Drag the frame to the part you care about. **Apply** still changes the whole image. |
| **Processed** | Switches between the result and the original. |
| **Take snapshot** | Keeps the preview as a new image, so you can compare two tries. |
| **Zoom In**, **Zoom Out**, **Zoom 100%**, **Fit To Window**, **View Channel**, **More** | The same as under [an image](image-viewer.md). |
| **Expand the full readout over the process** | Shows the [information](readout.md) of the image you started from. |

Judge noise and sharpness at 100%.

## The settings every process has

| Name | What it does |
| --- | --- |
| **Target Image** | The image to change. |
| **Channel** | **RGB** changes all the colors. You can choose one color, or only the lightness. |
| **Reset** | Brings back the defaults. |
| **Close** | Closes the process and changes nothing. ++esc++ does the same. |
| **Apply** | Changes the image. |

A [mask](masks.md) on the image limits the change to a part of it.

## The histogram

Many processes show the histogram of the result. Turn the mouse wheel over it to zoom. The buttons under it show a grid,
the share of pixels that became pure black or pure white, and the curve of the process.

## Several processes

- Open as many as you like. Each has an icon at the left of the window, with your image in it. Click it to go back.
- You can leave while a process runs. A green check on its icon says that it is done, and a red cross that it failed.
- **Float as window** moves a process to a window of its own, for a second screen. **Attach** brings it back.
- A few processes, such as Image Integration, fill the page and have their menus at the top, under
  **The process's menus**.

## A whole sequence

Open the process on a [sequence](sequences.md) and choose **Apply**. It changes every frame. **Cancel** stops it, and
the sequence stays as it was.

## If something goes wrong

| You see | What to do |
| --- | --- |
| "An existing process of this type is already running for the target image" | The process is open already. Click its icon at the left. |
| "Another process is executing for this image" | Wait for the other process, or cancel it. |
| "This process requires an RGB image." | Use a color image, or **Image > Convert Format > Convert to RGB**. |
| "The preview failed" | Read the reason. Most often a value or a mask does not fit the image. |
| **Apply** is gray | Nothing would change yet. Move a setting. |
| The preview went off by itself | Another process previews the same image. Only one can. |
