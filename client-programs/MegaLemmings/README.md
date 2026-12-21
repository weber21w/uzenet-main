For development on the new Linux machine, start with
[DEVELOPMENT_HANDOFF.md](DEVELOPMENT_HANDOFF.md) (state after Pass 112).

# Pass 112: source-sized exit triggers

Exits now apply the nominal half-scale Lix trigger: a centered 6×6 rectangle,
with exclusive right/bottom edges. The previous 8×13 box scored too early.
Valid trap-free headers now require an actual exit match, just like the other
gadget formats. Existing trigger tiles remain a broad prefilter.

Minimalism * now agrees with Lix through tick 173; the next measured difference
is Batter behavior at tick 174. A complete 256-tick WATCH on the selected CUEX
debugging API build matches every host actor field and all game counts, ending
10/10. All 33 WATCH proofs and all 592 world decodes pass. Donkey Maneuver's
unused trailing Cuber command was removed; its earlier commands still save
24/26. No level was removed and no original replay timing was changed.

Display, SRAM and 128 KiB SPI layout are unchanged. See
[PASS112_VALIDATION.txt](PASS112_VALIDATION.txt). Not published.

# Pass 111: Walker assignment pause and artifact cleanup

Walker assignments to Walkers and Runners now turn immediately and hold for
one physics tick before moving, matching Lix's frame-0 pause. Landers retain
their landing job and restart at frame -1. Existing packed state handles both
cases without extra RAM.
Minimalism * now first differs at exit scoring on tick 125; actor position and
activity first differ later at tick 174. Source replays were not retimed.

Sixteen focused host cases, the three affected WATCH proofs and three actual
AVR assignments through CUEX's normal input/inventory path pass. This pass
does not repeat the full game checkpoint. Flash/SRAM/SPI allocation and DAT
remain unchanged. Details: [PASS111_VALIDATION.txt](PASS111_VALIDATION.txt).

Old test ROM copies and loose backup files were archived with verified hashes,
reclaiming 193.2 MiB. See the [archive/restore guide](default/archive/README.md).
The current build and published versions remain available. Still unpublished.

# Pass 110: blocker timing and current CUEX API checks

Blocker fields now test a Walker's current position, turn it before walking,
and let it take its normal step in the new direction. Runner keeps both steps
after that turn. Replay-created blockers affect their assignment tick. The
Minimalism * trace's first divergence moves from tick 62 to tick 113, at the
pause after a Walker assignment. All 33 WATCH proofs remain unchanged and win.

Seven focused actual-AVR cases pass through the October 30 local CUEX build's
public debugging API. The harness uses an isolated ROM/EEPROM directory and
native headless mode; it records the selected emulator hash and capabilities.
Flash remains 61,268 bytes, static SRAM 3,887, SPI layout unchanged. No full
paired network checkpoint or publication this pass. See
[PASS110_VALIDATION.txt](PASS110_VALIDATION.txt).

# Pass 109: measured Lix landing correction

Replay tracing now compares actor state and projected solid terrain against a
pinned Lix verifier. It found a packed Faller frame wrapping into the initial
short-fall frames and skipping Lander. Faller now holds its mature phase;
Lander uses Lix's two updates rather than three. On Minimalism *, the first
observable divergence moves from tick 9 to tick 62, where the blocker turns a
walker early. This is an accuracy improvement, not full replay equivalence.

Display resolution, 10-byte actors, SRAM and 128 KiB SPI layout are unchanged.
Flash remains 61,268 bytes, with 172 free. All 33 currently exposed WATCH
solutions win: two failed streams were replaced by original source replays at
the fixed -60 startup offset, and eight failing WATCH entries were withdrawn.
Their levels remain playable. Previous streams are retained in the audit.
See [PASS109_VALIDATION.txt](PASS109_VALIDATION.txt) and the
[comparison workflow](tools/LIX_ACCURACY.md). This build is not published;
uzenet.us still serves Pass 108 / development build 2.

# Pass 108: temporary skill descriptions

