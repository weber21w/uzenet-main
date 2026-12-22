# Iteration 275: packed wave/result flags (local build 145)

Build 145 packs eight native wave/result booleans into one explicit byte, saving
seven SRAM bytes. The user authorized the bit-packing work. All 61 RAM tiles and
the required 176-byte stack reserve remain. This build is local only; public
build 142 remains at https://uzenet.us/api/roms/22/download .

## Representation and access

| Bit | Logical field | Original address |
| --- | --- | --- |
| 0 | LevelWasSurvived | 0x0098 |
| 1 | PlayersWereATeam | 0x0099 |
| 2 | PlayerWasGladiator | 0x009a |
| 3 | PterryWave | 0x009b |
| 4 | IsEggWave | 0x009c |
| 5 | SurvivalWaveFlag | 0x26c1 |
| 6 | TeamWaveFlag | 0x26c2 |
| 7 | GladiatorWaveFlag | 0x26c3 |

Production assignments to these flags use zero or one. Their one-bit encoding
retains the low bit, as an unsigned one-bit field would; reads return zero/one.
`tools/native_wave_flags_avr.inc` supplies assembly loads/stores with constant
bit positions, without adding C bitfield declarations. Stores preserve the other
seven flags, the source value and Z, using r0/T as scratch. Foreground gameplay
owns these flags; the interrupt handlers do not write them. Individual reads and
writes retain their order around callbacks. Only the seven adjacent clears with
no intervening observer are grouped into a reset that preserves IsEggWave.

Seven assembly consumers now use these accessors. The cold/new-game initializer
also preserves its live Z base when setting IsEggWave. Generic encoded access
reserves codes 0..7 for these fields; the five existing object field encodings
are unchanged. C R8/W8 and indexed accesses use the same assembly routines.
Unpacked and portable profiles keep their existing full-byte representation.
No compiled C game implementation was added, and the all-assembly objective
still has remaining work. Timer widths are unchanged in this iteration.

The eight original physical bytes are removed; a synthetic byte at logical
0x27f6 holds the packed flags at physical offset 997. Native game RAM shrinks
from 1005 to 998 bytes. HUD, object flags and message offsets are now 904, 966
and 991 respectively. The old profile is retained in
`include/joust7800_native144_ram_layout.h`; Python selects it with revision=144.
Use explicit old maps for earlier dumps. Direct pointer translation of the eight
old wave addresses intentionally fails; callers must use packed field access.

## Room transfer alignment

The former assertion required game RAM plus carry/frame to fill complete
16-byte Room chunks. The smaller state contains 998 RAM bytes, one carry byte
and two frame bytes: 1001 bytes. `JOUST_ROOM_STATE_BYTES` rounds the wire size
up to 1008 bytes (63 chunks). The seven extra bytes are emitted as zero on upload
and ignored on download. They consume no SRAM and are excluded from the game
state hash. Commit uses the padded wire length. The two frame bytes and carry
retain their exact positions after game RAM. Existing request-buffer lifetime,
callbacks, fresh cursor reads, rejection behavior and deadlines remain.

Only the private game's Room request/reply assembly and its size assertion
change. Shared firmware, kernel implementations, emulator source and services
are unchanged. New noncompiled behavioral references are
`docs/reference/network_join_request145.c.txt` and
`docs/reference/network_join_reply145.c.txt`; original references remain intact.
The compatibility revision is 145; online peers must use matching builds.

## Budget and measured behavior

| Measure | Build 144 | Build 145 |
| --- | ---: | ---: |
| Game RAM | 1005 | 998 |
| Fixed SRAM | 1968 | 1961 |
| RAM tiles | 61 (1952 bytes) | 61 (1952 bytes) |
| Required stack reserve | 176 | 176 |
| Available stack | 176 | 183 |
| Peak measured stack | 145 | 145 |
| Minimum untouched stack | 31 | 38 |
| Program bytes | 60784 | 61074 |
| Free program bytes before audio | 656 | 366 |
| Observed maximum preparation cycles | 75418 | 75466 |
| Observed maximum composition cycles | 97936 | 97925 |

Bit access and safe partial-chunk handling cost 290 program bytes. The same
full-suite preparation maximum increases by 48 cycles (about 0.06%); the observed composition
maximum is 11 cycles lower. These are observed suite maxima, not exhaustive worst-case proofs.
All sync, overrun, cadence and image-hold checks pass. Moving the existing
WaitVsync object just after network accessors keeps both flag calls in RCALL
range: WaitVsync remains 30 bytes. The UART reader stays 38 bytes and its pump
and stop calls remain short. No private/shared kernel source was modified.

## Verification and artifacts

The clean isolated OpenSSL-enabled CUEX is the user's fork at commit
`70a80ad5dff491d4dab2b171fa5c2160883f5085`; remote HEAD was checked and matches.
Executable SHA-256:
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
AVR GCC 7.3.0 built the ROM.

- 22,784 AVR flag cases cover all 256 initial bit patterns, all eight flags,
  five access paths, every raw macro source byte, and reset preservation of the
  egg bit. Every retained physical RAM byte and both guards are checked, plus r1.
- 16,384 wave-setup and 8,192 bonus-award cases match independent C oracles,
  including callback-visible state, mutation, ordering and register clobbers.
- 16,384 upload scheduler and 11,120 reply cases compare complete state, request
  buffers, guards, callbacks, carry/frame, all chunk cursors and commit. The new
  C oracles explicitly zero upload padding and ignore download padding.
- All 998 translator addresses pass. Forty separate fixtures verify rejection
  of the 32 previously removed bytes and eight now-packed wave addresses, with
  exact address forwarding and complete 1000-byte canaries intact.
- Portable packed/unpacked baseline parity passes 19,200 frames. Current native
  gameplay replay passes 96 fixtures times four updates: 384 total. It compares
  all 997 ordinary physical bytes, every packed wave bit decoded against its old
  byte, and carry. Thus every current physical state byte is checked against
  build 144 without treating a packed flag byte as a logical scalar.
- All 9,220 video fields and source-pixel comparisons pass, including all 61
  sprite tile slots independently on sample and synthesized audio backends.
- Paired play, late join, host progress, both-seat menus/reentry, mapped names,
  prediction, BACK/QUIT, UART checks, attract mode and offline build pass.
- Normal samples, fallback loading, no-SPI boots with/without BL5 and all 19
  synthesized effects pass. Every current ROM stack probe uses guard 16 with
  183 bytes available. Hardware is untested.

Final-run runtime directories have `145-final2` suffixes; parity is
`wave145-parity-final2`. The earlier complete prototype used the same behavior
before restoring WaitVsync's short calls; its evidence is not relabeled final.
`tools/finalize_wave145.py` checks the entire build-144 archive, old/current
provenance, exact bounded consumer edits, map differences, linked symbol sizes,
all 50 unit machine dumps, final ROM/HEX agreement, unchanged audio/score tail,
CUEX identity and runtime results. Archive:
`default/native/iteration275-build145/`; report:
`default/native/iteration275-verification.json`.

Final `default/JOUST78.UZE`: 187904 bytes, SHA-256
`7fa34f2c64467f05159606a2611e19952f0060e966f3c0dae837206bb128a6d2`.
Appended audio starts at 61952; score sectors at 185856. Live TLS remains
historical build-128 evidence and was not retested. End-to-end score submission
remains unverified because current CUEX has no score-service adapter override;
leaderboard UI stays disabled. Nothing was published in this continuation.

Footstep timer/index packing remains a separate possible step. It needs its own
alias, value-range and callback audit; this build changes only wave/result flags.
