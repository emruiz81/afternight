# User Guide Style

> **Audience:** whoever writes or reviews a page of the end-user guide in `docs/user-guide/`.
>
> **Source of truth:** for how a page is written. [USER_GUIDE_AUTHORING.md](USER_GUIDE_AUTHORING.md) says how the guide
> is built and what a page's statements are read from. `docs/user-guide/data/limits.yml` and
> `docs/user-guide/data/vocabulary.yml` hold the numbers and the words this document names.

**Simpler is better.** The reader has an image open and wants to get something done. A page says what a thing does,
where it is and how to use it. If a reader does not need it tonight, leave it out.

## A process page

[Crop](../user-guide/docs/en/processes/geometry/crop.md) is the page to copy for a small process,
[Histogram Transformation](../user-guide/docs/en/processes/stretching/histogram-transformation.md) for one with a
result to show, and
[Image Integration Lite](../user-guide/docs/en/processes/stacking-integration/image-integration-lite.md) for a large
one. A process page has these parts and no others:

1. **What it does,** in one sentence under the title. The guide adds where the menu has it. The first sentence is also
   what the search and the list of processes say of the page.
2. **One picture** of its window: a `figure` block with an `alt`. It needs no caption.
3. **The steps,** a numbered list from opening the process to applying it. A sentence or two may follow: what the reader
   now sees, or a faster way.
4. **`## Settings`:** a table with the columns "Setting" and "What it does". A row says what a setting changes in the
   picture and, where it helps, what to choose. Settings that work together share a row: `Width, Height`. A window with
   tabs has a `###` heading and a table for each. What every process has - the target, the preview, the masks, Reset -
   is said once, in [Tasks](../user-guide/docs/en/interface/tasks.md), which the guide links by itself.
5. **`## Good to know`:** at most five bullets, on what costs a reader time if nobody says it.
6. **Before and after,** two pictures in one `figure` block, when the result is the point.
7. **`Credits:`** a last line that names the work, its authors and its licence, when the page is `derived`.

A part with nothing to say is left out, heading and all.

## Any other page

It opens with a sentence that says what the page is for. Then come the steps, or a table, under headings named for what
the reader wants to do. [Settings](../user-guide/docs/en/interface/settings-dialog.md) is the page to copy.

## Words

- **Say what the reader does and sees.** Not how the program works inside: no equations, no algorithms, no internal
  names, no proof that a sentence is true and no date on which it was.
- **Short sentences, everyday words.** "Lower is brighter", not "Decreasing the value raises the midtones transfer".
- **Speak to the reader** as "you", and say what to do: "Choose **Apply**."
- **American spelling:** color, center, gray, license. A label the application spells otherwise keeps its spelling.
- **The names on the screen,** in bold and exactly as the window writes them: **Shadows**, **Process > Geometry > Crop**.
  Keys are key caps: `++ctrl+z++`. What a reader types, and a file's name, is code.
- **Quote a number only when the reader needs it.** "Default **0.50**", "On by default" and "Off by default" are held to
  the window; another number is not, and goes stale.
- **No box to tick.** The page keeps nothing the reader does.
- **Another program** is named only for its files or its credit, never to compare it with AfterNight.

## Length

Everything a reader sees counts: text, tables, headings and captions. A page has 250 words. A medium process has 500, a
large one 1,200 and Image Integration 2,000; `limits.yml` names those pages. A page over its budget says too much: cut it
before asking for more. There is no second page for what did not fit.

## What the check holds

`build/scripts/tools/check_user_guide.py --page <page>` holds a page to this document and counts its words. It compares
the names, the choices and the defaults with the windows of the application, so a page cannot go stale unnoticed. It
cannot tell whether a sentence is true or a step can be followed: do the steps once, with the window open.

A page that still states a `summary` in its front matter is an older page. It keeps its shape until it is rewritten, and
the check then holds it to this document.
