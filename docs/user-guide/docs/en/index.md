---
kind: home
lead: From the frames of your camera to a finished picture.
sky:
  picture: assets/images/home/sky.webp
  text: M20, the Trifid Nebula, stacked and finished in AfterNight
starts:
  - {title: Install, text: Windows and Linux, icon: download, page: getting-started/installation.md}
  - {title: Stack your first image, text: From your frames to a picture, icon: layers, page: getting-started/quick-start.md}
  - {title: "What's new in 2.0", text: If you used AfterNight 1.1, icon: spark, page: getting-started/coming-from-1-1.md}
tasks:
  - title: Stack your frames
    picture: assets/images/home/stack.webp
    alt: A galaxy in one frame, full of noise, and in the stack, clean.
    wants:
      - {want: Stack a night of frames, page: processes/stacking-integration/image-integration-lite.md}
      - {want: Control every step, page: processes/stacking-integration/image-integration.md}
      - {want: Find the bad frames, page: processes/stacking-integration/image-list-analyzer.md}
  - title: Background and colors
    picture: assets/images/home/color.webp
    alt: A nebula with a green cast, and in its true colors.
    wants:
      - {want: Remove a gradient, page: processes/background-extraction/auto-gradient-removal.md}
      - {want: Fix the colors, page: processes/color-calibration/color-calibration.md}
      - {want: Remove a green cast, page: processes/color-calibration/scnr.md}
  - title: Make a dark image visible
    picture: assets/images/home/stretch.webp
    alt: A stack as it opens, almost black, and stretched.
    wants:
      - {want: Look at it, label: Autostretch, page: "interface/image-viewer.md#see-a-linear-image"}
      - {want: Stretch it, page: processes/stretching/histogram-transformation.md}
      - {want: Adjust the contrast, page: processes/stretching/curves-transformation.md}
  - title: Noise and detail
    picture: assets/images/home/detail.webp
    alt: A nebula as stretched, and with more local contrast.
    wants:
      - {want: Reduce noise, page: processes/noise-reduction/nl-bayes.md}
      - {want: Reduce noise with AI, page: processes/noise-reduction/deepsnr.md}
      - {want: Bring out detail, page: processes/sharpening/local-contrast-enhancement.md}
  - title: Work on the stars
    picture: assets/images/home/stars.webp
    alt: A nebula with its stars, and without them.
    wants:
      - {want: Remove the stars, page: processes/star-operations/starnet.md}
      - {want: Make them smaller, page: processes/star-operations/star-reduction.md}
      - {want: Put them back, page: processes/star-operations/starmask-recombination.md}
  - title: Combine filters
    picture: assets/images/home/channels.webp
    alt: The Ha frame of a nebula in gray, and its filters combined in color.
    wants:
      - {want: "Ha, OIII and SII", page: processes/color-composition/narrowband-palette-composer.md}
      - {want: Luminance and color, page: processes/color-composition/lrgb-combination.md}
      - {want: "Red, green and blue", page: processes/color-composition/channel-composition.md}
  - title: Frame the picture
    picture: assets/images/home/geometry.webp
    alt: A tilted nebula under the frame that will cut it straight.
    wants:
      - {want: Cut the edges, page: processes/geometry/crop.md}
      - {want: Turn it, page: processes/geometry/rotate.md}
      - {want: Change its size, page: processes/geometry/resize.md}
  - title: Finish and share
    picture: assets/images/home/finish.webp
    alt: A nebula with the names of its stars written on it.
    wants:
      - {want: Name the objects, page: interface/annotate-image.md}
      - {want: Save a JPEG or TIFF, page: interface/saving-and-exporting.md}
      - {want: Undo a step, page: interface/image-history.md}
projects:
  - title: Broadband
    text: A galaxy or a nebula, in color
    picture: assets/images/home/broadband.webp
    alt: The Trifid Nebula before and after it is processed.
    page: workflows/broadband-imaging.md
  - title: Narrowband
    text: "A nebula through Ha, OIII and SII"
    picture: assets/images/home/narrowband.webp
    alt: The Eagle Nebula in red and teal.
    page: workflows/narrowband-imaging.md
  - title: Planetary
    text: From a video to one sharp picture
    picture: assets/images/home/planetary.webp
    alt: Jupiter with its belts.
    page: workflows/planetary-imaging.md
  - title: Mosaic
    text: Several panels, one large picture
    picture: assets/images/home/mosaic.webp
    alt: The Carina Nebula under the outlines of four panels that overlap.
    page: workflows/mosaic-workflow.md
window:
  title: Know your way around
  text: Everything happens in one window.
  picture: assets/images/interface/overview.webp
  alt: "The main window of AfterNight: an image in the middle, its histogram and statistics at the right."
  wants:
    - {want: What is where, page: interface/overview.md}
    - {want: "Zoom, and read a pixel", page: interface/image-viewer.md}
    - {want: Try a change before you keep it, page: interface/tasks.md}
    - {want: Change one part of the image, page: interface/masks.md}
    - {want: Keep a night together, page: interface/projects.md}
more:
  - {title: All processes, text: "Every tool, by menu", icon: grid, page: processes/index.md}
  - {title: Troubleshooting, text: Find what you see, icon: help, page: reference/troubleshooting.md}
  - {title: Keyboard shortcuts, text: Every key, icon: keys, page: reference/keyboard-shortcuts.md}
  - {title: Glossary, text: What a word means, icon: book, page: reference/glossary.md}
---
# AfterNight user guide
