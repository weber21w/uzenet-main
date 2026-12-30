# Pass 26 - Jaguar Doom geometry

The Doom 1 map builds now use the smaller Atari Jaguar Doom versions as their
pre-generated geometry source:

| Uzebox map | Jaguar lump | Vertices | Subsectors | Nodes | DM starts | Estimated compact bytes |
|---|---:|---:|---:|---:|---:|---:|
| E1M1 | MAP01 | 399 | 204 | 203 | 5 | 12,472 |
| E1M2 | MAP02 | 842 | 397 | 396 | 10 | 26,027 |
| E1M3 | MAP03 | 804 | 377 | 376 | 9 | 23,570 |

For comparison, running the same Pass-26 compact packer over the PC Doom 1 maps
produces approximately 14,010 / 28,537 / 27,106 bytes respectively. The Jaguar
geometry therefore saves about 1.5 KiB on E1M1, 2.5 KiB on E1M2, and 3.5 KiB on
E1M3 while retaining all original deathmatch starts in these console maps.

`tools/gen_iwad_map.py` now auto-detects Jaguar Doom WADs, reads their big-endian
header/directory, clears the compression flag from lump names, and LZSS-decodes
compressed lumps. Map payload records remain parsed as Doom little-endian map
records.

The Pass-25 Mode-23 zero-copy pointer flip is intentionally unchanged. The bad
video observed only after the ROM exceeded the packed Uzebox program limit is
treated as an oversize-image symptom rather than a framebuffer race.

## Oversize ROM guard

The previous `.uze` rule prefixed `packrom` with `-`, which tells Make to ignore
packrom failure. Pass 26 removes that prefix and adds a hard `check-size` gate at
61,440 program bytes (`.text + .data + .bootloader`). An oversize build now
fails before producing/accepting a `.uze` instead of allowing an invalid or stale
image to be mistaken for a successful build.
