# Iteration 162: original arcade ADPCM state variants

Local v1 development build 34 keeps the existing two-voice, fast16 4-bit ADPCM
mixer and adds separate arcade skid start/ending and pterodactyl intro/attack
captures. No synthesis, 2-bit decoder, flash fallback, ISR looping or shared
firmware changes are included.

## Capture provenance

The original sound program is rebuilt from
[VSNDRM4.ASM](https://github.com/synamaxmusic/joust/blob/87e22aab945709fa107df609c0efcb839a17c1f9/VSNDRM4.ASM),
with historical source at
[VSNDRM4.SRC](https://github.com/historicalsource/williams-soundroms/blob/main/VSNDRM4.SRC).
Macroassembler AS revision c7155b4fd3d33110f0eb098dede4295a8c008772 produces
4,096 bytes matching arcade CRC32 f1835bdd and SHA-256
16e6fe7d3f0bd84b2a23d97387ae1cca15bd8cb9ce0471a668cdbcca4619ce4f.

tools/arcade_sound_capture.c is a host-only harness for the MAME 6800/6808 core,
pinned to libretro/mame2003-plus-libretro revision
993403d0332946b8aa6abab56fbd9864498790a1. Project-local framework shims provide
RAM, PIA input/IRQ acknowledgement and DAC output. The unchanged ROM executes
at 3,579,545/4 Hz; DAC values are held to instruction completion. This captures
digital output, without modeling the cabinet amplifier or speaker.

Filtering uses a 20 Hz high pass and 6.5 kHz low pass, followed by resampling to
15,180 Hz and fixed gain 0.32 for all new clips. Peak levels remain below clipping, and a 30 ms
quiet tail is retained. Every capture settles before the three-second limit.

| Catalog slot | Original command sequence | Seconds | ADPCM bytes |
| --- | --- | ---: | ---: |
| 0: pterodactyl intro | 24 hex; 25 hex after 0.5 s | 1.004 | 7,624 |
| 6: skid ending | 27 hex | 0.547 | 4,155 |
| 7: pterodactyl attack | 24 hex; stop at 2 s, after natural end | 0.848 | 6,435 |
| 10: skid start | 26 hex | 1.022 | 7,755 |
| 12: single footstep | 22 hex | 0.108 | 816 |

Reproduce after building Macroassembler AS (asl and p2bin):

    python3 tools/capture_arcade_audio.py --assembler-dir /path/to/asl
    python3 tools/build_arcade_variant_pack.py

Pinned URLs, source/core/ROM hashes, command times, DAC write counts, filter,
gain and WAV hashes are recorded in default/arcade-variants/manifest.json.
The prior version-two pack/manifest remain in default/audio-complete-v2 as the
pack-builder input. Five source WAVs and decoded ADPCM previews are retained.

## Pack and playback

Unmapped catalog slots 0 and 6 hold intro/ending. Slots 7 and 10 replace the old
pterodactyl/skid recordings. A captured single footstep replaces the long step
recording. Only the quiet game-start tail is trimmed; its retained encoded
prefix is unchanged. All other recordings remain. Pack version three is still
19 entries and totals 129,726 bytes, 24 fewer than version two, leaving 1,346
bytes in standard 128 KB SPI RAM.

Pterodactyl spawn emits audio cue 88 hex. ScheduleSFX normalizes it to gameplay
ID 8 before scratch, priorities and channel-state writes, then selects intro
through private playback ID 19. Ordinary charging ID 8 selects the attack.
Both native and retained C spawn paths use the cue. No new gameplay state is
allocated. SilenceSFXIfPlaying(SFX_Skid) requests the ending on matching audio
channels before freeing the gameplay channels. Generic stop/mute remain hard
stops, and subsequent requests retain the existing preemption policy. This
does not replace the 7800 scheduler with the arcade's full priority system.

The original finite envelopes need no decoder loop. Cursor ownership remains:
request stop, wait for ISR acknowledgement, load descriptor, publish armed mode
last. No ISR instructions, voice bytes or permanent SRAM are added. Header
generation and UZE appending accept version three; older formats retain their
mapping/fallback behavior. Provenance now covers joust_audio.c and pack bytes.

## Verification and budget

The host test compiles actual foreground playback functions and the platform
sound scheduler. Arrival/attack mapping, skid ending, hard mute, gating,
disabled audio, both channels, invalid requests and live-cursor ownership pass.
All 19 clip CRCs and five new source identities are checked:

    python3 tools/check_audio_variants.py

Runtime checks play all five variants through foreground dispatch and actual
ISR to completion. Spawn/countdown C/assembly comparisons pass 16,384 cases,
including callback order/clobbering and full RAM/carry parity. The unchanged
mixer passes 3,456 paths at 242 normal-line cycles with sync/UART/SPI checks.

Program: 52,574 bytes, 74 more than build 33, with 8,866 application flash bytes
free. Fixed SRAM: 2,284 bytes; 49 RAM tiles; 244 stack bytes (240 required).
JOUST78.UZE: 191,678 bytes, with the entire 129,726-byte sound dependency at
offset 61,952. Keep JOUST78.UZE at the SD root; no SFX sidecar is distributed.

Audition: default/arcade-variants/adpcm-audition.wav. Order is skid start,
skid ending, pterodactyl intro, attack, footstep, with 0.3 s silence between.

Final evidence: default/native/iteration162-verification.json. Build 34 is local,
unpublished and not hardware tested. Next assembly work remains active ES
actions (lava/fire/bridge/dissolve).

Runtime: all 13 rendering scenes pass with zero pixel/sync/cadence/admission
errors or compositor overruns; minimum guard 49 bytes. Audio passes the five
variants, supplemental effects, both voices, SD-to-SPI loading and no-BL5 silent
play (48-byte watched guard; at most two cycles of line deviation).
Paired multiplayer passes 105 matching states, late join with host progress
retained (64 transfer fields), solo wave-one restart, both-seat re-entry
and quit. Both peers have sample audio; UART errors are zero; video is 60 Hz.
ROM SHA-256: f00120a1f8a87344b899926d6b04a232a94dbfe12da7c045a230a172501e67e5
