# Build status

## Pass 62 EX cold-title preload skip

The EX boot/title cache no longer copies the level sectors that the title music
immediately overwrites. On a cold title preload, `TorPrepareTitleCache()` now
copies only the resident level tail starting after the sector-rounded title
span, then overlays the title at `SPIROFF_AUDIO_START`.

With the current resource layout this skips the 127-sector level prefix during
the initial foreground preload and copies only the 120-sector level tail before
the 127-sector title overlay. Starting a match still repairs the overwritten
127-sector level prefix using the existing title-to-level repair path, so the
fast match-start behavior is preserved.

Regression coverage was added in `tools/test_pass62_title_preload_skip.py`, and
the older audio-cache regression was updated for the level-tail-first preload.

## Pass 61 BASE-safe title attract timeout compile fix

The Pass 60 title attract timeout now compiles for both ROM variants. The EX
build still derives `TOR_TITLE_MUSIC_FRAMES` from `TOR_ADPCM_TITLE_BYTES`,
2-bit ADPCM four-samples-per-byte packing, and `MIX_BANK_SIZE`, so EX attract
mode waits exactly three title-song loops. The BASE build does not expose the
EX-only ADPCM resource constants, so it now uses the matching known 990-frame
title-loop fallback before applying the same three-loop multiplier.

This fixes the BASE `make` failure where `TOR_ADPCM_TITLE_BYTES` was referenced
while building `TOWRUB.uze`. Regression coverage was added in
`tools/test_pass61_base_title_timeout_guard.py`.

## Pass 60 title-loop attract timing, title-cache audio silence, and ESP startup direction

The title attract timeout is now derived from the title ADPCM stream length
instead of a fixed 30 seconds. `TOR_TITLE_MUSIC_FRAMES` computes the playback
length from `TOR_ADPCM_TITLE_BYTES`, the 2-bit ADPCM four-samples-per-byte
packing, and `MIX_BANK_SIZE`; `TOR_ATTRACT_TIMEOUT_FRAMES` is exactly three
title-song loops. With the current 64,791-byte title stream and 262-sample mixer
bank this is about 49.5 seconds, but it will track future title-song changes
automatically.

The EX cache-load path now silences the custom mixer before blocking title or
level cache repair. `TorPrepareTitleCache()` and `TorPrepareLevelCache()` both
call `TorQuietExMixerNow()` before any long `TorCopyResourceRangeToSpi()` work,
so the attract-mode all-dead return to title cannot leave the last gameplay or
SFX samples alternating in the two mixer banks while title music is being loaded.
The existing `START GAME`/`LOAD LOBBY` handoff drain now reuses the same helper.

For ESP8266 startup, the client now follows the lower-code deterministic path:
reset the ESP for a normal UzeNet entry, set the UART to the agreed 9600 baud
state immediately after reset, wait a bounded AP-join window, then verify
readiness at the server/protocol level. The AVR client no longer stores or
parses the `WIFI GOT IP` phrase. If the server probe succeeds, Wi-Fi, IP, TCP,
and protocol authentication are all known-good; if it fails, the existing coarse
step/error number is used instead of a large keyword table.

Regression coverage was added in
`tools/test_pass60_title_song_timeout_cache_audio.py`.

## Pass 58 EX audio handoff and ESP bootload notes

The EX build now drains the short menu ADPCM voice before any long load or
bootloader handoff. `TorQuietExAudioBeforeLoad()` waits up to sixteen frames
for the menu SFX voice, explicitly stops SFX/music state, clears both custom
mixer banks, and primes the inactive bank with silence. This prevents the last
menu-click/menu-blip samples from alternating between the two mixer banks while
`START GAME` repairs the level cache or while `LOAD LOBBY` enters
`Bootld_Request()`.

The fix is deliberately low-resource: it adds no persistent SRAM and exposes
only two tiny mixer helpers, `TorAdpcmSfxIsPlaying()` and `TorAdpcmSfxStop()`.
The longest current menu SFX is under eight video frames, so the sixteen-frame
cap gives margin while keeping the start transition short.

ESP8266 preservation across a bootloaded ROM is electrically possible only if
the ESP reset pin is controlled solely by the AVR I/O line used here (`PD3`)
and is not tied to the ATmega reset line. However, the current UzeNet client
intentionally drives `PD3` low in `UN_STEP_RESET`, and transparent UART mode
would treat normal `AT` setup text as TCP payload unless the old ROM exits
transparent mode first. A no-reset ROM handoff therefore needs an explicit
UzeNet disconnect/escape path before bootload, and the receiving ROM must avoid
resetting the ESP on startup.

