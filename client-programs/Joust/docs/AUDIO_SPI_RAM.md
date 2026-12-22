# SD / SPI sample audio and synthesized fallback

Target: standard 128 KiB SPI RAM, loaded from SD; two simultaneous 4-bit ADPCM
effects, no music. Audio must preserve the Joust kernel's sync edges and UART2
service, including equalization half-lines. The normal development ROM now
includes UzeNet and sample playback, verified together in emulation.

Sample support is enabled by default. Use `make SAMPLE_AUDIO=0` in `default/`,
or `tools/build_native.py --sample-audio 0`, to omit it. The normal build places
`JOUST78.UZE` in `default/`; put that single file at the SD card root, keeping
its filename. The sound image is appended at byte 61,952 (512-byte header plus
60 KiB program slot), with its length declared in UZE header field 0x195.
The startup loader opens JOUST78.UZE and follows the FAT chain past 121 sectors
before loading the pack into SPI RAM. JOUST.SFX is only a build input; no
separate sound file is required on the SD card.
Bootloader 5.0.06+ supplies SD/FAT and CRC16 routines; no fallback filesystem is
linked. Build 41 selects synthesized audio if BL5, SPI RAM or valid sample data
is unavailable. The startup notice reads `SYNTH SOUND` / `NO SAMPLE AUDIO` for
about two seconds. Successful sample loading selects arcade ADPCM automatically.
Shared firmware and the resident bootloader are not modified.

The fallback reuses the 16 voice bytes and adds no permanent SRAM. Original
7800 pitch/volume/control programs provide compact recipes; square/noise
oscillators approximate those sounds, rather than emulate TIA or arcade audio.
Game-owned sound priorities, cursors and lifetimes remain identical in both
backends. See `iteration_169_synth_audio_fallback.md` for limits and verification.

Current pack: version 3, 123,804 bytes, all arcade captures. The following
capture/iteration notes retain historical formats and budgets; current status
and tests are documented in iterations 163, 164 and 169.

## Audition pack

The normal build now uses the version 2 pack in `default/audio-complete/`.
It retains every used arcade recording and replaces unused slots 3, 8 and 13
with original-7800-ROM captures of invulnerability, platform dissolution and
CheepCheep. All 19 sound IDs have mappings, although CheepCheep has no known
gameplay callsite. The pack occupies 129,750 bytes, leaving 1,322 bytes in
128 KiB. No additional AVR SRAM or sample descriptors are needed.

To regenerate after creating the base audition pack below:

```
python3 tools/capture_7800_audio.py --core /path/to/prosystem_libretro.so
python3 tools/complete_audio_pack.py
```

Captures use the user's `assets/Joust (USA).bin`. The capture harness bypasses
only the gameplay sound-stop hook, blocks new gameplay sound requests, and
checks a silent baseline before each capture; the ROM sound driver and TIA
emulation execute normally. SHA256 provenance and per-frame driver traces are
saved in `default/rom-audio/manifest.json`. The three replacements use DC
removal, a shared gain of 2 and the same 15,180 Hz ADPCM codec. They have not
received a listening comparison on hardware.

The original skid stream loops; continuous playback remains unfinished in the
port. Existing arcade aliases such as player birth/free bird and pterry death
also still need comparison. This is a coverage improvement, not a claim that
all audio now matches the 7800.

Run from the project directory (Python 3 and ffmpeg required):

```
python3 tools/build_arcade_audio.py --archive /path/to/joust-full-quality.zip
```

Outputs are in `default/audio-preview/`: `JOUST.SFX`, `manifest.json`, and decoded
WAVs. The 19-clip image occupies 101,109 bytes, leaving 29,963 bytes in 128 KiB.
Original recordings are untouched. The long skid master has mostly silent
material; the builder selects its loudest complete half-second window (currently
91.0–91.5 seconds). This is an audition candidate, not a verified seamless loop.

The encoder uses MegaBomber's compact 16-state adaptive codec, not IMA ADPCM or
the older transform-7 codec. Every state/code transition is checked against its
reference codec before encoding. The runtime uses a 256-byte shared LUT,
storing only positive deltas and applying the code's sign in assembly.
Initial accumulator is 128 and state is zero;
each packed byte plays its low nibble first. Rate is 15,180 samples/sec, matching
253 normal hsync samples per 60 Hz field. Both voices can share the decoder LUT.

