# Iteration 276: packed footstep indices (local build 146)

Build 146 packs ten footstep animation indices into previously unused flag bits,
saving ten SRAM bytes. It also corrects the packed prediction loader and uses
packrom's dependency support directly for the single packaged UZE. The user
authorized continuation and specified single-file packaging. This build is local
only; public build 142 remains unchanged.

## Storage, ranges and aliases

Each animation index uses three bits, preserving normal frames 0..3, skid frame
4 and callback-visible intermediate values 5 and 6 before the sound/reset path.
The representation reads/writes all values 0..7; writes retain the low three bits.
Ground processing is verified over reachable entry indices 0..4, including its
transient callback values. Arbitrary corrupted entry states are not promised
byte-for-byte behavior after narrowing. All timer widths remain unchanged.

Ten indices share bits 5..7 of the existing packed object bytes for slots 15..24.
Those slots use only bit 1 (in-air) and bits 3..4 (direction) in the original live
field families. Alive, platform skip and skid fields normally cover slots 0..9.
The chosen region also avoids the legacy no-free-hunter sentinel at slot 10.
Tests explicitly exercise extended skid encodings for slots 10..14 and verify
that they cannot overwrite any packed index.

Original logical index addresses 0x1ff2..0x1ffb encode as codes 175..184; the
constant assembly offset marker is 0x4005. `JP_OFFSET`, `JP_LOAD` and `JP_STORE`
resolve that marker to the shared bytes while preserving neighboring fields.
The generic assembly encoded reader/writer and checked logical writer support
these codes. C accessors use the same paths. The native C view's direct pointer
read becomes an indexed logical read; portable and unpacked behavior is retained.

Index+10 still aliases timer slot zero at 0x1ffc. The egg/hunter initializer
handles the slot-ten sentinel explicitly and moves the packed clear out of its
raw word-address clear table. Only stores with no intervening callback are
reordered. Valid shared in-air/direction writes preserve all three index bits.
The ordinary footstep timer stays a full byte, including its raw decrement path.

The native map shrinks from 998 to 988 bytes with no new allocation. HUD offset
is 894, object flags 956, message-state bytes 981 and wave flags 987. The index
storage occupies the upper bits of physical bytes 971..980. The former map is
retained in `include/joust7800_native145_ram_layout.h`; Python selects revision=145.
Room state is now 991 bytes including carry/frame; the existing padded-wire
logic transfers 992 bytes in 62 chunks with one zero padding byte and no padding
allocation in SRAM. Online peers must use the same build, compatibility 146.

## Prediction loader correction

The prior assembly loader used encoded packed-field offsets as physical RAM
addresses. Its tests had exercised the unpacked profile. The new conformance
fixture reproduces the build-145 failure after ten successful loads, first
mismatching the direction field. This is retained as an expected-failure baseline
counterexample, not counted as a passing old implementation.

The loader now resolves each source's actual physical offset and decodes packed
fields before writing its temporary motion. It also preserves raw direction code
2, matching the C accessor, while code 3 decodes to 255. Relative pointer updates
remain leaf operations with no extra saved registers or persistent state.
`docs/reference/prediction_load.c.txt` retains the exact original logical C loader.
Current loads match that reference across four RAM-pattern families, every byte
value and all ten bird slots: 10,240 cases. The complete source RAM, destination
and boundary guards, and zero register are checked. Shared gameplay remains
unchanged; prediction is disposable local presentation.

## Single-file packaging

`tools/prepare_dependency.py` prepares the existing sound image, alignment and
four initialized score sectors as an intermediate dependency. The Makefile
passes generated properties containing `dependency=native/JOUST-DATA.bin` to
packrom, which pads the program to 60 KB plus its 512-byte header and appends the
125952-byte dependency. The old manual append tool is retained for comparison.
For the final HEX, official dependency packaging and the former packaging produce
byte-identical UZE files. The full appended payload also matches build 145.

**Distribute only `default/JOUST78.UZE`.** No separate sound/data file is needed
on the SD card. Dependency binaries and properties are build intermediates.
Appended audio starts at 61952; four score sectors start at 185856; final length
is 187904 bytes. No shared firmware, shared/private kernel implementation,
emulator source or production service changed. No new compiled C game
implementation was introduced; the all-assembly objective still has work left.

