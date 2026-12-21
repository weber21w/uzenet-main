# Resident flash migration: all-map ADPCM4 candidate

This is an isolated **ADPCM4 candidate containing all 29 gameplay maps**, not the production
replacement or the completed assembly migration. The existing files in
`default/` are preserved. Build from the MegaBomber directory:

```sh
make -C resident
make -C resident native
make -C resident layout
make -C resident check
```

The build uses AVR GCC 7.3 at
`/home/datastream/toolchains/avr-gcc-7.3/bin`; `AVR_BIN` overrides that directory.
The emulator checks use `/home/datastream/dev/cuzebox-ex/cuzebox` and its
localhost API. Test results go into new directories under
`build/resident-allmaps/`. `build-report.json` records source hashes and the
exact asset-bundle input. The build reuses the existing generated graphics and
the saved ADPCM4 release's title/cache payload; it does not regenerate audio.

For an **emulator trial**, put only
`build/resident-allmaps/MGABMB4X.UZE` in an isolated SD directory, preserving
that filename. It is one padded UZE: packrom `dependency=` embeds the map
records, existing title/cache payload, and 29 page descriptors. No runtime
DAT, HEX, map, ELF or descriptor sidecar is needed. The emulator requires the
exact existing `default/Bootloader.hex`, enabled as its resident bootloader;
the UZE does not install boot firmware. Hardware deployment has not been
validated.

The original Mode-1 title performs the initial cold launch. Choose LOCAL,
confirm setup, and use Left/Right to select any of the 29 maps. To
switch back, press Start during play, choose QUIT, confirm, then select the
other map from setup. All 29 maps are selectable in this candidate.
Returning to the Mode-1 title and the reset chord are not migrated; avoid them
in this trial.

## Flash and state boundaries

| Byte addresses | Ownership |
| --- | --- |
| `0000–1FFF` | Immutable resident vectors, supervisor, raster/mixer, palette and transport |
| `2000–EFFF` | Replaceable program/data slot: 208 pages of 256 bytes |
| `F000–FFFF` | Existing external bootloader, never programmed by this loader |

The assembly CRT initializes the kernel once on cold entry. A warm handoff
copies the selected FAT cursor into borrowed tile scratch, disables interrupts
and peripheral IRQ sources, and discards the old stack. The supervisor checks
the exact 88-byte boot page helper at `FF8C`, validates the descriptor CRC and
every incoming program page, compares every resident page, and validates slot
initialization bounds before allowing the first write. The descriptor and page
CRCs detect corruption; they are not authentication.

A second pass checks page CRCs again, skips equal slot pages, calls the helper
only for changed pages within `20–EF`, and compares every programmed byte.
The helper cannot be substituted by Zelda3's `FFAA` address: its tested boot
fixture has a different layout despite reporting the same version.

Resident raster/mixer state has fixed SRAM addresses. C interrupt services use
fixed resident dispatch stubs; new pointers are installed only after programming
finishes. Map-local initialized data and BSS are refreshed without invoking the
CRT or kernel initializer. Existing SPI-RAM mailbox code carries options and
network/cache ownership across the handoff. This is a new match in the selected
map, not a checkpoint migration of players and live bombs between maps.

SD/CRC/programming failures go to an entirely resident `SD ERROR / START RETRY`
screen. Its raster, font and controller polling do not call the old slot. Retry
reloads descriptors and validates the complete destination again, including
when one or more pages have already changed.

## Verification

The controller run passed all 29 maps and quit back to setup while breakpoints
forbid reset, resident cold entry, kernel initialization and full Bootlib
reflash. Full 64 KiB flash comparisons check the destination and unchanged
resident/boot regions. The MAP0 to MAP1 switch writes **192 pages**, skips **16 slot
pages**, and leaves all **32 resident pages** untouched. More shared gameplay
code still needs fixed placement before most map switches become small.

A CRC fault injected after successful preflight produces a genuinely mixed
image: page `20` is replaced before page `21` fails. The resident error raster
continues running. Real Start input retries successfully, writing the remaining
191 changed pages and skipping 17 slot pages, including the completed page.

`restore_background.S` is the first shared gameplay/kernel C routine migrated
to assembly. Both it and the previous C routine pass 592 native AVR cases,
covering counts 0–36, duplicate/edge offsets, exact VRAM contents and guards.
Each routine occupies 34 bytes. Over 500 full 36-tile restores the measured
regions use 243,510 assembly cycles versus 333,510 C cycles: **180 cycles saved
per full restore**, including identical loop/call overhead. This is an isolated
CPU measurement, not a whole-game frame-rate claim.

With the prototype flag disabled, a fresh production MAP0 flash image remains
byte-identical to the pre-change fresh baseline. Both saved production UZEs
retain their original SHA-256 hashes.

## Remaining migration

This does not yet convert all gameplay to assembly or replace the production
build. The next optimization boundaries are a fixed shared gameplay state/API and
engine services. MAP2/9/27 foreground helpers and MAP4/7 direct-color sprite routines now
live in the replaceable slot. All maps share the extended palette, including
MYSTERY CART entries. Reducing the resident reservation from 9 KiB to 8 KiB
recovers 1,024 program bytes per map; SANDMAN is largest at 59,920 bytes. The Mode-1 title needs its own resident raster
entry/exit design. MIDI, network transitions, complete stack/timing bounds,
additional SD/metadata/write failures, and reset recovery from a mixed slot
remain to be validated. A warm transition intentionally pauses raster/audio
during programming; it does not render uninterrupted while flash is busy.

The static layout check verifies all 29 linked slot headers, immutable resident
prefixes, SRAM bounds and 6,960 packaged page CRCs. The full controller run
records incremental progress and final recovery results in its verification JSON.

Accepted all-map controller and partial-write recovery evidence:
`build/resident-allmaps/check-1797233051699077694/verification.json`.
The run uses real controller navigation, checks all 64 KiB of flash at every
transition, preserves selected options and sampled caches, and never invokes
reset, cold initialization, or full-program Bootlib flashing.
