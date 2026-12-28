---
kind: interface
menu:
  - File > New Project...
  - File > Open Project...
  - File > Switch Project...
  - File > Close Project
  - File > Project Settings...
search: [save my work, project folder, continue later, notes]
---
# Projects

A project keeps your work from one day to the next: the images you had open, their undo steps, your stacks and your notes.

You do not need one. Without a project, everything works, but the undo steps are lost when you close an image.

```figure
image: ../assets/images/interface/projects.webp
alt: >-
  The page of a project called Carina Nebula: its workspaces, its images, its integrations, the disk it uses and a box
  for notes.
```

## Make one

1. Open the images you want in it.
2. Choose **File > New Project...**.
3. Type a **Name** and check the **Location**.
4. Leave **Add the open image to the project** checked, and choose **Create project**.

Its name is now at the top left. Images that you open or save from now on join it.

## Come back to it

Choose it on **Home**, or click the name at the top left. Your images open where they were, with their undo steps.

To leave it, choose **File > Close Project**. This closes its images too, and asks about the ones you did not save.

## The page of the project

**Home** shows it while the project is open.

| Name | What it does |
| --- | --- |
| **Continue** | Goes back to your images. |
| **Add images...** | Opens more images in the project. |
| **New integration...** | Stacks frames, and keeps the stack in the project. |
| **Compact history...** | Deletes the older undo steps, to free disk space. |
| **Clean intermediate files...** | Deletes files that a stack can make again. |
| **Notes** | Your notes. They are saved as you type. |

## Good to know

- Your images stay where they are on disk. The project holds only the undo steps, so save your images as well.
- If you move an image, AfterNight says that it was not found. Choose **Locate...** and show it where the image is now.
- A stack made without a project gets one in its output folder. Turn this off with **Create a project for every
  integration job** in the [settings](settings-dialog.md).
- "The project is open in another session": close it on the other computer first.
