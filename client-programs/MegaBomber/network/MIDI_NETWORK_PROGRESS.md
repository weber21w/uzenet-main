# MIDI resident networking

Build 24 is the current MIDI release. It keeps trophies, setup, and same-map rematches in the loaded arena.
See [MIDI_NO_ROUND_FLASH.md](MIDI_NO_ROUND_FLASH.md) for the SPI sprite cache,
unchanged MIDI streaming, packaging, and current validation.

Build 30 is the audio candidate with smoother AVR menu-bass timing and build
29's restored menu pluck, plus build 28's
restored title bell melody and sine fills and build 27's louder title/menu
instruments and audited SNES pitch
matching. It retains build 26's quieter title percussion, sharper
title envelopes and naturally decaying menu parts, plus build 25's approved
sound effects, shared S07/X01 landing, and title/menu instrument tones. See
[MIDI_SFX_AND_MENU_TONES.md](MIDI_SFX_AND_MENU_TONES.md) for the listening
comparisons, assembly music-cache refill and candidate validation.

The preceding audio changes are described in
[MIDI_BELL_GLIDE.md](MIDI_BELL_GLIDE.md) for SNES-derived opening bell bends and tuning,
[MIDI_BOMBING_RING.md](MIDI_BOMBING_RING.md) for the matched bell tone and natural opening ring-out,
[MIDI_BOMBING_OPENING.md](MIDI_BOMBING_OPENING.md) for the restored late bell and louder, slower-decaying opening notes,
[MIDI_BOMBING_PUNCH.md](MIDI_BOMBING_PUNCH.md) for the stronger late bell and clearer high counterline,
[MIDI_BOMBING_ENVELOPE.md](MIDI_BOMBING_ENVELOPE.md) for clearer note attacks and controlled decays,
[MIDI_BOMBING_MELEE.md](MIDI_BOMBING_MELEE.md) for quieter drums, a grittier restored bass and both polished standard themes,
[MIDI_FIRST_REPLY.md](MIDI_FIRST_REPLY.md) for balancing the quieter first answer,
[MIDI_FIVE_NOTE_REPLIES.md](MIDI_FIVE_NOTE_REPLIES.md) for the two five-note answers after the lead pauses,
[MIDI_PERCUSSION.md](MIDI_PERCUSSION.md) for distinct drums and the approved clearer rhythm wave,
[MIDI_SUPPORT_BALANCE.md](MIDI_SUPPORT_BALANCE.md) for the supporting parts and direct AVR recordings,
[MIDI_ALT_MELODY.md](MIDI_ALT_MELODY.md) for alternate melody priority and slides,
[MIDI_TROPHY_ENDING.md](MIDI_TROPHY_ENDING.md) for the shorter trophy sound, and
[MIDI_AUDIO_COMPLETE.md](MIDI_AUDIO_COMPLETE.md) for the inherited audio refresh.
The remaining sections retain build-7 architecture and acceptance history.
The shared menu/result flashing described below is superseded by build 24.

MIDI now uses the same four-byte Ready-start pipeline as EX: shared host
settings and map selection, any human advancing trophies, distributed CPU
planning, rolling in-band checksums, and two neutral exchanges before play.
MIDI and EX retain separate compatibility IDs and rooms.

The single deployment file is
`build/resident-midi-network-pipeline/MGABMBER.UZE`. Its packrom `dependency=`
payload contains all 29 arenas, cached assets, a shared menu/result overlay and
page metadata. The header advertises two 64-KiB SPI banks (128 KiB). No runtime
sidecars are required. Original music, sound effects, graphics and RAM-tile
capacity are retained.

## Published release