Regression coverage was added in `tools/test_pass58_ex_audio_handoff.py`.

## Pass 57 UzeNet diagnostics and warning cleanup

This checkpoint fixes the AVR warning burst caused by several short menu labels
being emitted through inline `PSTR()` instances. The affected labels are now
named `PROGMEM` constants, so the compiler no longer reports the synthetic
`__c` object as an uninitialized program-memory variable for UZENET, SCORING,
MATCH, GHOSTS, or BACK TO TITLE. The same constants are reused by the local and
UzeNet setup menus.

The `JOIN ANY` path now leaves a visible diagnostic screen instead of returning
silently to the title. A rejected `JOIN ANY` RSVP is tracked separately from the
initial passive RSVP probe and is surfaced as `UN_ERROR_NO_ROOM` / ERROR 5. Any
UzeNet setup failure now prints both the client error number and the current
state-machine step before returning to the title, so hardware testing can tell
whether the failure is ESP boot, TCP connect, server/protocol, TX overflow, or
no-room rejection.

The default Makefile still builds both ROMs: `make` enters `base` and `ex`,
producing `TOWRUB.uze` and `TOWRUBEX.uze`. Use `make base` or `make ex` for a
single target.

Regression coverage was added in
`tools/test_pass57_uzenet_joinany_diagnostics.py`.

## Pass 56 compact UzeNet client resource cleanup

The compact EX UzeNet client is now smaller on the AVR side without changing
the Pass 54 room-server wire protocol. The client no longer mirrors the
eight-byte host suffix and eight-byte password into SPI RAM; those EEPROM bytes
are read directly only while connecting, before gameplay. This removes the
credential cache helpers and leaves only the transmit spill buffer in SPI RAM.

The SPI-RAM transmit spill area was reduced from 128 bytes to 64 bytes. The
longest queued command is the 43-byte `AT+CIPSTART` line with an eight-byte host
suffix, so the smaller buffer still covers every single foreground-generated
message with margin. Room metadata was packed into one flag byte, saving two
SRAM bytes while retaining one remote pad value per authoritative server slot.

The binary parser now keeps a remaining-byte countdown for active messages
instead of recomputing payload length on every payload byte. It still accepts
the same messages: RSVP result, match start, server-stamped pad data, player
death, room return, and room-left/error recovery. Malformed match starts now
fail into the existing server-error path rather than installing an impossible
local slot.

Regression coverage was added in `tools/test_pass56_uzenet_resource_cleanup.py`.

## Pass 55 UzeNet multi-slot client input

The compact EX client now retains one most-recent remote pad value per server
slot instead of one shared remote pad. Server-stamped `PAD_DATA_SIMPLE` events
index this four-entry table directly, and room/match boundaries clear the table
so stale peer input cannot leak into the next RSVP. Gameplay reads are bounded
by the match's announced slot count. This keeps the current two-player default
unchanged while making externally arranged 3-4 player RSVPs behave correctly.

No room-server wire change was required; the supplied Pass 54 server already
relays the authoritative sender slot in compact pad events. The new regression
`tools/test_pass55_uzenet_multislot.py` locks the client-side storage and bounds
checks to the server protocol.

## Pass 54 asynchronous UzeNet client/server profile

The Pass 53 AI route classifier now permits pit fallbacks only while escaping
the explicitly targeted vertical-beam column. Ordinary danger handling may
choose only immediately supported terrain, preventing the new general-purpose
pit ranking from making bots more willing to jump into lava. Deliberate
climb-out behavior and island-interior preference remain.

The EX UzeNet client was replaced with a compact cooperative implementation
matched to the supplied `uzenet-room` server:

- connection/login/RSVP work runs once per foreground frame after sprite
  restore and ADPCM mixing;
- host and password EEPROM bytes are read directly only during boot/title
  connection, so gameplay performs no EEPROM access and no credential cache is
  reserved in SPI RAM;
- an externally armed, identity-reserved RSVP skips the title and enters room
  setup;
