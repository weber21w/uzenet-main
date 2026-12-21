# Editable background PNGs

Fighting backgrounds are persistent **214 x 128 RGB PNGs** named
`panorama-{arena,boss,forest,plaine,throne}.png` under `resources/gfx`.
These are the build inputs for the scrolling stages, including both snake
pillars. Title and menu remain **160 x 128** `bg-title.png` and `bg-menu.png`.
Edit these files directly, save, then build normally. A normal build packs the
saved PNGs into `data/BARB-GFX.DAT`; it does not regenerate or overwrite them.
The editable PNGs are included in the published source archive.

| PNG | Scene |
| --- | --- |
| `panorama-arena.png` | Balcony with Drax and Marianna |
| `panorama-boss.png` | Boss fight, with Marianna above the balcony |
| `panorama-forest.png` | Forest |
| `panorama-plaine.png` | Mountains/plain |
| `panorama-throne.png` | Throne and seated Marianna |
| `bg-menu.png` | Menu |
| `bg-title.png` | Title |

Images are already at display resolution: the build applies no further
cropping or scaling. Keep the dimensions above. The old cropped `bg-*.png`
fighting scenes remain as import references; edit `panorama-*.png` for game
changes. Use nearest-neighbor zoom in your
editor to see the actual pixels. The corresponding 16-color RGB palette strips
are in `resources/palette/*-palette.png`. The packer maps painted colors to the
nearest available palette color. Slots 6 and 9 are reserved for enemy colors
and never used by backgrounds; shared actor and blood colors retain their
existing meanings. Use the existing scene palette for predictable results.
The local frontend draws a menu panel over rows 32..127 of `bg-menu.png` and a
Press Start prompt on the title; menu artwork above row 32 remains visible.

The original canvases remain untouched in `reference/amiga-assets`. The custom
throne/balcony references are in `reference/custom-assets`. Only run
`python3 tools/rip_amiga.py` when deliberately regenerating the PNGs from
those references: it overwrites manual PNG edits. The graphics-source test
audits the prepared reference conversion; after intentional manual edits,
differences from that reference are expected. Normal builds still accept the
edited PNGs.