## Budget and verification

| Measure | Build 145 | Build 146 |
| --- | ---: | ---: |
| Game RAM | 998 | 988 |
| Fixed SRAM | 1961 | 1951 |
| RAM tiles | 61 (1952 bytes) | 61 (1952 bytes) |
| Required stack reserve | 176 | 176 |
| Available stack | 183 | 193 |
| Peak measured stack | 145 | 145 |
| Minimum untouched stack | 38 | 48 |
| Program bytes | 61074 | 61294 |
| Free program bytes before audio | 366 | 146 |
| Observed maximum preparation cycles | 75466 | 75485 |
| Observed maximum composition cycles | 97925 | 97930 |

The change costs 220 program bytes. Full-suite preparation/composition maxima
increase by 19/5 cycles; these are observed measurements, not exhaustive
worst-case proofs. All deadlines and cadence checks pass. WaitVsync and the UART
reader remain 30/38 bytes with their short calls preserved.

Verification uses AVR GCC 7.3.0 and the clean isolated OpenSSL-enabled CUEX from
the user's fork, commit `70a80ad5dff491d4dab2b171fa5c2160883f5085`. Remote HEAD
was checked and matches. Executable SHA-256:
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.

- 104,960 index storage cases cover all 256 initial bytes, ten slots, eight values,
  five access paths, all raw macro source bytes, complete physical RAM, guards,
  shared air/direction fields, extended skid encodings and index+10's timer alias.
- 59,392 ground cases compare production assembly with retained C, including all
  256 velocities, ten slots, entry indices 0..4, timers 0/1/2/255, callback-visible
  intermediate indices, sound order, carry and complete RAM. Skid/clear cases
  remain included. A separate 8,192-case packed egg comparison also passes.
- The 10,240 loader cases pass; the archived old-loader counterexample fails as
  expected. Generic logical writer forwarding passes all 65,536 address words,
  with translator register clobbering and full RAM/guard comparisons.
- All 988 translator addresses and 50 rejection traps pass. Wave-bit regression
  passes 22,784 cases. Room upload/download pass 16,128/10,976 cases, including
  all chunk cursors, commit, carry/frame tails, callbacks and padded boundaries.
- Portable baseline parity passes 19,200 frames. Native replay passes 96 fixtures
  times four updates, comparing all physical bytes while masking the newly used
  upper bits against their old unused bits, then separately comparing all ten
  decoded indices and carry. All current physical bits are thereby checked.
- All 9,220 video fields and source-pixel comparisons pass, with all 61 sprite
  slots checked independently on both sample and synthesized audio backends.
  The stress helper now encodes/decodes wave bits and full three-bit indices;
  frame 4 is exercised without truncation. The unit runner's critical path is
  unchanged.
- Paired play matches 138 states through 178 steps per seat. Late join, preserved
  host progress, both-seat menus/reentry, mapped names, prediction, BACK/QUIT and
  UART checks pass. Attract, offline build, sample/fallback loading, no-SPI boots
  with/without BL5 and all 19 synthesized effects pass. Every current ROM probe
  uses explicit guard 16 and all 193 available stack bytes. Hardware is untested.

`tools/finalize_foot146.py` checks the complete predecessor archive, both source
provenance digests, exact changed input set, shared-bit liveness, old C-loader
reference, critical-runner path, map differences, symbol sizes, all 100 machine
fixtures (99 passing plus the expected old-loader failure), ROM/HEX and packaging
identity, unchanged appended payload, emulator identity and runtime results.
Archive: `default/native/iteration276-build146/`; report:
`default/native/iteration276-verification.json`. Final runtime Room/parity paths
use `room146-final2` and `foot146-parity-final2`; unit folders distinguish final
layouts from preliminary experiments.

Final ROM SHA-256:
`cddfc87cf7e068a9f5e73521c00c72fc8603764c4d2fe2218ee434a108761777`.
Live authenticated TLS remains historical build-128 evidence and was not retested.
Score submission remains unverified because current CUEX lacks a score-service
override; the leaderboard UI stays disabled. Public build 142 is unchanged.