Selecting a skill now flashes its description in a seven-line gameplay strip
directly under the HUD. New selections replace the previous text immediately;
the strip disappears after two seconds. RATE/WAIT/4X notices move below it while
visible. The large icon/card is removed; SRAM and 128 KiB SPI RAM usage are
unchanged from Pass 107. Flash has 172 bytes free.
See [preview](default/skill-strip-validation/skill-strip-preview.png) and
[PASS108_VALIDATION.txt](PASS108_VALIDATION.txt).
Published as development build 2 on uzenet.us:
[download MEGALEMM.UZE](https://uzenet.us/api/roms/30/download).

# Pass 107: larger skill feedback

B/right-click now shows a two-second gameplay card with an enlarged flashing
tool icon and a plain action label, including DIG SIDE, DIG DIAG and BRIDGE.
It appears in the lower corner opposite the cursor. All fourteen skills pass
focused host and actual-AVR drawing checks; gameplay state stays unchanged.
The feature adds one SRAM byte and 44 ROM bytes overall, leaving 384 free.
See [preview](default/skill-notice-validation/skill-card-preview.png),
[flash phases](default/skill-notice-validation/skill-card-flash.png) and
[PASS107_VALIDATION.txt](PASS107_VALIDATION.txt).

# Pass 106: HUD readability

Digits and tool symbols now fit the native five-column format without losing
strokes. Selection is a steady yellow underline; status pairs have a white
colon, and direct DAC colors are corrected. HUD size and scanout instructions
are unchanged. All 28 live AVR layouts and focused regressions pass. ROM has
428 bytes free, with no additional SRAM or SPI RAM.
See [comparison](default/hud-readability-validation/hud-comparison.png) and
[PASS106_VALIDATION.txt](PASS106_VALIDATION.txt).

# Pass 105: hazard stack reduction and full checkpoint

Hazard run scanning now runs in assembly. Borrowing inactive HUD scratch cuts
the preparation frame from 52 to 26 bytes; actual AVR tests observe 18-24 more
bytes of stack clearance. The full checkpoint passes all 347 paired-game ticks,
with online stack margins of 42/46 bytes and loading minimum 30. Flash has 172
bytes free; SRAM and SPI RAM allocation are unchanged.
See [PASS105_VALIDATION.txt](PASS105_VALIDATION.txt).

# Pass 104: assembly trigger occupancy builder

Level-load trigger scanning now runs in assembly, removing nine helper stack
bytes while preserving all SPI requests and water/fire/exit behavior. The ROM
uses 74 fewer bytes, leaving 378 free; SRAM and SPI RAM sizes are unchanged.
Focused linked-instruction, host gameplay and SPI cadence checks pass.
See [PASS104_VALIDATION.txt](PASS104_VALIDATION.txt).

# Pass 103: assembly hazard batching

Hazard run encoding and eight-record SPI batching now run in assembly with no
saved registers, removing ten helper stack bytes. Packing the unchanged cache
initializer into spare alignment space saves another 22 ROM bytes (304 free).
All 35,321 focused batch cases and related regressions pass.
See [PASS103_VALIDATION.txt](PASS103_VALIDATION.txt).

# Pass 102: recover main-loop stack space

Keeping preview-age arithmetic in a separate leaf function removes main's
eight-byte persistent stack frame. ROM and static SRAM sizes are unchanged.
All 592,047 linked age cases, focused preview behavior checks and SPI cadence
checks pass. Full-game testing remains batched.
See [PASS102_VALIDATION.txt](PASS102_VALIDATION.txt).

# Pass 101: visual network prediction

Connected play can draw ordinary walkers one pixel ahead on flat, clear ground.
Each preview starts from confirmed state and expires after eight video fields;
skills, terrain and physics remain confirmed lockstep. No additional SPI RAM is
allocated; static SRAM grows by one byte. Packing assembly workers into audio
table alignment space recovers 84 flash bytes in the final layout.
All 347 paired-AVR ticks match through results and session closure.
See [PASS101_VALIDATION.txt](PASS101_VALIDATION.txt) for bounds and verification.

# Pass 100: assembly exit lookup

Wrapped exit detection now runs in assembly and reuses validated header scratch.
The exit helper uses eight fewer stack bytes; the ROM grows by 16 bytes.
All 14,330 focused cases, host gameplay units and linked SPI cadence checks pass.
See [PASS100_VALIDATION.txt](PASS100_VALIDATION.txt).

# Pass 99: assembly hazard pixel worker

Water/fire animation now paints sparse pixels in assembly while the C caller
retains SPI stream handling. All 55,298 focused cases pass. In 480 isolated
worker comparisons, assembly uses about 38% fewer cycles than the equivalent
AVR C loop. This trades 178 additional ROM bytes for worker speed; it is not
a whole-frame performance measurement.
See [PASS99_VALIDATION.txt](PASS99_VALIDATION.txt).

# Pass 98: assembly gadget spatial hash

Spatial-hash lookup now reads and decodes packed entries in assembly. Shared
record and header storage reduces the gadget handler's local frame from 48
to 39 bytes. Application flash drops another 84 bytes to 60,536 bytes.
Focused hash and behavior checks pass; full-game checks remain batched.
See [PASS98_VALIDATION.txt](PASS98_VALIDATION.txt).

# Pass 97: stack-free gadget contacts

Triggered-gadget containment now runs in leaf assembly, removing eight saved
registers from that helper. The ROM uses 60,620 bytes of application flash.
The batched two-player checkpoint reaches natural results after 347 matched
ticks, with observed gameplay stack margins of 47/49 bytes.
See [PASS97_VALIDATION.txt](PASS97_VALIDATION.txt) for test scope.

# Pass 96: assembly triggered-gadget decoding

Packed gadget records now decode in assembly without a local byte buffer.
The decoder uses 11 fewer bytes of stack; alignment makes the ROM 156 bytes
larger, leaving 764 bytes of application flash. All 5,377 focused cases pass.
See [PASS96_VALIDATION.txt](PASS96_VALIDATION.txt) for scope and measurements.

# Pass 94-95: trigger and collision entry points

Trigger occupancy/exact-pixel caching now runs in assembly. Physics wrapping
and single-tile probes share the assembly collision core, with no saved
registers on cache hits. These passes save another 272 bytes of flash with
unchanged SRAM. Focused checks pass; full-game checks are batched according to
[OPTIMIZATION_PROGRESS.md](OPTIMIZATION_PROGRESS.md).
See [PASS94_95_VALIDATION.txt](PASS94_95_VALIDATION.txt).

# Pass 93: assembly explosion masks

Circular explosion edits now use a stack-free AVR assembly tile worker for
exact integer-circle geometry, clipping and steel protection. The C caller's
local frame drops from 29 to 6 bytes. Real emulator checks compare both crater
types with independently calculated terrain and trigger-preserved pixels.
See [PASS93_VALIDATION.txt](PASS93_VALIDATION.txt).

# Pass 92: shared assembly mask worker

Builder/platform/cube additions and digger/basher/miner erasures now use one
AVR assembly worker for tile-local mask projection, mirroring, clipping,
steel protection and changed-pixel counting. It uses no stack. The surrounding
C functions keep wrapping and SPI batching; host builds retain the original
per-pixel loops. See [PASS92_VALIDATION.txt](PASS92_VALIDATION.txt).

# Pass 91: AVR terrain and collision assembly

The AVR now uses `world_critical.s` for packed terrain painting and the solid
tile cache. Host builds retain the C implementations as semantic references.
The assembly uses the existing timed SPI kernel calls and leaves interrupts
enabled. It introduces no persistent RAM and preserves the competitive rules.
See [PASS91_VALIDATION.txt](PASS91_VALIDATION.txt) for validation results.

# Pass 90: UzeNet UART v4 lockstep

UZENET now uses the shared current game endpoint for matchmaking, the
level-ready barrier and validated lockstep input grants. The old speculative
Room byte stub has been removed. Cable play and the existing competitive rules
are retained. See [NETWORKING.md](NETWORKING.md) for setup, rules and validation.

In competition each player has a hatch, an exit and a separate skill inventory.
Both can work on any lemming and the shared terrain. Any lemming entering your
exit scores for you; most rescued wins the timed Invertislands match.

## Pass 85 - AVR LTO display-write range guard

Pass 85 fixes a final-link `R_AVR_13_PCREL` overflow introduced by the Pass 84
display-backing repair calls. The two display-only `SpiRamWriteFrom()` calls now
use a nearby `.text.startup` naked trampoline which tail-jumps to the kernel
routine with a full-range AVR `JMP`. This leaves global linker relaxation and
all scanline timing unchanged.

# Pass 89: strict CUzeboxEX SPI completion handling

The timed SPI-RAM routines leave SPIF set because they do not poll SPSR.
Writing SPDR or changing SPSR's clock setting does not clear that completion.
Bootstream now reads SPSR followed by SPDR before handing the bus to
Bootloader5, including initial FAT setup. Its partial-sector receive routine
also reads SPSR before starting each byte so the write clears any old flag.
This prevents an SD wait from accepting the preceding RAM transfer's SPIF.

Compared with SFA2's 18-clock packed-byte renderer, MegaLemmings already has
a safe 27-clock stream; the pixel timing and scanline assembly are unchanged.
The existing relaxation-safe kernel address prologue is retained.

Build with AVR GCC 7.3.0 (`avr-gcc` on PATH), then run `make -C default`.
The rebuilt ROM uses 61,382 of 61,440 application flash bytes. AVR GCC 5.4.0
produced an oversized image even before this change; the linker now enforces
the 60 KiB application boundary instead of allowing PackRom to truncate code.
See `PASS89_VALIDATION.txt` for the native emulator regression and build details.

# Pass 84: hardware title budget + direct selector

Pass 84 changes the two hardware paths that Pass 83 proved were still failing.
Normal newly-published frames again use the cycle-matched SRAM+SPI scanout: the
frame is displayed from immutable AVR SRAM while its 3072-byte repeat image is
refreshed in SPI RAM during active video. This removes the full-frame foreground
copy from ordinary title/menu frames. The restored write path uses the kernel's
relax-safe `SpiRamSeqWriteStart()` plus an exact 18-clock phase compensation, and
clears `displayBackingDirty` at frame end without changing the 1820-clock line.
The foreground 3 KiB copy remains only as repair after an intentionally no-SPI
reserved frame and is now performed before that reservation is released.

On real AVR builds, SOLO no longer attempts the 591-entry bulk selector cache.
It immediately uses the existing short direct directory/text/preview reads; the
bulk cache remains compiled and exercised by host tests. This prevents one fault
in the >1000-read cache construction from poisoning the SD session before the
first preview fallback. Uncached selector mode leaves streamed menu music off.
See `PASS84_VALIDATION.txt`.

# Pass 82: real-hardware SPI timing / linker-relaxation fix

Pass 82 supersedes the Pass-81 title-workload hypothesis. Testing with zero
title walkers still flickered, while LOADING LEVELS remained stable because it
forces the SRAM/no-SPI renderer. The common fault is the real AVR SPI timing
that CUzeBox does not model exactly.

Two timing fixes are applied without changing the framebuffer format, level
data, gameplay, or SPI-RAM layout:

1. The custom SPI repeat renderer now places each command/address/dummy SPDR
   write on an 18-clock write-to-write cadence. Four added safety clocks are
   borrowed back from horizontal centering, so first-pixel phase and the
   1820-clock scanline remain unchanged. The 27-clock packed-byte pixel loop was
   already safely slower than the SPI transfer and is unchanged.
2. The Makefile no longer feeds the stock kernel spiram.s directly to the
   linker. tools/make_spiram_relax_safe.py copies the user's own kernel source
   and replaces only timing-critical `call spiram_address` with the equal-size,
   equal-time `nop + rcall` sequence. It also replaces the timing-critical
   `nop + jmp spiram_address` tail jump with `nop + nop + rjmp`. This prevents
   `-Wl,--relax` from shortening the intended four-cycle address-entry delay on
   real hardware while retaining linker relaxation everywhere else.

This second fix is also directly relevant to LEVEL LIST CACHE: selector entries
are stored with SpiRamWriteFrom(), so a relaxed kernel address call can corrupt
the SPI-RAM selector cache even when the SD reads themselves succeed.

Pass 81's configurable title crowd remains available (default 3, 0..9) only as
a presentation option; it is no longer considered the cause of the hardware
color fault.

# Pass 81: title crowd workload diagnostic

Pass 81 is intentionally a minimal hardware diagnostic over Pass 80. The moving
title crowd is reduced from nine procedural walkers to **three by default**. No
video-mode, SD, audio, selector, gameplay, level-pack, or link behavior is
changed. The walkers are framebuffer drawing, not Uzebox hardware sprites, so
this directly cuts title draw work while leaving scanout unchanged.

The crowd count is now a Makefile option:

```sh
make clean && make                         # 3 walkers (Pass 81 default)
make clean && make MEGALEMMINGS_TITLE_CROWD=0  # no walkers
make clean && make MEGALEMMINGS_TITLE_CROWD=9  # Pass 80 crowd
```

For hardware diagnosis, test 3 first. If the title still flickers, test 0. If 0
is stable while 9 flickers, the fault is strongly tied to title foreground
draw/publish budget. If 0 still flickers, the crowd can be ruled out and the
next investigation should stay in the repeat renderer / music-SD / publish path.

# MegaLemmings Pass 80 - post-publish menu audio + Bootstream retry

Pass 80 addresses two real-hardware observations from Pass 79 without changing
level data, gameplay physics, HUD timing, or persistent SRAM.

- **Menu/title audio refill moves after `updateDisplay()`.** The title song may
  still stream from SD, but SD work now starts only after a complete immutable
  SRAM frame has been published and while `displaySpiReserved` forces any
  overlapping field to repeat that SRAM frame. Input and title drawing begin
  immediately after VSYNC instead of waiting behind an SD refill. This targets
  the hardware pattern where the first title frame and `LOADING LEVELS` were
  stable blue, while music-active menu frames intermittently exposed the
  SPI-backed repeat path and unstable chroma. Title music is retained.
- **`MlBoot_ReadPart()` now retries CMD17/data-token failures up to three times.**
  The sector address is preserved across Bootloader5 calls and every failed
  attempt releases the card before retrying. The selector performs many raw
  partial-sector reads, so one transient command/token fault no longer aborts
  the complete 591-level cache build.
- Retains Pass 79's conservative SD payload clock, corrected HUD phase, and
  two-read-per-directory-entry selector compaction.
- Static SRAM is unchanged. The read routine uses five additional call-saved
  registers only on its transient stack while a sector is being read.

Hardware acceptance for this pass is intentionally narrow: title/menu chroma
must stay stable while music plays, and SOLO LEVELS must reach the first preview.
If selector loading still fails, the next step is CRC-verified/full Bootloader5
sector I/O rather than adding more blind retries.

# MegaLemmings Pass 79 - real-hardware NTSC phase + conservative SD clock

Pass 79 is a hardware-correction pass over Pass 78. It changes no level data, physics, selector format, gameplay SPI layout, or persistent SRAM.

- Corrects the Pass-77 compact HUD first-pixel adjustment from `HUD_HCENTER_CYCLES - 11` to `- 10`. The compact setup is ten clocks longer than Pass 76, not eleven. This restores the hardware-tested first-pixel phase and the original 1820-clock scanline cadence; a one-clock-short HUD line accumulated 16 clocks of phase error before the bitmap region and can disturb real NTSC color while an emulator still looks correct.
- Keeps the entire raw CMD17 read at Bootloader5's conservative SD SPI rate. Passes 76-78 accelerated the 512-byte payload to F_CPU/2 after the data token. The new path restores max SPI only after `SD_Release`, matching the stock Bootloader5/bootlib sequencing and avoiding an unnecessary real-hardware signal-integrity dependency.
- Retains Pass 78 Boolean semantics: `MlBoot_ReadPart()` returns 1 on success and 0 on failure.
- Expected AVR Program/Data size is effectively unchanged from Pass 78/77 because one call is moved rather than added overall and the HUD change is an immediate constant.

# MegaLemmings Pass 78 — Bootstream Boolean Fix

Pass 78 fixes the AVR-only dependency-read failure found on real hardware and in an emulator with resident Bootloader5. `MlBoot_ReadPart()` previously returned Bootloader-style status (`0` success / `1` failure), while `datafile.c` called it as a normal C boolean (`nonzero` success). Successful CMD17 reads were therefore rejected, and failed reads could be accepted with invalid destination data.

The assembly now returns **1 on success and 0 on failure**. This is a two-instruction semantic swap: no new SRAM, no level/data changes, and effectively no flash-size change from Pass 77. The 591-level `MEGALEMM.DAT` is unchanged.

# Pass 77: five-column direct-color HUD flash recovery

Pass 77 targets the final 1390-byte gap exposed by the real Pass-76 AVR build
(`Program: 62830`, `Data: 3838`) without trimming gameplay features or adding
SRAM. The 71-tile HUD bank is changed from eight stored direct-color pixels per
row to five. The fixed scanline renderer expands each row as
`0,0,1,2,3,4,4,4`, retaining 224x16 physical output and the hardware-tested
six AVR clocks per output pixel. Repeated edge pixels are used to prefetch the
next tile, so the active HUD path remains ROM-only, has no SPI access, and has
no data-dependent pixel branch.

The HUD table falls from **4544 to 2840 bytes**, a deterministic **1704-byte
flash saving**. The generator chooses majority direct-DAC colors in the merged
edge groups; compared with the Pass-76 8-column bank, only 252/4544 reconstructed
HUD pixels (5.55%) differ, all seven active HUD colors are retained, and 27 of 71
tiles are pixel-identical after expansion. No gameplay physics, audio, link,
filesystem, selector, or dependency data changes. See `PASS77_VALIDATION.txt`.

# Pass 76: Bootloader5 partial-sector flash recovery

Pass 76 removes Petit FatFs and `diskio.c` from the linked MegaLemmings ROM.
The game now requires Bootloader5 **5.0.06 or newer** and uses its fixed brown-interface
ABI only for SD/FAT initialization and the one-time `MEGALEMM.UZE` root lookup.
Bootloader5's required 512-byte initialization sector buffer temporarily borrows the
existing 3072-byte `displayBuffer` before the first frame is drawn, so no 512-byte
resident SRAM allocation is added.

After startup, the game uses a project-local partial-sector CMD17 reader and compact
FAT16/FAT32 cluster walker. It retains the existing 16-byte `DataFile` scratch,
supports fragmented files, and restores F_CPU/2 for sector payload transfer after
Bootloader5 has emitted the command safely. Gameplay remains fully SPI-resident and
continues to perform zero SD access after a level load. This change targets flash only:
the 591-level dependency, HUD renderer, title, audio waveforms, physics, and link
protocol are unchanged. See `PASS76_VALIDATION.txt`.

# Pass 75: target flash recovery

Pass 75 removes the `GetTrueRandomSeed()` dependency from cable auto-role, uses an exact three-page copy of the only stock mixer waves MegaLemmings actually references, removes the duplicate gray zero-count skill icon bank, disables the unused kernel fader, and enables AVR LTO plus linker relaxation. The two static-data reductions recover a deterministic **3584 flash bytes** before LTO/relax/fader savings. The 591-level dependency and cycle-critical HUD scanline renderer are unchanged. See `PASS75_VALIDATION.txt`.

# Pass 74: automatic UzeLink P1/P2 role negotiation

Pass 74 collapses the title screen's separate **LINK CABLE P1** and
**LINK CABLE P2** choices into one **LINK CABLE** entry. Both consoles now run
the same direct-UART discovery handshake and assign their roles automatically:
each advertises a small random token, the lower token becomes P1, the higher
becomes P2, and equal-token collisions are discarded and re-rolled. A matching
acknowledgement gates `Link_MatchReady()`, and discovery beacons remain active
through the pre-game synchronization phase so a console that enters link mode
later can still catch its peer. The scheme follows the role-negotiation model
used by Catacombs of the Damned rather than asking the player to coordinate
roles manually.

The negotiation fits into the existing two-byte self-synchronizing link framing.
Raw words 13664..13679 are discovery beacons and 13680..13695 are discovery
acknowledgements; gameplay remains 0..13631 and the existing UzeNet control
range remains 13632..13663. Negotiation stops once the link becomes ACTIVE, so
**gameplay packet format, gameplay bandwidth, and the 15 Hz scheduler are
unchanged**. The token/ack state overlays bytes that are otherwise UzeNet-only
in cable mode, and the discovery pacing reuses a pre-game scheduler byte; the
packed `LinkState` definition is byte-for-byte identical to Pass 73.

The title now has four choices: **SOLO LEVELS, UZENET, LINK CABLE, CONTROLS**.
Selecting LINK CABLE shows a FINDING PEER loading state; after negotiation it
shows the assigned P1/P2 role and only then requests the hidden link level. The
existing fixed-role `Link_StartCable(player)` API remains for regression tests
and source compatibility, while the player-facing path uses
`Link_StartCableAuto()`.

Host regressions cover lower-token P1, higher-token P2, equal-token collision
recovery, acknowledgement gating, and discovery continuing into tick-0 sync.
The complete gameplay/performance suite remains unchanged. `MEGALEMM.DAT` is
byte-for-byte identical to Pass 73. Real two-console testing remains the final
validation for UART/electrical startup and independent hardware entropy. See
`PASS74_VALIDATION.txt`.

# Pass 73: cursor-driven title menu + animated crowd

Pass 73 replaces the title screen's direct button shortcuts with a conventional
five-item front-end menu: **SOLO LEVELS, UZENET, LINK CABLE P1, LINK CABLE P2,
CONTROLS**. Joypad Up/Down moves a highlighted `>` cursor with wraparound and A
or Start confirms. Mouse users hover and click the same entries, so both input
styles now operate the same visible choices instead of relying on memorized
shortcuts.

The title presentation is also rebuilt procedurally: a two-line 2x-font
**MEGA / LEMMINGS** logo, a dynamic `<count> PUZZLES` line sourced from
`Levels_SingleCount()`, and a nine-lemming walking crowd along the bottom. The
crowd uses only a 9-byte PROGMEM phase table plus the existing `visualClock`;
there is no title sprite asset, SPI allocation, or persistent AVR animation
buffer. `visualClock` advances on the title and is reset before gameplay, so
this animation has **zero gameplay-frame cost**.

The controls subpage is reorganized into GAME / SPEED / VIEW / MENU sections.
`MEGALEMM.DAT` remains byte-for-byte identical to Pass 72, and the complete host
suite remains green with the same 60-Faller 32-read, Platformer 5/9-read,
flinger lookup, hazard-cache, and zero-gameplay-SD guards. See
`PASS73_VALIDATION.txt`.

# Pass 72: release selector polish + recoverable data errors

Pass 72 stays out of physics and focuses on making the 591-level build behave
like a finished release. The selector now shows the completed/total count and
supports **X = previous incomplete** / **Y = next incomplete**. Mouse users can
click the matching left/right `OPEN` targets. L/R retain ten-level paging and
the existing bottom row retains single-step, PLAY and WATCH controls.

Completion browsing does not issue one EEPROM read per level. The four stable
30-byte completion blocks are read once when the selector directory is staged,
using the existing 152-byte selector work union as temporary storage. Those
stable source-index bits are translated into a selector-order bitset packed into
the unused tail of the existing 128,000-byte SPI selector allocation. At 591
levels the directory plus completion bits uses **124,184 bytes**; even the
existing 609-level hard cap uses **127,967 bytes**, so selector capacity does not
shrink. Normal browsing and X/Y incomplete navigation use cached SPI bits and no
EEPROM traffic. The completed count borrows `cameraX` while the selector is
active, so Pass 72 adds **zero persistent AVR SRAM bytes**.

Startup and loading failures are now explicit instead of silently returning to
title or entering an invalid gameplay state. Startup distinguishes missing
`MEGALEMM.UZE`, unreadable header, bad header/magic, wrong data version, and bad
level directory. Runtime loading distinguishes selector-cache, level-directory,
palette, level-stream, and WATCH-data failures. Selector failures offer
**A RETRY / B TITLE**; solo level failures offer **A RETRY / B LEVELS**. Link
level load errors safely return toward title rather than starting partially
loaded gameplay.

The level/music/WATCH dependency is intentionally unchanged from Pass 71:
**591 solo levels + Invertislands**, 166 flingers, 248 Munchers, 41 WATCH proofs,
and the same `MEGALEMM.DAT` SHA-256. The complete host suite remains green and
the established runtime guards remain unchanged: 60 Fallers = 32 solid reads,
Platformer = 5/9 reads, the 40-flinger isolated contact = one occurrence read,
and gameplay remains zero-SD after loading.

See `PASS72_VALIDATION.txt` and `docs/FINISHING_ROADMAP.md`.

# Pass 71: Catapult/Steam flingers + 591-level release pack

Pass 71 completes the remaining supported triggered-gadget class without
sacrificing the resident-world hot path. The supplied Lix source tree admits
**30 additional solo levels**, growing the catalogue from **561 to 591 solo
levels** plus hidden 30+30 `Invertislands`. All 561 Pass-70 selector positions
are frozen and the new levels are appended, so completion bits, the persistent
last-level bookmark, and all existing WATCH indices keep their meaning.

Triggered gadget format v3 stores exact half-scale rectangles (up to 32x32), a
small reusable launch-behavior table, and per-occurrence mutable cooldown state
inside the existing 256-byte gadget trailer. Catapult and Steam launch vectors
are source-derived; facing-relative X launches are preserved, overlapping
flingers sum their vectors, Catapults rearm after their source cooldown, and
Munchers retain priority over flingers. Ballistic X/Y speed remains in the
existing `work`/`fallSpeed` bytes at source-pixel scale, with the existing two
`frame` bits reused as half-pixel remainders. `LemState` therefore remains
**10 bytes** and odd source velocities such as +3 or -1 are not rounded away.

Runtime lookup is spatially indexed rather than scanning every triggered gadget.
A **256-slot / 768-byte Bank-1 hash** stores an 11-bit tile key and up to two
6-bit occurrence indices directly in each three-byte slot. The 40-flinger
`Land of Rainbows and Unicorns` stress fixture resolves an isolated Steam contact
with **one occurrence-record read**; the two-Steam overlap in `Origami Master`
uses **two reads** and produces the exact combined (+4,+4) source launch. Only a
tile touched by more than two occurrences takes the rare fallback scan.

Pass 71 also removes the old 256-run static-hazard fallback generally rather than
special-casing `100 Ways to Die`. The camera-local animation cache now stores one
row-count byte per screen row followed by two-byte `{x/type,length}` runs, still
consumed in **one sequential SPI transaction**. Capacity is **497 runs** beside
the flinger hash; the exact worst shipped viewport is `100 Ways to Die` at
camera (162,66) with **470 runs**, and it animates normally. That viewport reads
1,011 cache bytes including its header/row counts; ordinary views remain
proportional to their own run count.

The final pack contains **166 flingers** across 30 levels (139 Steam, 27
Catapults) and **248 Munchers** across 99 levels. The first 561 Pass-70 levels
retain identical normalized directory metadata, all 2,244 compressed gameplay
streams are byte-for-byte identical, all 41 WATCH streams are unchanged, and
all 19 music streams/loop metadata are unchanged after relocation. The selector
cache remains 210 bytes/solo: 591 entries use 124,110 of 128,000 bytes, below the
existing 609-level hard capacity.

The complete host suite remains green. The established performance guards are
unchanged: 60 Fallers use **32 solid-tile reads**, Platformer uses **5 reads
through tick 9 / 9 through tick 26**, and 50 Walkers use one solid-tile read plus
one trigger-occupancy read with zero trigger-plane reads. Gameplay remains
zero-SD after loading.

Triggered gadget artwork is still resident/static rather than playing the full
source activation animation; launch/kill/rearm gameplay is implemented. The
sandbox does not contain the user's Uzebox kernel tree, so authoritative AVR
Program/Data size and real-hardware timing remain release gates.

See `PASS71_VALIDATION.txt` and `docs/FINISHING_ROADMAP.md`.

# Pass 70: triggered Munchers + 561-level release pack

Pass 70 resumes content expansion without changing the fast 608x200 resident
world or the 10-byte lemming state. The supplied Lix source tree admits **92
additional solo levels**, growing the release catalogue from **469 to 561 solo
levels** plus hidden 30+30 `Invertislands`. All 469 Pass-69 selector positions are
frozen and the new levels are appended, preserving EEPROM completion bits and
the persistent last-level bookmark.

Plain Lix `.T` gadgets are now supported as triggered **Munchers**. Their authored
trigger rectangles are converted at half scale, reflected placements mirror the
trigger geometry, exits retain priority over overlapping code-3 trigger pixels,
and each Muncher has its own source-length eating cooldown stored in the existing
256-byte resident gadget area in SPI RAM. The common lemming record remains 10
bytes and normal non-trigger contacts incur no trap scan. `.T` definitions with
`#FLING_*` directives remain intentionally excluded as Catapult/Steam gadgets
until their launch-vector physics is implemented; they are never silently treated
as lethal Munchers.

The selector cache is compacted from the 258-byte disk directory entry to the
210 bytes actually needed while browsing. The same 128,000-byte SPI allocation
therefore supports **609 solo entries**, while Pass 70 uses 561. The resident
world allocation and zero-gameplay-SD policy are unchanged.

The final dependency contains **92 Muncher levels / 212 Muncher occurrences**.
All existing 41 WATCH streams are migrated byte-for-byte into the expanded
561-entry UZRS directory. The first 469 levels retain identical authored metadata,
previews, palettes and decompressed visual/solid/steel/trigger data relative to
Pass 69; only their stream offsets move because the directory is larger.

Muncher artwork remains the resident first frame rather than animating through
the source eating frames; the gameplay cooldown is source-length accurate. This
is an intentional visual compromise for this pass and does not affect trigger or
rearm behavior.

See `PASS70_VALIDATION.txt` and `docs/FINISHING_ROADMAP.md`.

# Pass 69: release profile and usability polish

Pass 69 deliberately steps away from proof compatibility and targets the parts
of MegaLemmings that make it behave like a finished game. The fast resident
608x200 engine, 10-byte lemming state, 469-level solo pack, and all 41 embedded
WATCH proofs are unchanged. `MEGALEMM.DAT` is byte-for-byte identical to Pass 68.

Player-facing additions:

- **Persistent last solo level.** PLAY/WATCH records the selected solo level in
  a fifth EEPROM block, so `A SOLO LEVELS` resumes at the previous selection
  after a power cycle instead of always returning to level 1. Link play never
  overwrites this solo bookmark.
- **Persistent audio mode.** BOTH/SFX/OFF is stored in the same small profile
  block and restored at startup. Writes are skipped when the value is unchanged.
- **Practical 469-level browsing.** L/R page backward/forward by ten levels in
  the selector while the existing pointer targets and D-pad cursor remain intact.
- **Manual NUKE.** The deterministic NUKE operation that was previously exposed
  only to WATCH streams is now available from the pause menu in solo play.
- **Built-in controls page.** B/right-click on the title opens a compact controls
  reference; A/B/START returns. It reuses selector-only state and adds no SRAM.

The full host suite passes with 41/41 WATCH proofs and all resident-world, SPI,
hazard, selector, and hot-path performance regressions unchanged. See
`PASS69_VALIDATION.txt` and `docs/FINISHING_ROADMAP.md`.

# Pass 67: source-correct Digger cadence + Donkey solution proof

Pass 67 keeps Pass 66's compact airborne fidelity and moves Digger's repeated
stroke cadence from 12 to **13 physics updates**, matching Lix's frame 4..16
loop exactly. The first stroke remains frame 16. This does not add state,
collision probes, or SPI traffic; terrain deletion is slightly less frequent.

The cadence change affects only two of Pass 66's 40 embedded solutions. Both
remain straightforward with small Uzebox-specific timing variants:

- **Safety Nets** still saves 15/16 with the same five skills and targets.
  Platformer #1 moves from resident tick 101 to 224 and Platformer #2 from
  470 to 564; the remaining events are unchanged.
- **One is still not Enough!** returns to a 15-saved/0-dead win by moving its
  Platformer one tick, 513 -> 514.

The source Donkey Maneuver replay was previously only a diagnostic. Under the
13-tick Digger, an Uzebox timing variant using the exact same Digger + two
Cubers and target lix IDs saves **24/26**, above the required 23/26:

- Digger lix 0 at resident tick 375
- Cuber lix 2 at resident tick 565
- Cuber lix 4 at resident tick 808

Donkey Maneuver is therefore embedded as the 41st WATCH proof. The host suite
explicitly checks that the second Digger stroke occurs 13 phyus after the first.
`LemState` remains 10 bytes, the resident 2x2 collision world is unchanged,
and the Faller/Platformer SPI-read guards remain unchanged.

See `PASS67_VALIDATION.txt`,
`tools/MegaLemmings_pass67_proof_adjustments.json`, and
`tools/MegaLemmings_pass67_solution_additions.json`.

# Pass 66: compact Jumper/Tumbler fidelity

Pass 66 keeps the Pass 65 policy: normal gameplay fidelity and Uzebox speed take
priority over reproducing every source replay timestamp.  The resident 2x2
collision world, 10-byte `LemState`, and tuned no-square-root Exploder fling
remain intact.  The changes here use storage that was already free while a lix
is in `LEM_FLINGER`, so the common Walker/Faller/worker paths are untouched.

The shared ballistic state now distinguishes a true **Tumbler** with bit 7 of
`fallen`; bits 0..6 hold a saturating ballistic fall distance.  This enables the
important Lix behaviors without a new state byte: Jumper and Tumbler turn at low
walls, a climber-capable Jumper can enter the existing Climber path, a head-bonk
converts a Jumper into a rebounding Tumbler with half horizontal speed, and a
high-speed descending Jumper promotes to Tumbler.  True Batter/Exploder launches
start tagged immediately.  Ordinary non-torus Tumbler/Jumper landings now obey
the 126-source-pixel splat limit; vertically wrapping levels deliberately keep
the compact historical landing rule because the half-resolution axis-separated
trajectory can intersect post-wrap terrain at a different point than full Lix.
Safe Tumbler landings still fold Stunner directly to Walker rather than spending
state/code on the long Stunner animation.

The fall-distance counter is updated once per physics tick from the number of Y
steps actually completed, not once per substep.  No extra terrain probes are
introduced for the counter.  The only additional wall probe occurs after a wall
contact, to distinguish low-body turns from high-only contacts.

Replay validation is stricter but costs nothing in normal play: embedded
`ASSIGN_LEFT` / `ASSIGN_RIGHT` events now require the target to face the recorded
direction.  This exposed stale direction metadata in the retimed Safety Nets
variant and one Diamond Dash event; the proof annotations were corrected.  Two
Bomber proof timings also move by only 1-2 resident ticks after the Tumbler
wall-turn correction.  The result remains **40/40 WATCH proofs**.

Two tempting changes are intentionally rejected.  Moving the cheap Exploder
fling center to the literal current-Lix constant cut `Learn to fly` from its
winning proof to only 10 saved because the inexpensive radial approximation is
calibrated as a whole; adopting the exact square-root fling formula would be the
wrong tradeoff for Uzebox.  Lix's deferred simultaneous-Batter ordering is also
left out because it adds queue/update-order complexity for a rare edge case.
See `PASS66_VALIDATION.txt` and
`tools/MegaLemmings_pass66_proof_adjustments.json`.

# Pass 65: fast resident physics + Uzebox-adjusted solutions

Pass 65 deliberately prioritizes the existing fast Uzebox simulation over exact
source-replay timestamp compatibility. The 608x200 resident world remains a
2x2-source-pixel collision projection; the proposed exact-Y second solid plane
is **not** added because it would consume SPI RAM/bandwidth for proof fidelity
rather than clearly improving normal gameplay. Source proofs remain diagnostics,
while small Uzebox-specific timing variations are acceptable when gameplay and
skill semantics remain equivalent.

Two concrete changes are retained:

- **Platformer Shrugger2 packed flag fix.** `LemState.flags` is four bits, so the
  previous `0x10` Shrugger2 flag could never persist. Pass 59 already made the
  old Basher-pending `0x08` bit obsolete, so Pass 65 reuses that bit for
  Shrugger2. No bytes, SPI transactions, or collision probes are added; the old
  unused Basher-pending render marker is removed. A host regression forces a
  Platformer into stand-up and verifies the stationary countdown.
- **Safety Nets Uzebox solution.** The source proof's skill order and target lix
  IDs are unchanged. Retiming Platformer #2 from source tick 433 to 526 and
  Exploder2 from 1054 to 1068 produces the required **15/16** rescue count on
  the fast resident physics. This becomes the 40th embedded WATCH proof.

All host regressions pass with **40/40 WATCH proofs**. The hot-path measurements
remain unchanged: 60 Fallers use 32 solid-tile reads; Platformer uses 5 reads
through tick 9 and 9 through tick 26; `LemState` remains 10 bytes. See
`PASS65_VALIDATION.txt`.

# Pass 62: proof-matrix expansion + Platformer planning fidelity

Pass 62 expands the embedded WATCH set from 35 to 37 verified levels.  The new
proofs are `3 Lix 1 Miner` and `Off the Grid`; both were already compatible with
Pass 61 but were found by the broader replay-corpus audit rather than by physics
retiming.  The public `3 Lix 1 Miner` replay contains an explicitly impossible
Builder event used only to defeat an old replay-verifier timeout, so the embedded
proof intentionally contains only its meaningful Miner assignment.

The physics side adds source-backed Platformer next-brick planning, the
Platformer-specific solidity rule, source-phase-aware half-resolution probes,
and stand-up staging.  Builder also gains the trapped-inside-terrain recovery
path while retaining the resident collision projection already covered by the
proof suite.  `LemState` remains 10 bytes and the existing Platformer SPI guard
stays at 5 reads through tick 9 / 9 through tick 26.

`tools/scan_replay_corpus.py` can batch-map a local `lemforum-replays` checkout
to the 469-level MegaLemmings manifest and sweep each proof with
`host/replay_probe`.  See `PASS62_VALIDATION.txt` and
`tools/MegaLemmings_pass62_probe_matrix.json` for the measured results.

# Pass 61: source-proof expansion + Miner displacement fidelity

Pass 61 raises the embedded WATCH proof set from 32 to 35 source replays.
`A Real-World Application` and `Yet Another Diode` already solved under Pass 60
physics and were found by the new host replay probe. `One Direction` becomes
compatible after correcting the compact Miner so terrain-induced downward
displacement is compensated during its later diagonal movement, matching the
structure of current Lix Miner physics instead of adding both descents.

The new `host/replay_probe.c` can run source replay event streams directly
against MegaLemmings with a selectable synchronization offset, without first
rebuilding `MEGALEMM.DAT`. `tools/extend_solution_pack.py` can then preserve
existing UZRS streams and append newly verified proofs reproducibly. Persistent
`LemState` remains 10 bytes and the existing hot-path performance regressions
are unchanged. See `PASS61_VALIDATION.txt` for proof results and remaining
authenticity targets.

# Pass 57: Lix-scaled skill physics audit

Pass 57 supersedes the timing assumptions in Passes 55 and 56. Lix renders
more often, but its gameplay runs at 15 physics updates (phyus) per second,
which is already MegaLemmings' simulation cadence. Therefore Pass 57 keeps
Lix action-frame timing and halves only spatial distances.

The audit covers all 14 assignable skills. Builder and Platformer now follow
their source action frames and queue repeat assignments; Digger/Basher/Miner
use their source work frames and half-scale terrain masks; Walker/Runner use
the Lix step limits and conditional second Runner cycle; Faller/Floater carry
source fall speeds with a half-pixel remainder and reproduce the umbrella
opening speed sequence; Climber uses its 3 -> 4..12 frame cadence; Blocker has
the half-scale directional force field; Jumper/Runner-Jumper and Batter use
half-scale launch velocities; Cuber grows over frames 2..5; and solo Bomber is
immediate while link Bomber retains the 75-phyu five-second fuse.

Persistent storage does not grow: `LemState` remains exactly 10 bytes and no
new AVR-resident arrays were added. Existing per-state bytes (`fallSpeed`,
`fallen`, and `work`) carry source phases/remainders. The larger source terrain
masks are PROGMEM-only and are applied only on their sparse action frames.
UZLP v15 and `MEGALEMM.DAT` are unchanged.

Intentional low-resolution compromises are documented in
`PASS57_VALIDATION.txt`. In particular, MegaLemmings does not allocate separate
Ascender/Lander/Stunner/Shrugger state IDs; their short transition behavior is
folded into the nearest existing state. This avoids growing the 4-bit state
field or the 10-byte SPI lemming record.

# Pass 56: source-scaled Builder physics

Pass 56 corrects the Builder exposed by Level 7, **Tribute to Sliding**. The
Lix source is converted at half coordinate scale, so its 12x2 Builder brick and
+2-forward/-2-up cycle become a 6x1 brick and +1-forward/-1-up step here. The
old MegaLemmings Builder used a 5x1 brick and +2/-1 step, producing a staircase
that was twice as shallow as the authored physics.

Builder terrain work now occurs once every four 15-Hz physics ticks, matching
the source's 16-frame/60-Hz build cycle. The existing two-bit animation frame
provides the divider, so persistent SRAM cost remains zero. Reassigning Builder
to an active Builder now extends the uninterrupted staircase by another 12
bricks, instead of rejecting the assignment. Level data and UZLP v15 remain
unchanged. See `PASS56_VALIDATION.txt` for the regression details.

# Pass 46: optional per-level timers

Pass 46 adds a real optional countdown without changing current-Lix solo
semantics. UZLP v15 grows the directory entry from 256 to 258 bytes; the final
two bytes are a little-endian time limit in seconds. `0` means unlimited. All
469 bundled current-Lix solo levels remain unlimited, while hidden multiplayer
`Invertislands` now uses its authored 60-second limit.

The timer costs **no additional persistent AVR SRAM**. During gameplay the
selector-only `titleScrollClock` stores the timed flag and remaining seconds,
and unused high bits of the existing `physicsPhase` byte store the 0..14
subsecond simulation ticks. Countdown time advances on deterministic 15 Hz
physics ticks, so pause freezes it and the existing 4x mode advances it at 4x.
At zero, solo play succeeds if the required rescue count has been met and fails
otherwise; link play resolves immediately from the two rescue scores.

Timed gameplay replaces the lower-right `L###` HUD field with `MM:SS`; untimed
levels retain the existing level-number display. The added colon costs one HUD
tile (64 flash bytes). The solo selector cache is now 469 x 258 = 121,002 bytes,
still below its 128,000-byte two-bank envelope by 6,998 bytes. Gameplay remains
fully resident with zero SD access.

# Pass 45: per-level 16-color playfield palettes

Pass 45 turns the corrected Pass-44 bitmap palette into a level-specific SRAM
palette without changing pixel cadence. The renderer replaces each three-cycle
`LPM` lookup with a two-cycle `LD` plus one `NOP`; `displayPalette[16]` is
16-byte aligned so the existing low-byte index addition cannot cross a 256-byte
page. HUD scanout remains direct-DAC and independent.

UZLP v14 expands each directory entry from 240 to 256 bytes and stores the
level's 16 BBGGGRRR palette bytes after the 96-byte selector preview. Nine
indices are fixed for transparent sky and foreground gameplay colors; seven
indices are optimized independently for each level from the original Lix RGB
artwork. Visible terrain is never assigned the sky index. Runtime lemmings,
effects, menus and terrain additions use only fixed indices, so their colors do
not drift between levels.

The exact Lix source archive used by the previous pack was verified by rebuilding
the Pass-44 v13 level section byte-for-byte before re-quantization. All metadata,
selector previews, solid maps, steel maps and trigger/gadget streams remain
unchanged. Across the 469 solo levels, the per-level palettes reduce weighted
hardware-display RGB squared error by about 68.9% versus the corrected global
Pass-44 palette; all 469 improve and none regress in that metric. 421 of the 470
solo+link entries have unique palettes, and some levels use all 16 indices.

The richer index patterns compress less aggressively: the level section grows
from 5,666,879 bytes to 6,312,440 bytes before music. The selector cache still
fits in 128 KiB SPI RAM: 469 × 256 = 120,064 bytes, leaving 7,936 bytes of its
selector-only capacity. Gameplay remains fully resident and performs zero SD
reads.

Pass 44 fixes the bitmap palette at the DAC boundary. The level builder has always quantized source art against the intended 16-color RGB palette in `tools/lix_source.py`, but the assembly lookup bytes were encoded with the wrong channel bit placement for Uzebox video output. Uzebox uses `BBGGGRRR` (blue bits 7..6, green 5..3, red 2..0). The corrected 16 bytes are the nearest hardware colors to the existing RGB palette, so no level-data rebuild is required and every stored 4bpp index now produces the color it was originally quantized to.

# Pass 40: selector/HUD polish

## Pass 41: post-publish SPI/video arbitration

Pass 41 hardens the cycle-exact video path against occasional long physics
frames. `Game_AfterPublish()` now executes while `displaySpiReserved` is held.
The freshly published field still scans directly from immutable AVR SRAM. If
physics extends into another active field, that renderer also uses the SRAM
no-SPI path instead of reading the SPI repeat framebuffer while gameplay is
using SPI RAM. Once post-publish work completes, the reservation is released
and later repeat fields may use SPI normally.

This changes no gameplay timing and adds no persistent SRAM. It converts a
post-publish overrun from possible horizontal scanline corruption into a clean
repeated frame. Long level loading continues to use the existing conservative
`displayReserveSpi()` path.


Pass 43 makes the HUD/playfield color separation explicit. The 224x16 HUD is already a direct-DAC renderer, so its colors never consume the framebuffer palette. HUD assets are now restricted to a dedicated eight-color set and use semantic skill-category colors, while the 96x64 playfield/sprite renderer retains all sixteen independent palette entries. No black transition scanline, palette rewrite, or SRAM table is needed.

Pass 40 removes the selector's conversion/status line, hides the cursor during loading, and adjusts the three-digit selector level counter spacing. The active HUD skill no longer alternates colors: it pulses from black to the ordinary green icon while its numeric inventory count remains steady. The now-unused 14 selected-color HUD tiles were removed, saving 896 bytes of generated flash data with no SRAM cost. Level/audio data remain identical to Pass 39.

# Pass 39: prebuilt selector previews

Pass 39 removes the expensive runtime selector-thumbnail generation. UZLP v13 stores the exact 48x16/96-byte 1bpp preview in every level directory entry, so changing selection reads that bitmap directly instead of decompressing the entire 60,800-byte visual world. The selector image and AVR SRAM usage are unchanged; only the dependency grows by 96 bytes per level.

# MegaLemmings - Pass 39

## Pass 38: pointer-only level selector

Pass 38 keeps Pass 37 gameplay, resident 608x200 storage, and adaptive Pair14
networking unchanged. The level selector now uses one pointer UI for mouse and
joypad instead of maintaining device-specific browsing shortcuts.

- The bottom row is `<  <<        PLAY        >>  >`.
- `<` / `>` move one level; `<<` / `>>` move ten levels with wraparound.
- `PLAY` starts the currently displayed level.
- Mouse LMB and joypad A click the exact same five screen regions.
- D-pad only moves the shared pointer; L/R and Start no longer change/start a
  selector entry directly.
- The old horizontal-mouse swipe browsing path is removed, so moving the mouse
  never changes levels unless a button is clicked.
- B remains the joypad equivalent of RMB and returns to the title screen.

No persistent AVR SRAM, level-pack bytes, world format, or gameplay behavior is
changed by this pass.

## Pass 37: population-bounded loops + early draw cull + trigger occupancy

Pass 37 keeps Pass 36's fully resident 608x200 world and unified adaptive
Pair14 cable/UzeNet core unchanged, and removes more CPU/SPI work from the
normal gameplay hot paths. No gameplay SD access or visual streaming returns.

- Solo lemming loops now stop at `levelMeta.initial` instead of scanning all 60
  slots. Physics, spawn free-slot search, blocker-map construction/exact blocker checks,
  Batter/flinger neighborhood scans, cursor selection, terminal-blocker
  accounting, and the 60 Hz draw loop all use this bound. Link play deliberately retains all 60
  fixed 30+30 slots. A five-lemming level therefore scans five slots, not 60.
- The four-byte `LemRender` record is now culled against the 96x64 viewport
  before reconstructing the temporary ten-byte draw `LemState`. Off-screen
  crowds avoid state/flag/frame setup entirely at 60 Hz.
- A 238-byte one-bit-per-8x8-tile trigger occupancy plane is derived in spare
  Bank-1 SPI RAM while the level loads. Eight tiles share one cached occupancy
  byte, so ordinary terrain can reject hazard/exit checks without reading the
  resident 2bpp trigger plane. One exact decoded trigger result is packed into
  the existing descriptor scratch bits so repeated same-position checks still
  hit without another trigger-plane read. No persistent AVR SRAM is added.
- Non-wrapped terrain mask edits now fetch each PROGMEM mask row once per tile
  row rather than once per candidate pixel. This trims Bash/Mine/Dig/Build/Cube
  inner-loop overhead while preserving the existing tile-batched SPI mutation.
- Link rescue accounting was audited: Pass 36 already had exactly one score
  increment per saved lemming. Pass 37 adds a regression that enforces that
  invariant rather than changing correct code.

The 50-walker host hot-path case records one shared solid-tile SPI read, one
coarse trigger-occupancy read, zero 2bpp trigger-plane reads, and zero full
blocker scans. A separate draw regression puts four of five Bashers lemmings
off-screen and verifies that only the visible lemming constructs draw state.

Bank 1 now uses 60,800 bytes of visual world, 2,600 bytes of resident music,
64 bytes of Pair14 history, and 238 bytes of trigger occupancy, leaving 1,834
bytes free. `MEGALEMM.DAT` is byte-identical to Pass 36 and the catalog remains
469 solo levels plus hidden Invertislands.


## Pass 36: unified Pair14 cable/UzeNet lockstep + adaptive field lag

Pass 36 keeps Pass 35's fully resident 608x200 world and physics caches, but
replaces the separate cable-style scheduler with one deterministic `LinkCore`.
Direct UART and UzeNet now differ only in connection setup and byte transport;
once a match starts, both carry the exact same two-byte gameplay word and run
the exact same adaptive 60 Hz field scheduler.

- MegaLemmings has 844 possible deterministic commands per 15 Hz tick: NONE, QUIT,
  RATE-/RATE+, and 60 lemmings x 14 assignable skills. Combined with tick
  modulo 16, all gameplay input occupies 13,504 states and fits in 14 bits.
- The Pair14 wire word is exactly two bytes. The first byte is always `0x81`
  through `0xEA`; the second always has bit 7 clear. There is no sync byte,
  player byte, CRC, ACK/NACK, latency report, version field, or gameplay command
  wrapper. Traffic is 30 bytes/sec/player at the 15 Hz capture rate.
- The framing is self-synchronizing: if a second byte is lost, the next legal
  high-bit first byte replaces the incomplete packet. Direct cable repair uses
  only duplicate ordinary gameplay words; receiving an old duplicate implicitly
  asks the peer to resend its stored word for that tick.
- Local pointer/camera movement and skill selection remain immediate. Only
  deterministic mutations are captured on the independent 15 Hz input clock.
  Simulation normally executes every four 60 Hz fields, but if a remote word is
  late it slips by one field while input capture keeps running. This builds only
  the jitter cushion the actual transport requires.
- Lag recovery is also field-granular. After eight consecutive ticks whose pair
  is already available by field three, one physics interval is shortened from
  four fields to three, paying back exactly 16.7 ms without ever executing two
  physics ticks in one video frame. A direct wire should therefore stay near
  zero additional cushion, while a TCP-serial bridge or UzeNet path can adapt
  upward automatically.
- UzeNet still uses Room's existing ROM identity / RSVP / ready setup before
  gameplay. Pair14 setup replies are compact two-byte reserved values selected
  server-side from the authenticated ROM identity. There is no gameplay protocol
  negotiation or version exchange.
- The eight-entry local/remote deterministic history is stored in a new 64-byte
  Bank-1 SPI reservation immediately after the resident song cache. No new
  persistent AVR history arrays are allocated.

The title controls are now `A/LMB = SOLO`, `START = UZENET`, `X = LINK P1`, and
`Y = LINK P2`. UzeNet automatically receives its canonical P1/P2 slot from Room;
the manual P1/P2 choices remain only for a direct cable.

`MEGALEMM.DAT` is unchanged from Pass 35. The catalog remains 469 solo levels plus
hidden Invertislands, and gameplay still performs zero SD I/O.

## Pass 35: 60-lemming physics hot-path caches

Pass 35 keeps the Pass 34 608x200 fully resident architecture unchanged and
optimizes only the 15 Hz physics peak. No runtime SD path or world-cache
streaming is reintroduced.

- The unscanned 57-byte HUD back page is now fully exploited during physics:
  10 bytes hold the current `LemState`, 40 bytes hold a four-entry direct-mapped
  8x8 solid-tile cache, and 5 bytes hold a 16-pixel blocker occupancy map.
  Total transient use is 55 bytes and adds no persistent AVR SRAM.
- Collision tiles are shared across all lemmings for the complete physics tick.
  Terrain-changing skills and explosions invalidate the four entries before any
  subsequent collision probe, preserving edit correctness.
- The resident world descriptor uses its previously spare three bytes as a
  last-trigger-byte cache. A normal walker therefore does not reread the same
  SPI trigger byte for exit detection and the immediately following hazard test.
- A five-byte coarse blocker map is built once per physics tick. Walkers whose
  X +/-2 neighborhood contains no blocker skip the old 60-entry exact blocker
  scan completely. Exact wrapped X/Y distance checks are still used whenever a
  nearby blocker zone is occupied.
- Host performance regression with 50 co-located walkers records one solid-tile
  SPI read, one trigger-byte SPI read, and zero full blocker scans for the tick.
  A separate nearby-blocker case verifies that the prefilter cannot suppress a
  real turn.

`MEGALEMM.DAT` is byte-identical to Pass 34; the catalog remains 469 solo levels
plus hidden Invertislands.

## Pass 34: 608x200 fully resident rollback

Pass 34 deliberately abandons the Pass 26+ runtime visual-streaming architecture.
Every gameplay level is restricted to a **608x200** half-scale canvas and all
mutable/rendered world planes are decompressed into 128K SPI RAM before play.
Scrolling therefore performs **zero SD reads or seeks**. The complete current
level song is also preloaded into otherwise-free SPI RAM during the loading
screen; if that preload ever fails, gameplay stays silent rather than falling
back to SD streaming.

The later gameplay work is retained: 60 lemmings, all 14 assignable Lix skills,
torus X/Y, deterministic UART link play, compact Pass-30 LevelMeta/SRAM cleanup,
and SPI-backed expanded hatch/exit metadata. Recuration against the same Lix
source yields **469 solo levels + hidden 30+30 Invertislands**. The first 396
Pass-25 selector positions are preserved. Within the 608x200 envelope the pack
contains 39 torus levels, up to 30 hatches, and up to 5 exits.

SPI layout is fully resident: bank 1 holds the 60,800-byte 4bpp world followed
by a 2,600-byte song cache; bank 0 holds the repeat framebuffer, 15,200-byte
solid plane, 15,200-byte steel plane, 30,400-byte 2bpp trigger plane, a 256-byte
gadget table, and the 600-byte full lemming-state store. There is no visual
cache refill path during gameplay.


## Pass 30: AVR stack/headroom and transient top-strip corruption fix

Pass 30 keeps the complete Pass 28 v10 dependency and 629-level catalog, but
reduces AVR SRAM pressure and removes the startup-only hatch opening animation.
The level title/author are now selector-only scratch inside the existing 240-byte
`GameWork` union instead of living permanently in `LevelMeta`; resident
`LevelMeta` therefore drops from 111 to 55 bytes. The shared SD scratch is 16
bytes (music needs at most 15) instead of 32. Based on the Pass 28 hardware
measurement of 3914 bytes, this should reduce static Data by exactly 72 bytes
before linker-layout effects.

The deepest visual-cache fill temporaries and the current 10-byte physics
`LemState` borrow the non-front 57-byte HUD page. That page is never scanned
during those phases and is rebuilt before its next publish. This does not add
SRAM, and host `-fstack-usage` modeling drops `World_EnsureViewport` from
256 to 208 bytes and the 60-lemming physics core from 208 to 160 bytes.

The first four hatch overlays now draw only their final stable frame. This
removes the only foreground animation that naturally stopped after the first
~16 gameplay ticks, matching the hardware report of temporary animated
corruption near the top of the display. Exit animation is unchanged.


## Pass 28: SPI-backed gadgets + 629-level conservative pack

Pass 28 removes the four-hatch/four-exit compatibility ceiling without growing
the resident `LevelMeta` footprint. Total hatch/exit counts, ploder mode, and
torus flags are packed into the same two metadata bytes used by Pass 27. The
first four gadget records remain inline for the existing animated overlay; full
hatch lists and sparse exit-trigger tiles live in the resident world stream.

Hatch lookup happens only when a lemming spawns. Exit detection is now a sparse
2bpp spatial lookup rather than a per-lemming loop across every exit. Extra
hatches/exits beyond the first four are baked into the random-access visual
chunks, so a 44-hatch level does not create a 44-gadget per-frame draw loop.

The conservative solo catalog grows from **605 to 629 levels**, preserving the
first 605 selector positions. Hidden 30+30 `Invertislands` remains the final
link entry, giving 630 UZLP v10 entries. The largest accepted gadget cases now
include **44 hatches** and **12 exits**. Only two compatibility blockers remain
in the bundled 874-level source scan: triggered traps/flingers and populations
above 60. See `docs/PASS28.md`.


## Pass 27: torus topology + 605-level conservative pack

Pass 27 adds exact horizontal/vertical Lix torus wrapping without increasing
persistent AVR SRAM. Torus flags occupy spare `LevelMeta` bits; camera motion,
physics, proximity tests, exits, hazards, terrain edits, and the random-access
visual cache all wrap across the exact authored width/height. The pack builder
emits seam-safe virtual overhang chunks, so non-64-aligned torus dimensions do
not require runtime image composition.

The curation scan also corrects an old compatibility assumption: current Lix
ignores `#SECONDS` in single-player (the field is multiplayer overtime; old
pre-2014 files may retain obsolete solo limits). Those files therefore do not
need a MegaLemmings countdown. The conservative pack grows from **532 to 605 solo
levels**: 29 timer-field levels plus 44 torus levels. Hidden 30+30
`Invertislands` remains the link-only final entry, for 606 UZLP v9 entries. The
first 532 solo positions and stream payloads remain byte-identical to Pass 26.

Only three compatibility blockers remain: triggered traps/flingers, populations
above 60, and levels exceeding the current four-hatch/four-exit metadata. See
`docs/PASS27.md`.


## Pass 26: streamed world + 532-level conservative pack

Pass 26 removes **map dimensions** as a compatibility restriction. The visible
renderer is still 96x64 and the 60-lemming compact AVR render pool is still 240
bytes, but the complete 4bpp world is no longer required to live in SPI RAM.
Instead, mutable 1bpp solidity is stored as 8x8 tiles, steel/hazards are sparse,
and immutable source artwork is loaded into a 256x128 SPI visual cache in
random-access 64x64 SD chunks.

This covers the complete dimension envelope of the bundled Lix source set. The
current conservative solo pack grows from **396 to 532 levels** while preserving
all Pass-25 selector positions 1-396. Hidden 30+30 `Invertislands` remains the
final link-only entry. The widest accepted level is 1280x200, the tallest is
320x1000, and `Run Forrest!` is 650x970 (630,500 half-scale pixels).

Steady rendering cost remains tied to the 96x64 viewport, not map dimensions.
Physics no longer reads full-height collision columns: a small 8x8 solid-tile
probe makes collision cost essentially independent of map height and reduces
peak SPI/stack pressure in large crowds. Camera cache changes can cause an
occasional refill pause while scrolling, but ordinary in-cache scrolling and
physics do not pay for the larger world.

The 4-byte render record is repacked for **11-bit X and 10-bit Y** without AVR
SRAM growth. Host regressions exercise slot 59 at X=1176 and Y=920. UZLP moves
to version 8 with random-access visual chunks and variable-sized collision
streams. See `docs/PASS26.md`.

Map size is therefore no longer why the remaining Lix levels are rejected. At the end of Pass 26, the remaining 342 sources were blocked by timers, torus,
triggered traps, populations above 60, and/or more hatches/exits than the
current metadata allowed. Pass 27 removes the timer and torus categories.

## Pass 23: Lix skills + deterministic link play

Pass 23 is built from the hardware-working Pass 21 branch. It retains the
60-lemming SPI-backed state architecture, adds all six remaining assignable
Lix skills (Walker, Jumper, Runner, Platformer, Batter, Cuber), and expands the
logical skill inventory to 14 while keeping the same eight physical HUD slots
through a sliding skill strip. Generated HUD graphics use 150 of 256 tile IDs.

Direct two-Uzebox play is available from the title screen with **X = LINK P1**
and **Y = LINK P2**. Both consoles simulate the same world; compact UART0
packets exchange only deterministic commands. A hidden 30+30 **Invertislands**
entry provides the first real link map and exercises all 60 lemming slots. In Pass 23, the
normal single-player selector remained the original 25 levels. See
`docs/PASS23.md` for protocol, controls, data-layout details, and current
multiplayer limitations.

Pass 21 keeps the hardware-tested **96x64 4bpp** renderer from Pass 19 and
Pass 20's interaction/completion fixes, while raising the crowd limit from
**24 to 60 lemmings** without enlarging the permanent AVR lemming pool.
Pass 19 widened the gameplay
bitmap from **92x64 to 96x64 at 4bpp** while
keeping the same hardware-proven rendering architecture:

```text
SPI-RAM world -> AVR SRAM framebuffer -> lemming/UI compositing in SRAM
              -> one direct SRAM scanout -> sequential SPI repeat copy
```

There is still no direct-to-SPI compositor and no intentional reduction in the
game render rate. `World_ReadViewport()` still performs exactly 64 row
transactions; each row is now 48 bytes instead of 46. The post-active backing
copy grows from 2944 to 3072 bytes. Relative to Pass 18, that is only **256
additional SPI bytes per newly rendered frame** (128 read + 128 backing copy).

The scanout does not pay a 96x14-clock width. A packed pair now uses an
alternating **13/14-clock** pixel cadence, so 48 packed bytes occupy 1296 clocks.
Pass 18 used 46x28 = 1288 clocks, therefore the active span grows by only eight
clocks. The first-pixel phase is retained and eight clocks are removed from the
line tail, preserving the established 1820-clock scanline cadence. Vertical
layout remains 64 logical rows doubled to 128 physical scanlines plus the
16-line 224-pixel tile HUD.

## Pass 21: 60-lemming streamed state

Pass 20 kept 24 complete 10-byte `LemState` records in AVR SRAM: 240 bytes.
Pass 21 reuses those same 240 bytes as **60 four-byte render records**. Each
record stores global X/Y, state, direction, animation frame, and only the visual
flags needed to draw the lemming.

The complete 10-byte simulation records are persistent in unused SPI-RAM bank
0 starting at `0xD000`, immediately after the 24 KiB hazard map. Physics still
runs after `updateDisplay()`, when the published framebuffer is scanned directly
from AVR SRAM and SPI is free. It streams one active full record into a local
`LemState`, updates it, writes it back, and refreshes that lemming's compact
render record. This avoids using the framebuffer as physics scratch while it may
be owned by scanout.

Selection and blocker proximity use the compact render pool directly. Skill
assignment reads/writes only the selected full record. Flinger explosions use
the render pool to reject distant lemmings before touching their full SPI state.
The bundled Pass-20 `MEGALEMM.DAT` is unchanged because its 25 curated levels are
all at or below 20 lemmings; the conversion tools now preserve populations up to
60 for future pack rebuilds.

## Pass 19 SRAM reclaim (retained)

The extra four pixels require 128 framebuffer bytes. To keep static SRAM close
to the already-working Pass 18 build, Pass 19 reclaims **97 bytes** elsewhere:

- `LemState`: 12 -> 10 bytes by packing state/direction/frame/flags: **48 B**
- live skill counts reuse `LevelMeta.skills[]`: **8 B**
- eight tiny game mode/boolean fields occupy two packed bytes: **6 B**
- mouse button/presence/cursor-acceleration fields are packed: **2 B**
- shared SD scratch: 64 -> 32 bytes: **32 B**
- selector mouse accumulator: 16 -> 8 bits: **1 B**

Thus Pass 19 is only about **31 static bytes larger than Pass 18** despite the
128-byte framebuffer increase. Using Pass 18's source-level estimate, that is
roughly **3836 bytes static / 260 bytes maximum stack ceiling**. The real
`avr-size` result is authoritative.

The full level loader also no longer allocates an unused `LevelMeta` temporary.
That removes roughly 100 bytes from its peak stack path. The smaller 32-byte SD
scratch can make one-time level loading perform more Petit FatFs refill calls,
but music is stopped and SPI is reserved during those loads, so this cannot
reduce gameplay frame rate.

## Selected-skill HUD marker

The selected skill is indicated by the icon itself blinking between the
selected and normal artwork at about 2 Hz. The numeric remaining count stays
stable. Pass 20 removes the separate `>` arrow so the HUD remains visually
clean while still making the active skill easy to spot.

## Load-safe streamed music

Title music belongs to the title screen only. Entering the selector hard-stops
music before metadata/preview SD access; the selector is silent. Music is also
hard-stopped before every seek-heavy preview or full world load, and level music
starts only after the world reconstruction and long SPI reservation have ended.

Runtime music uses `MUSIC_ENGINE=STREAM`, `STREAM_MUSIC_RAM=1`, and
`SONG_BUFFER_SIZE=16`. The 19 converted tracks live in the UZMU tail of
`MEGALEMM.DAT`; SFX remain flash-resident. `Audio_FrameStart()` performs the only
normal-play music SD refill immediately after `waitDisplayBufferAvailable()` and
inside the zero-wait frame-start SPI reservation. The shared SD scratch is now 32 bytes; music borrows at most 15 bytes for the
song ring refill, so no second transfer buffer is required.

To rebuild the generated soundtrack after editing `data/midi/*.mid`:

```sh
cd default
make music-data
```

## Pass 13 armed Basher and persistent progress

Assigning a Basher no longer wastes the skill merely because the lemming is a few
pixels away from its eventual wall. If the target is walking, the skill is armed
without changing locomotion state. The lemming may walk and climb the normal
small 1-2 pixel contours; at the first forward wall that cannot be stepped over,
the armed action changes to `LEM_BASHER` and cuts normally. World-edge reversal,
blocker reversal, falling, hazard death, or assigning a different exclusive work
skill clears the pending action. Re-clicking an already armed lemming is rejected
without consuming a second Basher. A small tool marker indicates the pending state.

Level clears are persistent. UZLP v7 retains the stable
`sourceIndex` from the complete 874-level source scan before curation. Four 30-byte
EEPROM payload blocks provide 960 completion bits, so a selector reorder or a later
curation expansion does not change the identity of an existing level. The selector
caches one completion lookup when the selected metadata changes and displays
`DONE`; there is no EEPROM read in the per-frame draw path. Writes are skipped if
the bit is already set.

## Pass 11 physics/compatibility fixes

Lix has two different bomb skills behind the traditional bomber slot. `EXPLODER` is the non-flinging imploder; `EXPLODER2` removes a larger circular area and throws nearby lemmings. Earlier MegaLemmings passes merged them, which made level 5, **BEHIND YOU**, effectively unsolvable. Pass 11 stores the ploder subtype per level, uses the Lix five-second fuse, a low-resolution Lix-scale crater, and a small ballistic flinger state. The flinger reuses existing `LemState` scratch bytes, so this fix adds no per-lemming SRAM.

Levels may now contain up to four hatches and four exits. Releases alternate through the hatches and any exit accepts a lemming. This unlocks five additional conservatively compatible single-player levels and also provides the structural groundwork for a future two-player mode.

Lemmings cycle through four hair/body palettes instead of every crowd member being visually identical.


## Hybrid HUD

The HUD is 28 columns x 2 rows of 8x8 direct-color tiles. It contains:

- all eight skill icons
- remaining count for every skill
- selected-skill highlight
- saved/required count
- level number and pause indicator

Two 57-byte tilemap pages are used so foreground builds the next HUD while the
scanline renderer displays the previous one. Only the tiny tilemap changes per
frame; terrain does not need to be redrawn to update counters.

The HUD is display-only. The cursor always remains in the 96x64 bitmap
coordinate system, so moving toward the top of the playfield never jumps or
snaps into the 224-pixel-wide HUD. The selected skill is communicated by the
blinking skill icon; the count remains steady.

## Input

### Menus

Level selector:

- cursor is always visible
- D-pad: moves the shared pointer only
- `<` / `>`: click to move backward/forward one level
- `<<` / `>>`: click to move backward/forward ten levels
- `PLAY`: click to start the displayed level
- A and LMB are the same pointer click; B and RMB are the same back action
- L/R and Start have no selector shortcut behavior
- mouse movement alone never changes the selected level
- a 48x16 terrain overview is generated on demand from the selected level's existing compressed terrain stream; green marks hatches and yellow marks exits

In gameplay, Start opens a real pause menu showing the complete scrolling level
title, author, current rescue progress, and the six-item control menu. The
shared cursor position is the sole source of the highlighted option: D-pad
movement moves that cursor exactly as it does in gameplay, and crossing a menu
row changes the selection. A/LMB confirms; Start/B/RMB resumes immediately.
Mouse-only users can open the same menu by pressing both mouse buttons together.

### Gameplay

Mouse:

- move: cursor, always confined to the 96x64 playfield
- edge: scroll world
- RMB: cycle to the next available skill
- LMB creature: assign the selected skill

The mouse therefore needs only its two normal buttons for continuous gameplay.
The normal two-button mouse mapping remains unchanged. Pressing both mouse buttons
together is reserved as the pause-menu chord, so no third mouse button is required.

Joypad (with or without a mouse on the other port):

- D-pad: move shared cursor; long holds accelerate
- edge: scroll world
- A: same primary click as LMB
- B: cycle only skills that still have uses remaining
- L/R: decrease/increase release flow; it can never become slower than the level-authored start
- X held: 4x simulation fast-forward
- Y: center on selected creature
- Select: quick pause
- Start: open the in-game menu

The in-game menu contains `CONTINUE`, `RESTART`, `RATE`, `SPEED 1X/4X`,
`AUDIO BOTH/SFX/OFF`, and `QUIT`. The pointer chooses the row for both mouse and
joypad users; there is no separate Up/Down menu-index jump. LMB/A activates the
row and RMB/B/Start leaves the menu.

## Classic skill set

MegaLemmings implements:

- Climber
- Floater
- Bomber
- Blocker
- Builder
- Basher
- Miner
- Digger

Climber/Floater are persistent abilities. Bomber is an independent countdown.
Builder adds terrain; Basher/Miner/Digger/Bomber remove it. Visual 4bpp terrain,
1bpp collision, and 1bpp steel remain synchronized.

A plain Blocker is terminal in the current classic-skill subset: there is no
release skill that changes it back to a Walker. After all lemmings have spawned,
plain blockers therefore count as **accounted for** alongside saved/dead
lemmings when deciding whether the level has ended. A blocker with an active
Bomber fuse does not count as terminal because its state can still change. This
prevents an already-solved level such as `Blockers` from waiting forever on
permanent direction changers.

## Safe-fall calibration

The safe-fall threshold remains calibrated to half-scale Lix geometry rather
than the much shorter early prototype world:

```text
safe fall       63 pixels   (126 in full-resolution Lix)
floater opens   30 pixels   (60 in full-resolution Lix)
terminal fall    4 px/tick
```

This prevents the earlier failure where a normal hatch drop could look correct
until contact with the floor and then immediately deactivate the lemming.

## Full scrolling level titles

Pass 6 stored only 23 visible title characters, so merely adding a marquee
would still have scrolled truncated text. Pass 7 expands the external directory
title field to 40 bytes and regenerates the full level pack. The longest current
source title is 36 characters.

The selector leaves short titles centered. Long titles pause at the left edge,
scroll one pixel every two video fields to expose the end, pause there, and then
scroll back. Common Lix punctuation is now represented by the 3x5 font, and
smart dashes/quotes are transliterated when the pack is built.

## Selector preview and pause menu

The level selector draws the same persistent cursor used during gameplay. A
48x16 1bpp thumbnail is reconstructed on demand from the selected level's 4bpp
visual stream; hatch and exit trigger positions are overlaid as green/yellow
pixels. The 96-byte thumbnail still aliases the lemming-state array, so it costs
**zero additional static SRAM**.

Start does not destroy progress by reloading the level. It switches to
`GAME_MENU`, which freezes the 15 Hz simulation while retaining the current
world, lemming states, skill counts, and camera. `CONTINUE` resumes that exact
state; `QUIT` returns to the selector and regenerates its preview.

## Curated Lix level pack, permanent hazards, and 4bpp source art

Pass 11 expanded the conservative pack to **25 levels**. Pass 24 grew that to
94, and Pass 25 keeps all 94 existing selector positions stable while appending
302 maps that fit the larger canvas, for **396 solo levels total**. Pass 10 added
Lix permanent hazards without
weakening the curation rules; later passes add multi-hatch/multi-exit support,
distinct Lix ploder types, tile groups, and the remaining assignable skills.

Supported gadget hazards are now:

- `.W`: water, acid, tar, lava, goo -> drowning
- `.F`: fire, lasers, sawblades, braziers -> burning

The converter reads the Lix gadget frame grid, draws frame 0 into the level's
4bpp visual artwork, applies any custom trigger-area `.txt` metadata, and stores
a separate 2bpp hazard-type map. Triggered/flinging `.T` gadgets remain rejected:
their one-at-a-time timing, cooldown, or launch behavior can materially change a
puzzle and is not approximated as an always-on death rectangle.

The stable original entries 1-25 are:

1. Bashers
2. Climbers and Floaters
3. Blockers
4. Miners
5. BEHIND YOU
6. Fire up the bomb squad
7. Tribute to Sliding
8. It's a Long Way Up
9. Backslash
10. 6 Gaps, 5 Builders
11. Low Clearance
12. Detour
13. You'll Get Over It
14. Key to the Sacred Kingdom
15. Turnabout Sisters
16. Diggin' the Air
17. Jerboa Garden
18. Overhead
19. Parrot Cage
20. Scraping the Scripture
21. The Bottomless Closet
22. Cache Lines
23. Pantheon of the Moon
24. Chimney Climber
25. Sheep Must Sleep

The Pass 25 converter recognizes all 14 assignable Lix skills. A normal candidate
still rejects `.T` triggered/flinging gadgets, torus rules, a source timer,
population above 60 (without adaptation), extra downscaling, unsupported skill
names, or missing assets. Tile groups and supported `.W`/`.F` hazards do not
disqualify a level.

Lix's `-1` unlimited-skill convention remains explicit: any of the 14 supported
assignable skills becomes 99 uses; unsupported skill names reject the candidate.

### Pass 25 hazard runtime representation (historical)

Pass 25 used a column-major 608x200 **2bpp hazard map**:

```text
0 none
1 water / drowning
2 fire / burning
3 reserved
```

It occupied 30,400 bytes in the Pass 25 SPI-RAM layout. Pass 26 replaced this
with a tile lookup plus sparse hazard records; no AVR SRAM buffer is added. Physics samples the lemming's foot position; falling checks every vertical
substep so a fast fall cannot skip a thin laser/water trigger. A hit transitions
to a short visible Drowner/Burner state before the lemming is counted dead.

### Pass 25 source-color terrain and gadgets (historical)

Pass 25 stored row-major 608x200 4bpp source art quantized to the
16-color framebuffer palette (global through Pass 44, per-level from Pass 45). Terrain, water, fire and permanent hazard
art are therefore part of the level image rather than synthetic runtime fills.
Collision and steel stay independent from the visual image.

Pass 26/27 retain four logical streams but use random-access visual chunks, an
8x8-tiled mutable solid plane, sparse steel, and sparse hazard records instead.

### Selector preview SRAM

The 48x16 selector preview remains 96 bytes but aliases the 24-entry lemming
state array, so it still costs **zero additional static AVR SRAM**.

## Pass 12 input, release rate, and fast-forward

The pointer no longer has an inactivity lifetime. `Input_cursorVisible()` and
the mouse compatibility visibility query remain true, so title, selector, gameplay, pause menu, and result screens keep the pointer visible; Pass 40 intentionally hides it during loading. The two-byte cursor timeout counter was removed from `InputState`.

The D-pad is always allowed to update the shared pointer. This matters when a
normal joypad and a mouse are connected simultaneously: either device can take
over without unplugging the other. Gameplay no longer interprets the D-pad as
a separate direct camera pan when a mouse is present; all scrolling is driven
consistently by the pointer reaching the playfield edge.

Release flow uses a small 1..9 logical setting. RATE 1 preserves the level's
authored Lix spawn interval. Higher settings interpolate down toward one 15 Hz
physics tick between releases; therefore the player may accelerate a level but
not make it easier by releasing more slowly than its original setting. The
active interval is precomputed only when RATE changes, so the physics loop gains
no divide/multiply cost.

Holding SNES X runs one ordinary 15 Hz logic tick per 60 Hz video field, giving
4x simulation speed. The pause menu also offers a persistent 1X/4X toggle for
mouse-only play. There is no alternate fast physics engine and no change to
collision precision.

## Self-contained UZE dependency

`gameinfo.properties` contains:

```text
dependency=MEGALEMM.DAT
```

The program region is the normal fixed 60 KiB area after the 512-byte UZE
header, so dependency byte zero is at file offset 61,952. Runtime mounts Petit
FatFs once, opens `MEGALEMM.UZE` once, and seeks within that trailing level pack.
No separate data file needs to be copied to the SD card.

SD/PFF and SPI RAM share the SPI bus. Long level-stream loads use
`displayReserveSpi()` so scanout is forced to the SRAM path, and the loading
screen is published before that work begins. Music is the deliberate exception:
its tiny 16-byte-ring refill is scheduled immediately after the active frame
retires, before other foreground work.

## SPI-RAM layout

Pass 26/27 use variable-size streamed worlds rather than the old fixed 608x200
planes:

```text
SPI bank 1
  0000-FFFF  first 64 KiB of mutable 8x8-tiled 1bpp solid plane

SPI bank 0
  0000-0BFF  video repeat framebuffer                         3072 B
  0C00-....  solid overflow, sparse steel, hazard lookup/data
  ....-BDA7  remaining variable world-data area
  BDA8-FDA7  256x128 4bpp visual cache                       16384 B
  FDA8-FFFF  60 x 10-byte full lemming state                   600 B
```

Every packed level is host-loaded to verify that its exact solid/steel/hazard
representation stays below the visual-cache boundary.

## Building the level pack

The supplied Pass 27 `default/MEGALEMM.DAT` contains **605 solo levels plus hidden
Invertislands**. The first 532 selector positions match Pass 26; newly compatible
levels begin at entry 533. `tools/MegaLemmings_compatible_scan.json` records the full
874-candidate v9 scan.

A reproducible rebuild preserves the prior selector order, appends the link map,
then regenerates the music directory at its new absolute offset:

```sh
python3 tools/build_level_pack.py /path/to/LixD-master /tmp/MEGALEMMINGS_CURATED.DAT \
  --manifest tools/MegaLemmings_compatible_scan.json --policy curated
python3 tools/expand_level_pack.py PASS26_MEGALEMM.DAT /tmp/MEGALEMMINGS_CURATED.DAT \
  /tmp/MEGALEMMINGS_SOLO.DAT --manifest tools/MegaLemmings_manifest.json
python3 tools/add_link_level.py /tmp/MEGALEMMINGS_SOLO.DAT /path/to/LixD-master \
  default/MEGALEMM.DAT
python3 tools/build_music_pack.py --data default/MEGALEMM.DAT
python3 tools/verify_level_pack.py default/MEGALEMM.DAT
python3 tools/verify_music_pack.py default/MEGALEMM.DAT
```

The Pass 27 verifier checks all **606 directory entries / 2,424 level streams**,
including torus visual overhang geometry.

## Uzebox build

Place the project under `uzebox/demos/MegaLemmings/`:

```sh
cd default
make clean && make
```

The build uses the kernel's `petitfatfs/pff.c` and `petitfatfs/diskio.c` and
requests two SPI-RAM banks (`spiram=2`). `packrom` appends `MEGALEMM.DAT` to the
finished UZE.

## Validation performed here

- level-pack policy scan across all 874 source candidates: PASS
- all six added assignable-skill mechanics have host regressions: PASS
- solo pack expands to 605 entries while all Pass 26 entries 1-532 retain their positions; hidden link map is entry 606: PASS
- all 2,424 v9 level streams decode to exact variable-size visual/solid/steel/hazard representations: PASS
- source-color test: Bashers uses at least eight framebuffer palette entries: PASS
- selector preview decode from the 4bpp stream: PASS
- preview/lemming union removes the separate 96-byte static preview allocation
- every curated level loads and produces a viewport in the host harness: PASS
- water -> Drowner and fire -> Burner trigger/death-state tests: PASS
- steel, live terrain erase/add, HUD, RMB skill cycling, pause/menu flow: PASS
- strict host C build with `-Wall -Wextra -Werror`: PASS

Final `avr-gcc` link, CUzeBox timing, and physical Uzebox/SD/SPI-RAM testing still
belong on the target tree.

### Petit FatFs seek support

The external level pack requires `pf_lseek()` for random access inside the appended `MEGALEMM.DAT` dependency. Uzebox Petit FatFs declares `pf_lseek()` in `pff.h` even when its implementation is disabled; the stock `pffconf.h` default is `PF_USE_LSEEK=0`. The project Makefile now compiles the kernel Petit FatFs object with `-DPF_USE_LSEEK=1`, resolving the link-time `undefined reference to pf_lseek` failure.


## Pass 14a hardware timing fix
Pass 14's per-row SPI hazard shimmer was removed after hardware testing showed reduced game speed and occasional bad display lines. Hatch and exit animation remain as framebuffer-only overlays; hazard artwork remains static. Pass 23 later upgrades the dependency directory to UZLP v7 without changing this video behavior.

## Pass 16 MIDI sources

The supplied Master-System-style music set is now canonicalized under `data/midi/` as stripped SMF0 with exact `S`/`E` markers, Uzebox channels 1-4, stable music patch numbers, and channel 4 using note-as-noise-patch semantics. See `data/midi/README.md` and `docs/PASS16.md`.

## Pass 17 streaming schedule

`main.c` orders each displayed frame as:

```text
waitDisplayBufferAvailable()
Audio_FrameStart()       <- refill 16-byte STREAM ring first
Input_update()
Game_HandleInput()
Game_Draw()/publish
Game_AfterPublish()
optional reserved level load
```

The generated UZMU pack is structurally verified and a host-side model simulates
the 16-byte producer/consumer ring for all 19 songs. No simulated stream stalls
occur, including producer-side loop rollover and the padded one-shot song end.
Physical Uzebox testing is still required to confirm SD latency leaves the same
video-line margin on the target card/hardware.

## Pass 42: SPI-resident level-selector directory

Pass 42 removes the remaining SD stalls from normal level browsing. On first
entry to the solo selector, a `LOADING LEVELS` screen is displayed and all 469
256-byte UZLP directory entries (120,064 bytes) are staged in otherwise
disposable SPI RAM. The 3 KiB Bank-0 video repeat buffer is deliberately left
untouched; the cache uses Bank 0 from `0x0C00` upward and continues in Bank 1.

The bulk transfer borrows the existing 152-byte selector/render work union, so
no persistent AVR SRAM is added. After staging, `<`, `<<`, `>>`, and `>` read
metadata, text, and the prebuilt 96-byte preview entirely from SPI RAM. These
small reads use the immediate field SPI reservation and no longer stop title
music or perform Petit FatFs seeks. Loading gameplay invalidates the selector
cache before the resident world reuses those SPI regions. Returning to the
selector after gameplay rebuilds the directory once; title-to-selector re-entry
without gameplay reuses the existing cache immediately.

## Pass 47: bounded 15 Hz water/fire animation

Permanent water and fire hazards were reintroduced as a sparse 15 Hz overlay
while keeping their collision plane completely static. Pass 47 established the
camera-local Bank-1 run-cache concept. Pass 48 subsequently removed Pass 47's
unsafe framebuffer scratch and changed preparation to a row-at-a-time trigger
scan that never modifies the live framebuffer; Pass 49 moved rebuilding to the
protected post-publish phase.

Normal 4x fast-forward and link play retain the baked static hazards to protect
their heavier simulation/network schedules. During camera motion normal play
also displays the baked frame; animation resumes once the camera is stable. The
current cache size/consumer rules are documented under Pass 50 below; historical
Pass 47 details remain in `PASS47_VALIDATION.txt`.

### Pass 49: stop-scroll cache scheduling

Hazard animation cache construction occurs in `Game_AfterPublish()` rather than
at the start of `Game_Draw()`. During scrolling hazards remain on their baked
frame; the first stable frame is also static, then the camera-local cache is
built under the existing post-publish SPI reservation and animation begins on
the next draw. Hardware testing showed that moving the rebuild alone did not
eliminate the final single-row artifact; Pass 50 addresses the remaining
per-frame SPI transaction cost.

### Pass 50: single-transaction hazard overlay

The remaining stop-scroll line was traced to the overlay consumer. Pass 49 read
the run cache four records at a time with a fresh `SpiRamReadInto()` transaction
for every 12 bytes. Dense hazard views could therefore add more than one hundred
SPI transactions to a frame just when animation resumed. This recreates the
transaction pattern documented by Pass 14a, where 64 extra hazard reads caused
slowdown and occasional bad horizontal lines on hardware.

`World_DrawHazardAnimation()` now opens one `SpiRamSeqReadStart()` transaction,
consumes the six-byte header plus all visible run records with
`SpiRamSeqReadInto()`, and closes it once. The runtime cache is capped at 256
runs, bounding record traffic to 768 bytes. An exhaustive scan of every legal
96x64 camera position in the current UZLP v15 pack finds a maximum of 244 runs
(`Laser Deathroom (Part 2)`, camera 86,114), so every shipped level remains
animated. A future viewport exceeding 256 runs safely falls back to the baked
static hazard frame.


### Pass 54: remove dense-crowd guard

Pass 52's pathological dense-crowd draw suppression was removed after the AVR
build produced a black screen/clicking boot failure at 62228 program bytes.
Pass 54 intentionally restores the proven Pass 51 game/render code exactly.
The incremental hazard-cache fix remains; only the optional crowd renderer is
removed. The rare 30-40-lemming pile-up edge-line case is accepted rather than
spending additional code space on it.

## Pass 55: slower destructive-skill cadence

The early low-resolution physics moved Diggers, Miners, and Bashers one pixel on
every 15 Hz simulation tick, which made tunneling visibly too fast. Pass 55
keeps the 15 Hz simulation clock but throttles only the destructive terrain
steps: Digger and Miner act every other physics tick (7.5 px/s), while Basher
acts on two ticks out of every three (10 px/s).

This adds no persistent AVR SRAM. Digger/Miner reuse their existing two-bit
animation-frame parity; Basher's 0..2 cadence occupies the otherwise-unused high
two bits of `physicsPhase`. The cadence is simulation-clocked, so pause, 4x and
link determinism remain consistent. Terrain erase calls are less frequent than
before, so the change slightly reduces worst-case physics/SPI work rather than
increasing it. See `PASS55_VALIDATION.txt` for regression details.

## Pass 59: replay-driven Lix physics and WATCH solutions

Pass 59 adds a compact UZRS solution pack and a `PLAY / WATCH` selector path.
Only solutions that actually complete under MegaLemmings' current physics are
exposed as WATCH proofs. Replay playback uses the normal 15 Hz simulation and
loads its entire stream into the otherwise-unused 808-byte Bank-0 SPI gap during
level loading, so there are no replay SD reads during gameplay.

The same pass tightens source-backed Lix timing for release/spawning,
Faller/Lander/Floater, Climber/Ascender, worker replacement and manual skill
start phases. `LemState` remains 10 bytes. See `PASS59_VALIDATION.txt` for the
performance guardrails and the deliberately deferred Platformer collision audit.

## Pass 60: source-backed Miner steel reaction

Pass 60 continues the Pass 59 replay-driven physics audit. `World_EraseMaskChecked`
now reports whether a deletion mask overlapped protected steel while reusing the
steel data already read by the eraser. Miner frame 2 uses that result to match
current Lix: a steel hit immediately turns the lix and returns it to Walker.

A comparable Basher steel-turn experiment was intentionally not merged: treating
any steel under MegaLemmings' compact Basher mask as a Lix `wouldHitSteel()` hit
breaks the verified WATCH solution for Time Is Running Out 3. The Basher path
therefore remains a documented next authenticity target rather than weakening
the replay proof suite.

### Pass 63 solution-proof compatibility

Pass 63 raises the embedded WATCH proof set from 37 to 38. The new proof is
`One is still not Enough!` (level 417), which now saves 15/16 because a
Platformer can enter an exit directly after its worker update instead of having
to return to Walker first. The pass also keeps regression-safe Miner no-op
swing continuation, three-point Digger support, and tighter Batter support/hit
zone behavior. See `PASS63_VALIDATION.txt` for the tested and rejected
half-scale source projections; all 38 proofs and the existing SPI-read guards
pass in the final tree.

## Pass 68: Miner half-phase fidelity

Pass 68 keeps Pass 67's 13-phyu Digger cadence and 41 verified WATCH proofs,
and corrects two zero-cost Miner subpixel bookkeeping details.  The existing
Miner half-source-pixel Y phase now participates in anti-shock debt and
future-ground row projection.  These changes add no `LemState` bytes, terrain
probes, or SPI transactions.

Circular Saw Conundrum remains a diagnostic rather than a proof target: several
host-side Batter-duration and final-Miner solution variants were tested without
improving its 1/10 source-proof result.  No extra runtime machinery is added for
that level.

## Pass 83: hardware repeat-scanout isolation and selector fallback

Pass 83 follows hardware evidence that the normal title/menu path could still
show alternating-line background corruption while the no-SPI LOAD ERROR screen
remained stable. The 3072-byte foreground framebuffer backing copy now publishes
`displaySpiReserved` for its entire SPI transaction, closing the last known path
where active scanout could enter the SPI repeat renderer while foreground code
still owned the bus. The repeat renderer also delegates the RAM command/address/
dummy prologue to the stock kernel `SpiRamSeqReadStart()` implementation; only
the fixed-rate pixel stream remains local, with a five-clock compensation keeping
the existing first-pixel phase.

The 591-entry selector directory cache is now explicitly optional. If that long
one-time transfer fails, SOLO immediately reads the selected level's metadata,
text and preview through the existing uncached dependency path rather than
stopping at `LEVEL LIST CACHE`. Direct fallback leaves menu music stopped because
selector navigation itself needs SD access; cached hardware retains the previous
fast/music-enabled behavior. See `PASS83_VALIDATION.txt`.
