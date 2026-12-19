# Expat overlay

Copied from the repository's pinned `vcpkg/ports/expat` 2.9.0 port. Only the version and the upstream archive hash
move, to Expat 2.11.0 of 2026-11-23.

Expat is not a dependency any source of the engine names: Exiv2 loads it to decode an XMP packet, and Exiv2's TIFF and
Exif decoders decode one wherever a file carries it, so a hostile TIFF or JPEG reaches Expat through the engine's
metadata read. 2.9.0 is inside advisories that 2.10.0 and 2.11.0 fix: billion-laughs protection that detects too late
(CVE-2026-115506), a parser reset that loops (CVE-2026-113351), a NULL dereference on an external entity
(CVE-2026-117610) and a signed overflow in attribute storage (CVE-2026-118370). Upstream's own README still says Expat
has unfixed security issues (libexpat issue 1160); the review records that too. The review is in
`build/scripts/tools/safety_register.txt`. Remove this overlay when the pinned vcpkg checkout provides 2.11.0 or later.
