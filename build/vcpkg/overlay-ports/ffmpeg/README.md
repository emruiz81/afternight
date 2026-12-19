# FFmpeg overlay

Copied from the repository's pinned `vcpkg/ports/ffmpeg` 9.0.2 port. Every feature, dependency and licence is
unchanged; the version and the upstream archive hash move, to the FFmpeg 9.0.3 point release of 2026-11-28. Thirteen of
the port's fourteen patches apply to it unchanged. `0052-fix-disable-unstable-swscale-link.patch` goes: it keeps the
legacy swscale path linkable when FFmpeg is configured with `--disable-unstable`, which the port does for Windows ARM64
alone. 9.0.3 already moves `ff_sws_chroma_pos` out of the unstable block, which is that patch's change to
`libswscale/format.c`, and its other half, in `libswscale/graph.c`, matters only to an ARM64 build with Vulkan, which
this repository does not make.

FFmpeg 9.0.2 is inside 205 advisories published from 2026-09-23 to 2026-12-14, and 9.0.3 carries the fix for 167 of
them - among them a heap write in the MPEG-1/2 decoder under slice threading (CVE-2026-145314), a decoder the engine
admits, and the encoder wrapper's check of a frame larger than the encoder (CVE-2026-125204). The review, the advisories
and what each reaches are in `build/scripts/tools/safety_register.txt`. Remove this overlay when the pinned vcpkg
checkout provides 9.0.3 or later, and update the version in `build/scripts/tools/dependencies.txt` and the review in
the safety register with it.

`0100-upstream-60bc31fcf-jpegls-16-bit-line-interleaved.patch` is FFmpeg master's commit 60bc31fcf as GitHub serves
it. JPEG-LS decoding read a 16-bit line-interleaved scan as 8-bit samples and left the rest of each GRAY16 row as the
heap held it (CVE-2026-125243), and the MJPEG decoder the engine admits hands a JPEG-LS frame to that code. No
release carries the repair yet; drop the patch when the pinned release contains the commit.