- the title's UZENET menu offers JOIN ANY, LOAD LOBBY, and BACK;
- JOIN ANY joins a compatible room or creates the default two-player room;
- the server distributes shared rules, match length, player slot, and seed;
- local input is applied immediately and sent only when it changes;
- remote input is consumed asynchronously, with no lockstep wait or pad
  history;
- each client is authoritative only for its local player's death;
- completed matches return both players to the same room setup for rematches,
  while leaving returns to the title.

The compact client now reserves only a 64-byte SPI-RAM transmit spill buffer;
credentials are read directly from EEPROM only while connecting. Room/slot
metadata is packed into one byte, and the binary parser uses a remaining-byte
countdown instead of repeated payload-length dispatch. The existing kernel UART
rings remain 16 RX + 8 TX bytes. The old 1 KiB TX queue, 1 KiB RX queue, name
table, pad history, sync state, and UDP requirements are absent.

The matching server profile keeps identity, ROM-scoped RSVP membership,
stable slots, readiness, and rematches generic. It immediately relays
authenticated input/death events and does not simulate the game. Optional
game-specific processing remains a server-side profile/sidecar concern, with
no tunnel framing charged to the AVR wire.

All 30 game regressions pass. The compact AVR client passes a strict host C
syntax check; a full AVR link still requires the local Uzebox toolchain. The
modified room server builds with `-Wall -Wextra` without warnings and passes
its compact-protocol regression.

## Pass 53 compact AI route preferences

The one-bot-per-frame scheduler remains unchanged. Emergency movement now
uses four byte-sized route classes: supported terrain, escapable pit, trapped
pit, and no landing. A trapped pit is selected only when every better survival
route is unavailable. Bots that do land in boxed-in pits deliberately face and
climb an exposed wall instead of relying on the old random facing-side probe.

Committed movement also turns inward before entering an island's outer two
tiles when the opposite direction has more than two tiles of runway. This is a
preference rather than a restriction, so narrow islands and necessary hazard
escapes remain usable. The implementation does not restore Pass 37's 16-bit
route scores or multi-bot-per-frame planning.

## Pass 52 warning cleanup

The generated tile, sprite, and compressed-map arrays retain their
`const unsigned char` declarations, with explicit read-only casts only where
the kernel APIs accept `const char *`. Repeated `PSTR()` values for PAD, ON,
OFF, and the Uzenet lobby label are now shared file-scope program-memory
constants, avoiding AVR-GCC 5.4's `-fmerge-all-constants` warnings without
dropping that flash optimization. The unused empty custom-font table is
removed because the common-font byte command is selected.

## Pass 51 EX no-channel ABI and Uzenet cleanup

The EX variant now defines `NO_CHANNELS=1`. In the supplied kernel this is the
guard that removes the stock `mixer.channels`, track, patch, and channel-4
state; the project custom mixer continues to provide the VSYNC ring buffer,
bank selector, sample output, and `process_music` entry point. The MIDI/base
variant retains the stock channel ABI.

The Uzenet client warning paths are also corrected: its flash CRC walks a
16-bit near-flash address instead of comparing a pointer to 50000, remote
joypad reads return their SPI-RAM value, and the common-font command is sent
as one byte rather than passed as a program-memory string pointer.

## Pass 50 corrected UART kernel flags

The EX build now enables the Uzebox UART with the kernel's `UART=1` master
switch and sets `UART_RX_BUFFER_SIZE=16` plus `UART_TX_BUFFER_SIZE=8`. The
incorrect `UART_RX_BUFFER=1` and `UART_TX_BUFFER=1` options are removed.

## Pass 49 all-2-bit EX audio

The EX audio path now uses only dconvert's 2-bit precedent-scaling format. The
1-bit decoder, codec selector, and associated branch/state are removed. The
title is 64,791 bytes (127 sectors) and still overlays the cached 126,063-byte
level stream, which was already 2-bit.

The supplied shortened click and blip sources encode to 162 and 469 bytes.
Together they leave 168 bytes between the SPI-resident Mode 3 restore list and
the persistent-variable area. Their second 2-bit voice can overlay either
title or level music, and `InGameMenu()` now triggers movement and confirmation
sounds while gameplay music continues.

## Pass 48 dual-ROM split

The project now links two isolated targets. `TOWRUB.uze` is MIDI-only and
requires no expansion hardware. `TOWRUBEX.uze` removes the MIDI engine and
patch data, links the supplied no-MIDI mixer, retains the Uzenet client, and
enables 16-byte RX plus 8-byte TX UART rings.