All image fields are little-endian. The 32-byte header is:

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 8 | `JOUST4`, zero byte, catalog version byte 1, 2 or 3 |
| 8 | 2 | Sample rate |
| 10 | 2 | Directory entry count |
| 12 | 4 | Total file/image length |
| 16 | 4 | CRC32 of all bytes after the header |
| 20 | 12 | Reserved, zero |

Directory entries start at 32 and occupy 16 bytes each: 32-bit absolute image
offset, 32-bit packed length, 16-bit sample count, 16-bit flags (currently zero),
32-bit packed-data CRC32. Payload follows the directory. Catalog indices are
not `ScheduleSfx` IDs; mapping must be checked by audition and original callsites.
The generator reparses entries and checks bounds, lengths and checksums.

## Mixer and loader verification

The new `tools/joust_audio_mixer.S` uses two independent 4-bit voices, alternating
one-byte READ transactions and overlapping SPI waits with decoding and cursor
updates. Its split, page-aligned delta/next-state LUT is shared by both voices.
`tools/check_audio_mixer.py` checks 3,456 combinations of video phase, enable
state, UART RX/TX/idle, stop/armed/playing modes, count boundaries, and descriptor
parity. It checks byte-transfer gaps, sample output/predictor state, 24-bit cursor
carries, sample endings, preserved registers and sync edges. Every normal path
takes 242 cycles; sync rises at entry+129 cycles, or +62 for equalization.

`joust_audio.c` borrows tile pixels and sprite command memory during startup.
It locates the appended pack through resident FAT traversal, writes the image
to SPI RAM, then verifies a generated CRC16 covering the entire image, including
its header, before enabling playback. The on-disk format
retains CRC32 fields and the host generator checks those too. The ISR owns
predictors and accumulators; foreground start/stop uses a one-byte publication
and acknowledgement protocol, without disabling video interrupts. These bytes
are outside deterministic gameplay RAM.
Resident FAT/CRC calls use a temporary stack in the unused upper tile area while
rendering is off; the first 512 tile bytes remain the sector buffer. The normal
gameplay stack is restored before displaying the title. No permanent tile or
row buffer is reserved for loading.

`tools/check_audio_runtime.py` runs the complete ROM in CUzeBox, checks the
entire SD-to-SPI image, simultaneous voices and sample completion, the missing-BL5
notice and continued title operation, and scanline timing. Its FAST card preset
avoids CUzeBox's known normal-preset initialization timeout with resident BL5.
The original portable sound-envelope simulation remains in non-sample builds;
the sample build omits unused frequency/distortion/volume synthesis writes but
retains deterministic channel priority and duration bookkeeping.

## Combined build and remaining work

Iteration 131 reclaimed 916 flash bytes through the symmetric mixer table and
AVR assembly for admission occupancy, flap physics, target selection, BCD adds
and gravity clamping. The combined build uses 61,396 bytes of the 61,440-byte
application region, with 48 RAM tiles and 259 bytes available for stack.
Iteration 132 reuses spare palette bytes and startup/compositor storage and
shrinks the TX FIFO to four bytes. The combined ROM now has 49 tiles and 244
stack bytes, using 61,424 flash bytes. The scanline mixer saves four registers
instead of six; sprite descriptors return in registers instead of a stack
temporary. Mixer timing remains 242 cycles with the same sync edges.
EEPROM scores remain enabled and use borrowed sprite command memory; moving
them to SPI RAM would primarily save flash, not permanent internal SRAM.
All 13 crowd/deadline/stack rendering cases pass at exact 60 Hz, and paired
UzeNet late join and both-seat reentry pass with samples enabled on both peers.
The public server has not been updated; this is still local v1 development.
Verify sample aliases by listening, map the unidentified effects, and select a
seamless skid loop. Some aliases are provisional and unidentified/invulnerability/
dissolve/cheep effects remain unmapped. Hardware remains untested.
