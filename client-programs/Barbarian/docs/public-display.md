> The two-edition workflow remains current. Later sound-cue fixes and current
> ROM hashes/budgets are recorded in [restored audio cues](restored-audio-cues.md).
> The hashes and budgets in this initial edition checkpoint are historical.

# Public-display and original editions — 6 November 2026

The public-display edition removes wound sprays, decapitation sprays and head
splash effects, body/head pools, dragging trails, and sword stains. Fatal neck
strikes still win immediately, zero health, select the victim's next HUD slot,
and award the existing 250-point bonus. They enter the existing normal knockout
states 78/79 instead of decapitation states 80/81. The ordinary intact-body
fall, victory, gnome cleanup and next-round flow then run unchanged. Heads are
not drawn, and stale/debug decapitation poses are defensively rendered as the
intact settled corpse. The death-bell schedule, pause handling, ordinary damage,
controls, music, and edited artwork remain supported.

The original edition retains blood and decapitation. Neither edition has a
runtime unlock sequence. The choice is compiled with `BARB_PUBLIC=0` (default)
or `BARB_PUBLIC=1`. The generated timeline files include both alternatives;
`tools/build_timelines.py --check` verifies them normally. Reference source is
unchanged. The edition flag participates in the UzeNet compatibility fingerprint,
so public and original editions cannot share a match with differing fatal states.

## Build and deployment

From the game directory on this Linux machine:

```sh
env UZENET_DIR=/home/datastream/dev/uzenet-master/custom-firmware make -C default editions
```

Deploy `default/BARBARIN.UZE` for full blood/decapitation and
`default/BARBCENS.UZE` for the censored edition. Either or both can be placed
on the SD root, retaining those filenames. Each edition opens its own file.
**Each UZE alone contains everything that edition needs.** Both are padded to
the same 60 KiB application boundary and include the concatenated asset payload
through packrom `dependency=`. ELF/symbol/map files and `BARBDATA.DAT` are build
intermediates. Both UZEs are 325,665 bytes. Debug artifacts remain under
`default/editions/{original,public}/`, with the corresponding ROM filenames.
Hashes and filenames are recorded in `default/editions/editions.json`.

For one edition, use `make -C default BARB_PUBLIC=1` (public) or the ordinary
`make -C default` (original), with `UZENET_DIR` set as above.

## Current artifacts and budgets

See the latest [handoff](../HANDOFF.md) for hashes and validation. The original
has 110 flash bytes free; the censored edition has 2,704. Both use 3,666 bytes of
static SRAM and have 86 SPI RAM bytes free.

## Validation

Evidence and the preserved previous ROM/source files are under
`build/public-display-20261106/`. `check_public_display.py` drives the actual
compiled AVR editions with a 128 KiB SPI RAM configuration. It covers 16 combat
fixtures per edition (both victims/orientations, fatal strikes, ordinary sword
hits and fatal kicks), 32 corpse/cleanup fixtures per edition, and the public
wound/bell/rollback/defensive-render cases. Public background memory stays
unchanged through blood-eligible events; actor records have no wound/stain flags
or head/decapitation poses. `native/public/corpse.png` was visually inspected.
Native sync periods are 910/1820 clocks and low widths 68/136/774 in both editions.

The default-rule reference test passes 2,642,784 complete logic comparisons.
Existing blood tests pass their pixel, foreground, rewind, wound, head and trail
cases; blade tests preserve all 46 masked poses and stain progression. Linked
SPI, raster and mixer checks run separately for each edition. Mixer paths remain
244 clocks including call overhead, with the same edge at clock 127.

Reproduce the edition-specific emulator checks after `make editions`:

```sh
python3 tests/check_public_display.py --emulator /home/datastream/dev/cuzebox-ex/cuzebox
```

These are local builds; nothing was uploaded or published. Existing worst-case
render latency work remains unfinished; this edition change makes no new frame
rate guarantee.