The EX Mode 3 build disables the 93-byte SRAM restore list and generates a
local video-engine translation unit whose blitter writes restore records to
SPI RAM. Sprite processing and background restoration bracket `WaitVsync()` in
foreground code, keeping all SPI transactions outside scanline timing.

Uzenet storage was moved out of the audio cache into the bank 1 tail. The
supplied click and blip effects are ADPCM resources in `TOWERUBL.DAT`;
their encoded bytes also occupy the bank 1 tail and a small second decoder
voice overlays them on the title stream.

The two packrom metadata files differ only where appropriate. The EX metadata
uses `spiram=2` and `esp8266=default`; the standard metadata advertises neither.

## Pass 47 title transition and score display

The SPI-RAM ADPCM mixer now observes the kernel's frame-changing `mix_bank`
selector through a volatile linker alias, snapshots it once per foreground
fill, and writes the opposite bank. A single fill cannot change targets if a
frame boundary occurs partway through its decode loop.

Every faded gameplay-to-title transition now stops both audio engines and lets
the stock VSYNC mixer replace both old banks before title playback begins. This
also runs when the high-score table is not dirty, addressing the intermittent
distorted title return that previously depended on whether an EEPROM save was
needed. EEPROM itself remains untouched during gameplay.

The game-over high-score table is now drawn inside a cleared bordered panel, so
the score rows no longer overwrite name-entry or victory text. The supplied
`data/pcm/intro.raw` is carried in this checkpoint and its generated DAT stream
passes the existing decoder verification. `default/eeprom.bin` is deliberately
absent so a blank-EEPROM test is not masked by an emulator image.

## Pass 46 UART SRAM headroom and forced MIDI test

This pass recovers 35 bytes of static SRAM relative to Pass 45 while keeping
all 31 RAM tiles, the always-SRAM lava restore strip, the complete cached
high-score block, and the linked Uzenet client:

- each bot's mutually exclusive direction/hold/pause state is encoded in one
  byte, saving 8 bytes across four players;
- the verified 0xA5-byte movement-script position uses `0xff` as its inactive
  sentinel, saving the separate 4-byte active array;
- high-score blinking reuses fields that the same player cannot use for
  climbing or world coordinates in `STATE_HISCORE`, saving 12 bytes;
- the 192-frame wide, tall, and horizontal beam timers are byte-sized with a
  compile-time range check, saving 5 bytes;
- high-score dirty state, bot-menu edge state, resource availability, and
  normal-build parity trace state save the remaining 6 bytes.

Holding `BTN_SL` and `BTN_SR` together at the optional hardware probe forces
both SD and SPI RAM unavailable for that boot. This skips the animated SPI-RAM
intro and exercises the title and level MIDI fallbacks on an expanded console.

The source-only SRAM reduction is statically accounted because this checkpoint
environment does not contain `avr-gcc`. Rebuild in a normal Uzebox tree to
confirm the final linker-reported data and program sizes.

## Pass 45 original intro, SRAM lava, lean EEPROM

Pass 44's compact replacement intro is reverted. The falling Uzebox sequence,
extended credits, optional SPI-RAM animation, and all original timing are
restored exactly from the hardware-verified Pass 43 source.

Flash and cycle savings now come from behavior-preserving storage cleanup:

- the always-allocated 30-byte `tor_lava_restore[]` array is used in every
  hardware mode;
- lava animation and beam/dissolve updates no longer branch on SPI-RAM
  availability or perform SPI transactions for restore data;
- high-score EEPROM initialization trusts an already-registered block and
  installs the built-in defaults only when `EepromReadBlock()` reports that the
  block is absent;
- the complete high-score table remains cached in SRAM, with no EEPROM access
  during gameplay;
- Uzenet remains linked and unchanged.

## Pass 44 `.uze` flash recovery

Pass 43 is hardware/emulator verified, but its 61,778-byte program exceeds
packrom's 60 KiB payload limit. This checkpoint recovers flash without removing
or disabling the Uzenet client:

- AI scheduling now reuses the existing rotating player order instead of a
  separate cursor and selector/timer functions;
- the large falling-Uzebox/extended-credits sequence is replaced by a compact
  credits screen;
