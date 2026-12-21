# MegaBomber Pass 228 — single composite release

The runtime layout was already the intended fixed-slot design.  This pass makes the build output match it.

Each bootable map record is exactly 61,952 bytes (121 sectors):

- 512-byte `.UZE` header
- up to 60 KiB program payload, padded with `0xff`

The final edition file is laid out as MAP0, MAP1, ..., MAP21, followed by the fixed asset region and optional ADPCM payload.  Therefore MAP N starts at sector `121*N` from the beginning of the outer UZE.  The header is retained for every map so resident Bootloader5 can boot a child directly; using raw 60 KiB records would require a custom flasher.

`make maps` still leaves the 22 map files for development.  Normal `make release`, `release-adpcm`, and `release-adpcm4` remove their temporary per-map UZEs only after the final composite passes `verify_bundle_identity.py`.  Set `KEEP_MAP_UZES=1` to retain them.
