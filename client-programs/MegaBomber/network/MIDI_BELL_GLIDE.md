# MIDI build 23: opening bell pitch and downward bend

Bombing Melee's 36 selected high bell notes now follow the SNES source's
falling octave. Normal and critical arrangements each have a long curve for
the opening phrase and a short curve for the quick replies. The initial drop
is faster than the body of the bend. Source DSP high/low writes are completed
before fitting, and each AVR video field uses the mean source pitch over its
actual duration.

The accepted runtime waveform, velocities, 84-field envelope and natural
ring-out are preserved. The late Bell Entrance, bass, drums and main melody
retain their instruments and scores. All nine other packed music streams
retain their exact bytes. The earlier software-preview metadata said wave 17
for program 57, but its deployed PatchStruct actually selected wave 1. This
release preserves that deployed tone and corrects the preview metadata to it.
The late Bell Entrance still uses wave 17.

## Assembly and storage

`kernel/midi_bell_pitch.s.inc` updates only music channel 1 programs 57..60.
The existing patch age selects one of 61 byte ratios across four curves.
Programs 58..60 alias program 57's command stream, sharing its waveform and
envelope rather than duplicating them. No extra SRAM or voices are needed.
The dispatcher and curves use existing alignment padding before the wave
bank; the multiply tail occupies 24 bytes after it.

There are 262 Hsync slots but 253 DAC updates per field. For this bell only,
the helper advances phase through the nine missing updates. Its step curves
use the active clock of 28,636,360 / 1,820 Hz, preventing the frame-rate pitch
sidebands from overpowering the intended note. This compensation continues
through the sustained tail. Other instruments, the stock step table, mixer,
UART and raster interrupt remain unchanged. Effects, muted notes and other
programs bypass the helper.

## Validation

All 30 layouts, 7,200 page CRCs and single-file packaging pass. Minimum
program margin is 10 bytes; minimum static stack reserve remains 215 bytes.
The immutable 5-KiB prefix matches build 22 exactly. MUSIC.DAT remains 36,442
bytes with 422 bytes free. The package remains 2,052,608 bytes, containing all
maps and assets through packrom's `dependency=` payload.

The native runtime fixture verifies every fixed-point step for all four
curves at six pitches, holds the settled tail and checks exclusion states.
Existing bidirectional melody slides, table bounds, hurry/draw transitions,
embedded music cache and short trophy ending pass. Mixer/UART cycle checks
also pass. Isolated actual AVR DAC recordings place seven measured opening
bell tails within 3.06 cents of the SNES source; the first settles near
440.3 Hz versus the source's 440.19 Hz. Transient source variation is reduced
to four field-resolution curves rather than a full DSP emulation.

A fresh paired MAP2 run sustains 60.0 updates/s on both clients with distributed
CPU planning. Three trophy transitions advance both peers from the remote
player's Start press, and the third returns both to setup. Live flash CRCs
match every handoff, with reset/full-boot breakpoints armed. Full Extreme
Chaos recordings remain byte-identical to build 22.

A fresh paired MAP5 run also sustains 60.0 updates/s on both clients. Its
16-byte guard above BSS is untouched, with CPU planning and bell music active.

Local evidence and listening files are under `build/midi-bell-glide/`.
Recordings reconstruct actual timestamped OCR2A writes; they omit the
physical console's analog filter. The comparison is labeled in its listening
metadata. Source and audio previews stay local.

Deploy only `build/resident-midi-network-pipeline/MGABMBER.UZE`.
All MIDI peers need build 23; EX remains build 7 in its separate room.

Release: https://uzenet.us/downloads/megabomber-midi-bell-glide-build23/MGABMBER.UZE

SHA-256: `3d7dcb034a35f9121296ea6bf5d52b6ab7e97d6e11c14701e18b3b99ff001748`

Published as official MIDI catalog entry 20, build 23. Both the direct URL
and catalog download were fetched over public HTTPS and matched the accepted
SHA-256 and package size. EX entry 21 remains build 7 with its original hash.
Only the ROM is public; source and listening files remain local. Evidence:
`build/publish-midi-bell-glide-rom-build23/public-verification.json`.
