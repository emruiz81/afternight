---
kind: reference
search: [download, uninstall, update, upgrade, setup, latest version, system requirements, requirements, memory, ram, processor, avx2]
---
# Install AfterNight

Version <version>. Free, for 64-bit Windows and Linux.

[**Download for Windows** Windows 10 or 11, about 330 MB](https://github.com/emruiz81/afternight/releases/download/v<version>/AfterNightUserSetup_<version>.exe){ .btn .btn-primary }
[**Download for Linux** Ubuntu 26.04 or newer, about 510 MB](https://github.com/emruiz81/afternight/releases/download/v<version>/AfterNight-<version>-x86_64.AppImage){ .btn .btn-primary }
{: .downloads }

Installing for every user of a Windows PC? Use the
[all-users installer](https://github.com/emruiz81/afternight/releases/download/v<version>/AfterNightSetup_<version>.exe). Older versions are on
[GitHub](https://github.com/emruiz81/afternight/releases).

## Windows

1. Run the file you downloaded.
2. If Windows says "Windows protected your PC", choose **More info**, then **Run anyway**. The installer is not signed
   yet.
3. Follow the wizard. AfterNight opens when it finishes.

To update, run the new installer. Your settings are kept. To remove AfterNight, uninstall it in the Windows settings.

## Linux

1. Make the file executable: `chmod +x AfterNight-<version>-x86_64.AppImage`
2. Double-click it. Nothing is installed: AfterNight runs from that one file.

To update, download the new file. To remove AfterNight, delete it.

## If it does not start

| Where | What to do |
| --- | --- |
| Windows or Linux | See **Your computer** below. |
| Linux, a FUSE error | Install the `fuse3` package, or start the file with `--appimage-extract-and-run`. |
| Linux, a GLIBC error | The system is too old. Use Ubuntu 26.04 or newer. |

## Your computer

It needs a processor with [AVX2](../reference/glossary.md#avx2), as almost every computer since 2015 has, and a screen of
at least 1280 x 720. The more memory it has, the larger the images you can stack. The graphics card is not used, and the
internet only for extras such as star catalogs.

Next: [First steps](first-launch.md)
