---
kind: interface
menu: File > New Sequence...
search: [ser, video, planetary video, image list, play, frames, movie]
---
# Sequences

A sequence is a series of frames that opens as one image with a player under it: a SER file, a video, or a list of
images.

```figure
image: ../assets/images/interface/sequences.webp
alt: >-
  A video of Jupiter open in AfterNight, with the player under it: the play, stop and step buttons, a slider and the
  number of the frame.
```

Open it as any file, with ++ctrl+o++. Under the picture you can play it, stop it, step through it, or type the number of
a frame.

## Work with it

- A [process](tasks.md) changes every frame.
- **Image > Sequence** has the commands for a sequence:

| Choice | What it does |
| --- | --- |
| [**Extract Sequence**](../processes/utility/extract-sequence.md) | Keeps a range of frames. |
| **Extract Frame** | Opens the frame you see as an image. |
| **Convert** | Changes it to a SER or to a list of images. |
| **Export...** | Makes [a video](saving-and-exporting.md#make-a-video). |

A sequence that AfterNight made is lost when you close it, until you save it with ++ctrl+shift+s++.

## Make one from images

```figure
image: ../assets/images/interface/sequences-new-sequence.webp
alt: >-
  The New Sequence window with five files: the table of the files at the left, and the preview, the histogram and the
  facts of the selected file at the right.
```

1. Choose **File > New Sequence...**, then **Add Files** and pick the images. They must have the same size and kind.
2. Put them in order with the arrows.
3. On **Advanced Settings**, choose the type and the name.
4. Choose **Apply**.

| Setting | What it does |
| --- | --- |
| Sequence Type | **SER Sequence** copies all frames into one file. **Image List** only points at your files, so do not move them. |
| FPS | How fast it plays. |
| Debayer CFA images, Bayer Pattern | Makes the frames of a color camera color. |
| Sequence Name | The name of the new sequence. |

## Good to know

- Stacking needs single files, not a sequence. Save it with a name that ends in `.anseq`, and stack the files of the new
  folder beside it. [Planetary](../workflows/planetary-imaging.md) shows how.
- AfterNight does not pick the sharpest frames of a video by itself.
- A SER file that does not say its speed plays at one frame per second.
