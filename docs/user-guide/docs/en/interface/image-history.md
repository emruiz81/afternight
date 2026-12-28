---
kind: interface
menu: Edit > Image History
search: [undo, redo, go back a step, history, revert, original image]
---
# Undo and history

Every change of an image is a step you can go back to.

```figure
image: ../assets/images/interface/image-history.webp
alt: >-
  A picture of a nebula with its history under it: Initial state, Histogram Transformation and Gamma Correction, the
  last one marked as the current step.
```

- **Undo:** ++ctrl+z++. **Redo:** ++ctrl+y++.
- **Go to any step:** click it in the line under the image.

## See every step

Choose **Image History** at the right of the line, or press ++ctrl+shift+z++. Click a step to see how the image looked.
Right-click it for more:

| Choice | What it does |
| --- | --- |
| **Jump To Step** | Takes the image back to it. |
| **Clone From Step** | Opens it as a new image, and leaves this one alone. |
| **Remove Step** | Deletes it at once. It cannot be brought back. |
| **Save History Log...** | Writes the list of steps to a text file. |

## Good to know

- If you go back and then change the image, the later steps are gone. Choose **Clone From Step** first to keep them.
- The last 20 states are kept.
- The history is lost when you close the image. A [project](projects.md) keeps it.
- A saved file does not hold the history.
- If a message says that a step could not be kept, the disk of the working files is full. Free some space, or choose
  another folder under **Temporary Files** in the [settings](settings-dialog.md).
