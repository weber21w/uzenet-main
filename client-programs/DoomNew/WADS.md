# Map data

The default bundle uses these generated headers and support blobs:

| Setup entry | Source map |
| --- | --- |
| E1M1 | Jaguar Doom MAP01, displayed as E1M1 |
| MAP01 | Doom II MAP01 |
| MAP07 | Doom II MAP07, Dead Simple |
| MAP32 | Doom II MAP32 |
| GDM03 | Gothic Deathmatches MAP03 |
| DW501 | DWANGO5 MAP01 |

`tools/build_flash_bundle.py` defines the bundled map list. Hot BSP and seg
records remain in flash. The bundle includes generated navigation, collision,
preview, and bounds data in its asset region.

`tools/gen_iwad_map.py` reads PC and Jaguar Doom-format WADs and generates
compact map headers and support blobs. Other supplied headers support explicit
single-engine and catalog configurations; their presence does not add levels
to the default launcher.

Door actions are normalized to the supported runtime mover. Dead Simple's
enemy-triggered sector changes are applied to the generated geometry so the
arena is accessible without monster-kill triggers. Conversion also provides
map-specific access adjustments for the E1M1 courtyard and MAP01 exit area.

Source WADs are local inputs under `iwads/` or `wads/` and are excluded from Git.
The default build uses supplied generated map data and does not read WADs.
Map regeneration and WAD-dependent checks require the appropriate source WAD.

GDM03 uses cache-friendly vertex numbering. Regenerate its supplied data with:

```sh
python3 tools/gen_iwad_map.py --wad wads/GOTHICDM.WAD --map MAP03 \
  --display-name GDM03 --output maps/doom_map_gdm03.h \
  --support-output data/doom_gdm03_support.bin --support-uze-name DWGDM03.UZE \
  --vertex-cache-size 32
```

This preserves coordinates and segment order, including the linedef/split
vertex partition used by the renderer's NOVT flags. Other maps keep their
existing numbering until separately benchmarked.
