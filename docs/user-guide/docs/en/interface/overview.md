---
kind: interface
search: [window, interface, layout, home, command palette, rail, top bar, menus, menu bar, status line, search, favorites]
---
# The main window

Everything happens in one window.

```figure
image: ../assets/images/interface/overview.webp
alt: >-
  The main window with a picture of a nebula open, and a number on each of its six parts: the bar along the top, the
  icons down the left, the image in the middle, the image information at the right, and the line along the bottom with
  the Console button.
pins:
  - {n: 1, x: 28.5, y: 4.8}
  - {n: 2, x: 1.8, y: 24.0}
  - {n: 3, x: 40.0, y: 45.0}
  - {n: 4, x: 88.5, y: 9.6}
  - {n: 5, x: 57.0, y: 97.6}
  - {n: 6, x: 97.6, y: 94.0}
```

1. **The top bar.** Your project, the search, and the buttons of the window.
2. **The places.** Click one to go there. The processes you have open are listed under them.
3. **Your image,** or the process you are working with.
4. **[Image information](readout.md):** the histogram, the statistics and the position in the sky.
5. **Active image**, with its size and its zoom. Commands work on this one. Click another image to change it.
6. **Console.** It lists what AfterNight did, and what went wrong.

## Find anything

Press ++ctrl+k++, or click **Search or run a command**, and type part of a name. ++enter++ opens the first result: a
process, a command, an open image, a recent file or a setting.

- Click the star of a process to keep it in your favorites. They show before you type.
- A gray result cannot run now, and says why.

## The buttons

| At the left | What it opens |
| --- | --- |
| **Home** | Your recent files, and the buttons to open and to stack. |
| **Workspace 1** | Your images. You can have [more than one workspace](workspaces.md). |
| **Integration** | The [ways to stack](../processes/stacking-integration/image-integration.md), and the stacks you already made. |
| **Session Console** | The same as **Console**. |
| **Settings** | The [settings](settings-dialog.md). |

| At the top | What it does |
| --- | --- |
| **No project** | Opens a [project](projects.md), or switches to another. |
| **Night** | Turns everything red, to protect your night vision. |
| **User Guide** | Opens this guide. ++f1++ does the same, and opens the page of the process you are in. |
| **Information** | The version of AfterNight, and a report about your computer. |
| **All menus** | Every menu. |

The menus are hidden. Press ++alt++ to show them, or keep them visible with **Always show the menu bar** in the settings,
on the page **Interface**.

## Home

- Click a picture to open the file again. Right-click it to pin it, to show its folder or to take it off the list.
- The three dots at the top right hold **Extension Manager** and **Clear recents**.
- Taking a file off the list never deletes the file.

## Why is it gray?

| Gray | Why |
| --- | --- |
| Most of **Image** and **Process** | No image is open, or none is active. Click your image. |
| A color process | The image is not in color. |
| **Image > Sequence** | The image is not a [sequence](sequences.md). |
