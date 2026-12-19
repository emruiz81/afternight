# LibRaw overlay

Copied from the repository's pinned `vcpkg/ports/libraw` 0.22.2 port. The LibRaw-cmake commit, its
patches and the licences are unchanged. AfterNight moves the release to 0.22.3 of 2026-10-24, adds port
revision 1 and one optional feature, `x3f`, mapping to the upstream `ENABLE_X3FTOOLS` CMake option, and
applies five commits of LibRaw's master branch that no release carries yet. Both platform dependency
scripts select `x3f` so full-colour Foveon RAW files are actually supported by the decoder.

The five commits repair advisories a hostile RAW file reaches through the engine's ordinary open, whose
review is in `build/scripts/tools/safety_register.txt`; each patch is the upstream commit as GitHub
serves it, applied in this order:

- `86c4d21b` and `42f89c16`: a Canon CR3 plane wrote past its output buffer (CVE-2026-150694);
- `491ad238`: a CR3 frame or track without a sample table was dereferenced (CVE-2026-150718);
- `d270dbf5`: Sony's YCbCr lossless JPEG read past its Huffman table (CVE-2026-135167);
- `b41cbbd6`: a TIFF NewSubfileType of the wrong type was converted out of range (CVE-2026-88387).

The private `afternight-libraw` port applies the same five files from this directory before its own
patches. Drop each patch when the pinned release contains its commit, and keep the two ports on one
release.

The X3F implementation is already in LibRaw and carries Roland Karlsson's BSD-style licence;
LibRaw's installed copyright file includes that notice. OpenMP is not enabled. Keep this overlay
and both install commands together when updating the pinned LibRaw dependency.
