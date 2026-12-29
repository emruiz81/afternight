---
kind: reference
menu: Extensions > Manage Extensions...
search: [extensions, install an extension, plugins, plugin, add-on, scripts, python, extension manager, marketplace, update an extension]
---
# Extensions

Extensions add processes to AfterNight.

```figure
image: ../assets/images/extensions/extension-marketplace.png
alt: >-
  The Extensions window on its Browse tab: four extensions, each with its name, its version, a badge that says Signed,
  and the buttons Install, Uninstall and Details.
```

## Install one

1. Choose **Extensions > Manage Extensions...**.
2. Find it in the list. **Details** says what it does and who made it.
3. Choose **Install**, and wait until it is done.
4. Close the window.

Its processes are now in the **Process** menu, and ++ctrl+k++ finds them. The first start of an extension takes longer.

!!! warning "Install only what you trust"
    An extension is a program that can read and change your files. **Signed** means that you know who made it, not that
    somebody checked it.

## Use one

Open its process on an image, as [any other process](../interface/tasks.md). Some extensions open a window of their own
instead.

## Update one

When an update is there, AfterNight tells you at the start. Choose **Open Extensions**, and then **Update to** on the
extension.

## Remove one

Close its processes first. Then choose **Uninstall** on the extension.

## Change its settings

Open the **Installed** tab. An extension that has settings has the button **Settings**.

## Install from a file

Do this only with a file you trust.

1. Check **Allow unsigned extensions**.
2. Choose **More Actions > Install local package...** and pick the `.tar.zst` or `.tar` file.
3. Uncheck **Allow unsigned extensions** again.

## If one does not work

Look at the extension on the **Installed** tab:

| It says | What to do |
| --- | --- |
| **Available** | It is ready. |
| **Install Needed**, **Repair Needed** | Choose **Install Environment** or **Repair Environment**. You need the internet. |
| **Bootstrapping** | It is being prepared. Wait. |
| **Validation Failed** | Read the reason under **Details**, then choose **Repair Environment**. |
| **Incompatible** | It does not work with your version of AfterNight. **Details** says why. Look for an update. |

| You see | What to do |
| --- | --- |
| "Extension repository unavailable" | Check your internet connection, then choose **Refresh**. |
| "Unsigned Extension Blocked" | Nobody signed it. If you trust it, check **Allow unsigned extensions**. |
| "Extension Cannot Be Installed" | The file is not what its maker published. Do not install it. |
| "This extension already has an active host session" | It is already open on this image. Close it first. |
| The process closed by itself | It crashed. AfterNight and your image are safe. **Details** says why. |

## Good to know

- An extension crashes alone: it cannot take AfterNight down.
- Removed extensions leave files behind. **More Actions > Clean unused environments** frees the space.
- To stay offline, start AfterNight with the environment variable `AFTERNIGHT_EXTENSION_REPOSITORY_OFFLINE` set to `1`.
- To write your own, read the
  [guide for authors](https://github.com/emruiz81/afternight/tree/main/docs/extension-examples).