Published to uzenet.us on 2026-12-15 as official catalog entry 20, MIDI build 7:
[MGABMBER.UZE](https://uzenet.us/downloads/megabomber-midi-online-20261215/MGABMBER.UZE).
Both the direct download and catalog download were fetched over public HTTPS
and matched the accepted 2,052,608-byte package, SHA-256
`ac62775201b461e868805a7463c09aed8a1ab6a417dc36955677fc159cc62067`.
The optional source archive also matched. EX catalog entry 21 remains build 7
with its existing hash. Publication and public verification are recorded in
`build/publish-midi-network-20261215/publication.log` and
`build/publish-midi-network-20261215/public-verification.json`.

## Flash layout and transitions

MIDI's immutable prefix occupies 0000..13FF (5 KiB), with arena/menu code in
1400..EFFF and the bootloader protected at F000..FFFF. The inline mixer, UART,
raster and assembly loader remain resident. A dispatch pointer selects the new
overlay's `ProcessMusic`; the loader silences old wavetable addresses before
resuming video. The shared prefix is identical across all 30 links.

Setup, map selection and trophies use internal overlay 29; this recovers enough
program space for the biggest arenas without dropping audio or graphics.
Record 1 holds that overlay so the original title can launch it. Arena 0 is
appended after the original cached asset tail; arenas 1..28 keep their original
record positions. Metadata follows the appended arena. Menus still offer only
29 playable maps. All warm transitions preserve the live ESP session and
transaction tag, with no reset, cold kernel initialization or full boot flash.

A one-shot mailbox preserves result phase, score, player portraits and source
arena. Nonfinal results return to the same arena with its score and music theme;
final results stay in setup. A cold title entry rejects stale UI state. All
FAT traversal for MIDI handoffs runs inside the resident loader with interrupts
quiesced. Earlier foreground FAT traversal produced a return-handoff CRC fault;
the corrected path is covered by complete local and online sweeps.

## Validation

- `final-layout.log`: 30 layouts and 7,200 page CRCs, protected prefix, linked
  service-pointer/SRAM bounds, exact packaged images and single-file dependency.
- `final-header.log`: 360 actual AVR metadata guard cases, including both the
  highest legal flash end and one-byte overflow.
- `final-boot.log`: 175 actual AVR boot-helper guard cases; both known helper
  implementations pass, and single-byte corruption/unknown helpers fail.
- `transport.log` / `ownership.log`: MIDI and EX portable adapters, delayed pads,
  retries, tag wrap, menus/results, checksum corruption and all 15 human masks.
- `final-results.log`: paired MAP2, a ten-second settled measurement at 60.0
  updates/s on both clients, and three victories with remote Start advancing
  both clients after every trophy. Only the third victory returns to setup.
- `final-stack.log`: paired SANDMAN, 60.0 updates/s on both clients, no network
  fault and no writes to the first 16 bytes above BSS. Its static stack reserve
  is 221 bytes; this guard run is not an exhaustive worst-case stack proof.
- `ex-regression/verification.json`: EX MAP0 and MAP2 rebuild byte-for-byte
  identically after the shared source changes.
- `final-online-sweep.log` / `final-local-3.log`: all 29 online and local
  arenas passed. Every online arena wrote exactly the changed pages. The local
  sweep disables CPU planning after entry to prevent unrelated autonomous fast
  wins; ordinary CPU play remains active in local results and online tests.

All paths above are relative to `build/resident-midi-network-pipeline/`.
The online sweep uses the public browser's known FFAA boot helper. The local
and result tests also exercise the bundled FF8C helper. Each test owns its
emulators and private Room where applicable. Acceptance requires the same UZE
SHA-256 in every final run. Image identity is checked by complete live flash
CRC before reading a new overlay's state; its first header page can appear
before the remaining pages finish programming.

Sweeps enter setup using controlled, equal-boundary fixtures. They do not test
a physical online pause/QUIT flow; online pause remains disabled. Runtime
validation is local AVR emulation. Hardware, WAN and four-console runtime are
not qualified; online late joins and CPU replacement remain disabled.

## Rebuild

With GCC 16.1 selected through `AVR_BIN` (and on `PATH` for verification tools):

```
python3 resident/build.py --pipeline --midi
python3 resident/check_layout.py --pipeline --midi
python3 resident/check_header_native.py --pipeline --midi
python3 resident/check_boot_native.py
python3 tools/test_network_pair.py --midi --pipeline --realtime --first-map 2 \
  --warmup 2 --duration 10 --results \
  --rom build/resident-midi-network-pipeline/MGABMBER.UZE \
  --elf .resident-midi-network-pipeline-map29/resident.elf
python3 tools/test_midi_local.py --map 2 --results --sweep
```

Builds can be split into `--maps` groups, followed by `--frontend-only --maps 0`
and `--package-only`. `--measure` permits diagnostic oversized links only for
an explicit subset and cannot package an all-map release. Final packages must
pass the normal guarded layout checks.
