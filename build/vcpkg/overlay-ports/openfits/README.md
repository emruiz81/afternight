# OpenFITS overlay

OpenFITS 1.0.0, the library the engine reads and writes FITS files with, is not in the vcpkg registry, so this overlay
builds it from its published release: the tag `v1.0.0` at the commit it resolves to, the same release
`build/scripts/msvc/_build_openfits.bat` and `build/scripts/linux/_build_openfits.sh` build for the Premake build. It
is adapted from the port the library keeps in its own `packaging/vcpkg`, which builds the checkout it lives in; this
one fetches the release instead.

It is a shared library on both platforms, built by the library's own CMake project against the triplet's zlib, without
its optional oneTBB: the engine runs parallel work only through its own scheduler. On Linux the triplet's libraries
are static archives carried inside it, and the port refuses a build whose dynamic symbol table exports any of theirs.
There it is compiled by Clang, as the product is and as the Linux script compiled it, not by the system's GCC the triplet
would leave CMake to find: a library from another compiler exports other weak definitions, and every binary linking it
exports them in turn.

Remove this overlay when the vcpkg checkout's registry carries `openfits` at this release or later, and move the root
`vcpkg.json` to the registry's port.
