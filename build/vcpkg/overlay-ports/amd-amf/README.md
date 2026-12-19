# AMD AMF headers overlay

Copied from vcpkg's own `ports/amd-amf` at commit `f02d946abd` ("[amd-amf] Fix hash", microsoft/vcpkg#54473, 2026-10-20),
which is the pinned checkout's 1.5.3 port with one change: the SHA-512 of `AMF-headers-v1.5.3.tar.gz`, and port
revision 1.

AMD replaced that release asset on 2026-10-16, after the v1.5.3 release of 2026-09-29, so the hash the 2026.10.16
checkout pins names an archive GitHub no longer serves and the install stops before FFmpeg's `amf` feature is built.
The replacement is 88,584 bytes and its SHA-512 is the one vcpkg's fix pins. Nothing else in the port moved.

These are headers only: FFmpeg's AMF encoder includes them and loads AMD's runtime from the display driver when a
person picks that encoder. Remove this overlay when the pinned vcpkg checkout provides amd-amf 1.5.3 port revision 1
or later.