- SD/SPI detection, the animated SPI-RAM intro, ADPCM music, MIDI fallback,
  and the no-hardware path are unchanged;
- byte-identical patches 11 and 17 share one command stream while both patch
  numbers remain valid;
- dead debug stubs and their per-frame call are removed.

The Uzenet object, compile rule, external lobby handoff, and networking source
remain intact.

## Pass 43 isolated AI scheduler checkpoint

Pass 42 is hardware-verified with 61,506 bytes of program space and 3,834
bytes of static data. This checkpoint adds only the compact round-robin AI
scheduler:

- at most one bot runs the full `AIThink()` planner per video frame;
- every bot's hold and pause timers still advance every frame;
- bots not selected for planning continue cached committed movement;
- the Pass 37 pit scoring, horizontal-beam routing, and island-edge preference
  remain intentionally absent.

The scheduler reserves one additional static byte for its bot cursor.

## Pass 42 controlled SRAM checkpoint

Pass 36 is the last hardware-verified booting baseline. Pass 37's AI routing
and scheduling changes are intentionally absent from this checkpoint.

The only runtime change from Pass 36 is `MAX_SPRITES=8`. Tower of Rubble has a
maximum of four player sprites plus four dissolve-over-lava overlays, so this
recovers 96 bytes from mode 3's unused sprite entries without reducing the 31
RAM tiles. A compile-time capacity check and a bounded `SetSprite()` protect
that limit.

Build from clean outputs before testing:

```sh
cd default
make clean
make AUDIO_MODE=AUTO
```

The checkpoint archive intentionally omits stale `.elf`, `.hex`, `.uze`,
object, map, listing, and dependency outputs.

The source and generated audio resources in this checkpoint are current:

- `data/patches.inc` is the latest supplied revision, and
  `data/midi/title.mid` remains the supplied title source.
- `data/music-uncompressed/title.inc` was regenerated with the official Uzebox
  `midiconv`.
- `data/inc/music-compressed.inc` was regenerated with the official Uzebox
  `mconvert`.
- `default/TOWERUBL.DAT` was regenerated with the official Uzebox `dconvert`.
- The single `AUDIO_MODE=AUTO` source prefers SD/SPI-RAM ADPCM, retains flash
  MIDI as the runtime fallback, and skips the animated SPI-RAM intro when the
  hardware or resource file is absent.
- SPI RAM now keeps the complete 247-sector level stream resident beneath the
  64-sector title overlay. Starting a match repairs only the overwritten level
  prefix while the screen is black, then begins the level fade-in.
- The boot intro only prepares the title cache; `TitleScreenSetup()` starts the
  title ADPCM once and preserves its position on same-song setup re-entry.
- Gameplay ADPCM starts and loops at a predictor-reset-safe byte boundary after
  the source's leading silence, and newly selected streams prime a clean VSYNC
  bank before playback.
- The complete five-entry high-score block is loaded once at boot and cached in
  SRAM. There are no EEPROM reads or writes during gameplay, score
  qualification, name entry, or game-over display. Dirty scores are written
  only after the match has ended and the screen/audio are stopped for the title
  transition.
- Physical controller 1 can open and operate the in-game menu even when player
  slot 1 is AI, allowing an all-bot match to be aborted.
- Periodic midpoint seeding repairs internal lava gaps wider than the
  two-tile island-jump limit.
- Blank/corrupt EEPROM score data loads corrected defaults, and high-score
  spaces use the proper Mode 3 blank ROM tile.

The existing compiled `.elf`, `.hex`, `.uze`, and related files under
`default/` predate these source changes. A fresh AVR firmware build was not
possible in the checkpoint environment because `avr-gcc` is not installed.
Rebuild in a normal Uzebox source tree with:

```sh
cd default
make clean && make AUDIO_MODE=AUTO
```

Static regressions validate the MIDI/patch allocation, ADPCM resource
directory, codec decoding, VSYNC bank integration, runtime fallbacks,
level-first/title-overlay cache reconstruction, decoder-reset-safe looping,
clean-bank audio starts, bot-match menu ownership, gameplay-free EEPROM
operation, fade ordering, long-gap convergence, EEPROM validation, and
high-score tile encoding.

## Pass 59 RSVP break-in and attract mode

