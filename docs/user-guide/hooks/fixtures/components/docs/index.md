---
kind: home
lead: Every part of the home page, once.
sky: {picture: assets/after.png, text: The words under the sky}
starts:
  - {title: First Stack, text: "A tutorial, step by step.", icon: layers, page: start/first-stack.md}
  - {title: Image Viewer, text: "An interface page.", icon: spark, page: interface/viewer.md}
tasks:
  - title: Stretch an image
    picture: assets/before.png
    alt: The image before.
    wants:
      - {want: With levels, page: processes/stretching/levels.md}
      - {want: Softly, page: processes/stretching/soft-stretch.md}
  - title: Stack your frames
    picture: assets/after.png
    alt: The image after.
    wants:
      - {want: Add frames, label: Its step in First Stack, page: start/first-stack.md#add-the-frames}
projects:
  - {title: A tutorial, text: One evening, picture: assets/after.png, alt: The image after., page: start/first-stack.md}
window:
  title: The window
  text: One window holds it all.
  picture: assets/window.png
  alt: The window.
  wants:
    - {want: Zoom, page: interface/viewer.md}
more:
  - {title: Markdown, text: What a page may hold, icon: book, page: reference/markdown.md}
  - {title: Every process, text: By its group, icon: grid, page: processes/index.md}
---
# Finish your pictures

The home page draws from its front matter; this body is not shown.
