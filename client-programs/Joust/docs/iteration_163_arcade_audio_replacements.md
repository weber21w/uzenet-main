# Iteration 163: replace remaining 7800 recordings

Local compatibility build 35, v1 development. No shared firmware changes.

The three remaining 7800 waveforms are replaced by commands from the
checksum-matching original arcade sound ROM (CRC32 f1835bdd). Captures run the
6800/6808 program through the existing host harness and use the unchanged
fast16 4-bit ADPCM codec at 15,180 Hz. No extra mixer instructions or voice RAM.

| Gameplay event | Arcade sound | Command | Catalog slot |
| --- | --- | --- | --- |
| Invulnerability | Player transporter fade (P1 pitch) | 14 hex | 3 |
| Platform dissolve | Cliff destroyer | 19 hex | 8 |
| Cheep | Enemy mounting the bird | 0C hex | 13 |

These are semantic equivalents, not identically named arcade events. The
arcade game has no separate 7800-style cheep cue. Its sound table identifies
SNMOUN as rider mounting. Existing gameplay event triggers are retained; this
does not introduce new mount triggers or replace the 7800 sound scheduler.
The arcade source table also defines the player fade at SNPCR1 and cliff
sound SNCLIF. Its P2 fade uses a different command (15 hex); both players
currently share the P1 recording. Other existing sample aliases remain.

The sustained fade is recorded for 2.8 seconds before command 0 terminates
synthesis, keeping a filtered decay tail. Gameplay can stop it early through
its existing SilenceSFXIfPlaying call. It is a finite capture, without looping
or phase-dependent release. Cliff destruction uses its arcade 90-tick (1.5 s)
allocation before stop. The mount command settles naturally. These limits
are recorded explicitly in the capture manifest, not described as full
soundboard emulation. An extra-life command was also captured for reference;
its routing remains unchanged in this build.

Reproduce using:

    python3 tools/capture_arcade_audio.py --assembler-dir /path/to/asl --out default/arcade-complete
    python3 tools/build_arcade_variant_pack.py

The builder starts with default/audio-complete-v3 (the archived build 34 pack),
replaces slots 3/8/13 and preserves the other encoded payloads. It writes
format 3 and the unchanged 19-entry directory, so no loader/ISR changes are
needed. Source WAVs, original arcade game source, sound ROM source/core and
capture metadata are in default/arcade-complete. replacement-audition.wav
contains decoded fade, cliff and mount, in that order.

Pack: 123,804 bytes; 7,268 bytes free in standard 128 KB SPI RAM. No 7800-named
recordings remain. Program: 52,578 of 61,440 bytes (8,862 free), four bytes
larger than build 34 due to generated descriptor constants. SRAM is unchanged:
2,284 fixed bytes, 49 RAM tiles, 244 stack bytes. Single-file JOUST78.UZE is
185,756 bytes with sound appended at 61,952. No public sidecar file.

Verification details: default/native/iteration163-verification.json.
No hardware listening test; build 35 remains unpublished.