UzeNet RSVP detection is no longer title-only. The EX client now uses a shared
break-in handler that can interrupt the title, local setup, UzeNet top menu, and
active local gameplay when the asynchronous state machine receives an RSVP. It
draws a small bordered modal reading `JOINED UZENET RSVP`, then transfers to the
existing UzeNet room setup. If the match starts, the normal configured-game path
runs; if the room is left, the game returns to title cleanly.

The title screen now has an idle attract/demo timeout. Pass 60 derives the
timeout from the title music length and starts the demo after three complete
title-song loops. The demo backs up the user's current slot/rule state,
temporarily enables all four player slots as AI, runs a normal game round, and
restores the saved state when any button is pressed or when the bots all die.
Attract rounds skip `RoundEnd()`, match victory, high-score display, and EEPROM
flushing.

Additional static SRAM cost is seven bytes: a 16-bit idle timer, one active flag,
and four one-byte backups.

## Pass 64 stable EX audio rollback and size recovery

Hardware testing showed that the experimental scanline SPI-RAM ADPCM backend
produced unrecognizable audio and pushed `TOWRUBEX.uze` over the practical `.uze`
size limit. Pass 64 backs EX out to the smaller, known-good frame-bank ADPCM
path used before the scanline experiment.

Current EX audio/video wiring is now:

- `customMixer/soundMixerCustom.s` for the two-bank PCM output ring.
- `adpcmMixer/spiram_adpcm.c` for the stable foreground 2-bit ADPCM decoder.
- `TorAdpcmMixInactiveBank()` after each `WaitVsync()` to refill the inactive
  audio bank.
- `generated_ex/uzeboxVideoEngine.c` plus `mode3Ex/tor_spiram_restore.c` so
  Mode 3 restore records stay in SPI RAM instead of consuming stock SRAM.
- No `MIXER_TYPE_CUSTOM`, no 224-cycle scanline mixer ABI, and no direct access
  to the former private `spiram_adpcm_spi_enabled` flag.

The title/logo data still remains external in `TOWERUBL.DAT`, and the Pass 62
cold-title preload optimization is preserved: only the surviving level-tail
sectors are preloaded before title music overlays the level prefix. Long blocking
SD/SPI cache copies still call the shared quiet helper first, which stops ADPCM,
forces one silent inactive-bank fill, and clears both banks to avoid replaying
stale samples.

## Pass 65 - EX mixer startup guard

- The EX frame-bank custom mixer is no longer enabled during the silent boot/logo fall.
- ADPCM output is enabled only after the stream starts and an inactive bank is primed.
- Intended to fix the Pass 64 hardware lock during the first UZEBOX-logo frames.

## Pass 65 - EX mixer startup guard

- The EX frame-bank custom mixer is no longer enabled during the silent boot/logo fall.
- ADPCM output is enabled only after a stream starts and an inactive bank is primed.
- Intended to fix the Pass 64 hardware lock during the first UZEBOX-logo frames.
## Pass 66 title map direct-to-VRAM

- Removed the EX title-map SRAM mirror.
- Decodes the 300-byte packed SD title-map sector directly into `vram[]`.
- Blank title cells are filled with deterministic star/moon tiles during decode.
- Title map draw now happens before title ADPCM starts, reducing risk of audio stalls on title entry.
- Expected EX SRAM recovery: 300 bytes.

### Pass 67 - EX logo teardown garbage fix

- Fixed a hardware-visible few-frame garbage flash after the D3thAdd3r logo animation.
- The logo VRAM rectangle is still retired to a ROM blank tile, but the 20 RAM-tile pixel slots are no longer wiped immediately after the rectangle is cleared.
- This avoids exposing stale Mode 3 RAM-tile references during the transition after the logo.
- No persistent SRAM added.

### Pass 68 - EX logo full-screen blank before title preload

- Replaces the Pass 67 rectangle-only logo retire with a simpler transition:
  fade the finished logo to black, fill the whole visible VRAM with a ROM blank
  tile, wait one frame, then allow title preload/cache work to reuse `ram_tiles[]`.
- This fixes the real break introduced by the direct-to-VRAM title-map change:
  after Pass 66, SD sector reads and title preload reuse `ram_tiles[]`; leaving
  the old logo's RAM-tile indices visible lets those newly loaded bytes appear
  as garbage for a few frames.
- Adds a second safe ROM-blank immediately before the post-intro fade-in so the
  fade cannot expose stale logo/map RAM-tile references.
- No persistent SRAM added and no audio path changes.
