# SPI and Uzenet integration

The v0.9.2 release is build 2026122701. Root-only FAT lookup saves
354 flash bytes, leaving 356 bytes free and the same 768-byte static stack
reserve. It adds no combat or scanout work. All 44 release checks passed;
see the final section for the new artifact. The preceding audit build and its
partial test runs below are historical evidence, not this release's gate.

The shared client is pinned to uzenet-main commit
[`68aac37a20727ca1359b12779c7e404caea49979`](https://github.com/weber21w/uzenet-main/commit/68aac37a20727ca1359b12779c7e404caea49979).
`vendor/uzenet/snapshot.json` records the exact source hashes. The AVR build
uses `un_minimal_avr.S`; portable lifecycle tests use its C reference. Both
use the unchanged `un_pad` policy. SFA2's compact client and the current
`un_easy` lifecycle were the comparison designs. Contra's boot helper also
keeps provisioning, saved links and TLS setup with UNTool.

Upstream main was rechecked at `a8e35628f4e08ea193c7c3205b0e6624db2354cf`.
Its sole additional commit changes Uzesweeper and its catalog entry; the shared
client, firmware, SPI rig and tested server sources are unchanged. The new
Uzesweeper design transfers a waiting board at initial join through game-specific
confirmed EXCHANGE words. This shooter still starts paired play from a fresh
shared campaign; adopting that optional late-join behavior would require a
separate gameplay/state-transfer design and additional space.

The game's four protocol slots remain grouped into two shooters. Each shooter
owns two two-byte slots, preserving absolute source coordinates, buttons and
aim profile without truncation. START uses deferred replies, automatic delay
capped at four input samples, and zero rollback. Simulation consumes only
confirmed grants, including the delayed local sample. The original single
player and independent co-op resource rules are unchanged by this update.

Startup probes PA7 at 9600 without an ESP reset, negotiates 115200 with a
12-byte burst cap, finishes the borrowed baud request, then waits at least
34 ms before switching. A successful CANCEL keeps the entered session and
baud for another game. Failed entry/close uses bounded cold recovery. TX must
remain high while disabled: current firmware recognizes UART BREAK as reset.
PA7 remains open drain with its AVR pull-up disabled, including offline play.
TLS NOT_READY is retried with a fresh START tag after 250 ms; retries of an
unanswered request retain the original tag and body.

The full `un_easy` streaming helper, voice, spectator snapshots and rollback
are optional protocols, not prerequisites for this confirmed lockstep game.
Its input queues and name buffers would require additional static RAM. This
port retains its 768-byte static stack reserve. No prediction or invented
remote input is used to conceal a missing grant.

## SPI timing contract

RAM uses mode 0, MSB first, SPI2X/divider 2: nominal SCK is 14.31818 MHz at
28.63636 MHz CPU. RAM initialization explicitly writes sequential mode 0x40.
SD initialization precedes RAM initialization. PB4/SS is already driven as
the kernel's VIDEOCE output. SD and RAM chip selects are separate.

`check_spi_timing.py` executes the linked instruction stream, including
CALL/RCALL costs and actual branches. It covers RAM initialization, scalar
and block reads/writes, bank wrap, 144/167-line scanout with real mixer/UART
instructions, and polled SD commands starting with stale SPIF. The build
carries the status/data clear at SD command entry even with an unpatched SDK.
Global linker relaxation must remain disabled for SPI, scanout and sound.

Timing conventions are deliberately separate:

| Event | Minimum instruction-start gap | Qualification |
| --- | ---: | --- |
| RAM OUT to next OUT | 18 CPU cycles | Meets the shared rig's measured transmit-acceptance boundary |
| RAM OUT to receive IN | 17 CPU cycles | Software-model assumption; physical receive boundary unmeasured |
| Final OUT to CS-high SBI start | 17 CPU cycles | SBI itself takes two cycles; physical CS boundary unmeasured |
| Polled SD OUT to next OUT | At least 29 CPU cycles in command fixtures | SPIF polling and stale-flag handoff checked |

The older assembly comments count cycles after OUT completes. A named
17-cycle delay normally means 18 cycles between OUT instruction starts.
Adding two cycles indiscriminately would confuse transmit acceptance with
receive availability and CS timing.

The physical evidence is uzenet-main's
[`UNTestRig/spi-timing/RESULTS.txt`](https://github.com/weber21w/uzenet-main/blob/68aac37a20727ca1359b12779c7e404caea49979/client-programs/UNTestRig/spi-timing/RESULTS.txt).
It establishes the 18-cycle TX boundary on one console; its SRAM reference
failed, so it establishes neither correct receive latency nor safe CS release.
These software checks cannot certify an unidentified RAM part or an actual
board. Physical SRAM readback and logic-analyzer qualification remain required
before describing all SPI timing as hardware verified.

Foreground asset/audio accesses own the bus with `video_busy` outside the
scanout window. SD loads disable bitmap scanout and audio consumption. Audio
sequencing reads SPI only in the foreground; interrupt callbacks publish
already prepared SRAM frames. The linked callback control-flow check rejects
SPI register accesses and unverified indirect calls. Bitmap scanout is the
intentional interrupt-owned SPI reader; the tile HUD performs no SPI access.

The UART free-space/READY decision is atomic against the receive producer.
Its timer guard allows the critical section only in low-byte phase 0x20..0x3f,
where both 910- and 1820-cycle periods leave enough time before compare.
The linked test measures the longest guarded path rather than assuming the
compiler retained its timing. The foreground no-work assembly guard remains.

The UART also runs during all three vertical-sync sections. Previously only
normal scanlines serviced RX; a reply crossing the vertical interval could
overrun the AVR hardware FIFO (observed sticky DOR bit 0x08). The pre/post
sync rising edge remains at instruction cycle 60, and normal HSYNC still
returns in 208 cycles. UART work follows the fixed vertical edge: those calls
now return in 145 cycles; the equalization path returns in 93 cycles, well
before the independently scheduled compare-B edge. The common UART routine
still takes 66 cycles. This adds no SPI accesses or audio sequencing to IRQs.

The project-local `src/video/uartFast.s` variant restores the zero register
`r1` on every RX, TX and ring-full path. The previous UART service left ring
indices in it, although bitmap cursor and HUD address calculations assumed
zero. RX padding and the overflow sequence are rearranged at the same cycle
count; the TX padding restores zero in its existing 15-cycle allowance.
The 72 branch fixtures use nonzero ring indices, and native DAC validation
also leaves an empty UART ring at nonzero indices.

## Verification and packaging

Run `tools/check_spi_timing.py`, `tools/check_vertical_uart.py` and
`tools/check_network_lifecycle.py` after
building. Release staging requires all three hash-matched reports as well as the
existing campaign, audio, physical mouse, visible cadence and two-peer tests.
Use a server/emulator pair with the same UDP wire generation: the pinned
revision uses UV3. An older local checkout may still use UNR2 even when the
UART-facing protocol remains version 4. The network report records the server
commit and wire family; the user's development checkout need not be changed.
`build/port` reports identify the exact UZE hash and test scope. A frozen
rendering or protocol fixture is not an implemented gameplay test.

Only one padded `OPWOLF.UZE` is needed at runtime; packrom's `dependency=`
payload contains all data. Intermediate data files are build artifacts.
Local audit builds are not published releases; publication still requires
the complete release gate and a new release identity.

The local audit artifact is `build/audit/OPWOLF.UZE`, SHA-256
`aeca325f8374333c0a25ce7cfa683fbe77f6849e0b580463544a0314e5e03c03`.
It contains 61,438 program/data bytes, leaving only two flash bytes below
the bootloader boundary. Static SRAM is 3,328 bytes, leaving the required
768-byte static stack reserve. More runtime features need flash savings first.

Hash-matched audit evidence in `build/audit/verification.json` includes:

- 97 linked SPI cases, plus 8,192 atomic flow-window cases.
- 72 linked vertical/normal UART RX, TX, overflow and mixer branch cases,
  and 36 native mixer timing cases.
- 1,800 active co-op fields with the P2-only physical mouse packet workload:
  900 world updates and 900 pictures, with zero late draws, raster misses,
  input losses or audio underruns. Health/ammo refills are test fixtures.
- 1,200 fields observed at actual scanout entry: 600 pictures, all intervals
  exactly two fields, including the P2-only mouse workload.
- Controller routing, independent aim preferences and mouse gestures.
- A bounded two-console UV3 run: 64 requested combat steps, 63 matching
  completed states, zero UART faults, 240 fields per console with exact
  two-field picture intervals, and successful CANCEL/rejoin with both entered
  sessions reused (`audit-network-transport.json`).

The extended final-artifact network run passed its native combat comparison
threshold (at least 500 states), exact two-field online cadence, retry/pause
checks and all five mission handoffs with 24 matching states each. The runner
terminated that process before the remaining fixtures and final report, so
this is partial evidence, not a passed full network suite. Its log is
`build/audit/final-network-campaign.log`. A separate bounded run passed the
remaining presentation and session lifecycle fixtures (`audit-network-remaining.json`):
retry/pause, ending/replay, synchronized debug inputs, both ambush variants, all
four attract panels, missing-input stalls and successful CANCEL/rejoin. That
run skips the five ordinary handoffs through confirmed debug advance; it is
not an unassisted campaign playthrough or a complete release qualification.

Earlier candidate `39ed5a33f776600d761fa554844a704ecc4e7330bbe1939f333d4d0cbd7a5536`
passed the complete network suite and a separate legacy UNR2 compatibility
run; those results do not qualify the final artifact. UART framing remains
version 4 across the UV3 and UNR2 relay generations.
The published/default UZE is retained until a complete release is qualified.

## v0.9.2 release

Build 2026122701 replaces the generic FAT path parser with the exact root SFN
lookup for `OPWOLF  UZE`, vendoring the storage helper and its headers for
reproducible builds. FAT16/FAT32 support, SD error handling, and the embedded
asset payload are retained. Host fixtures check chained root directories,
read/seek equivalence and failure paths. Native boot is covered by the complete
AVR release suite. No instructions are added to the combat or scanout paths.

Program size is 61,084 bytes: 354 bytes saved against the audit candidate,
with 356 bytes free. Static SRAM and the 768-byte reserve are unchanged.
Release SHA-256: `77883d0dda8c5e45aeda6a4ed696769e642185c6193260c4b1ef6d344e3160d0`. All 44 checks passed, including twelve original-quota AVR clears, all measured
30 fps workloads and the complete two-peer network suite. The source build is
byte-identical; publication is subject to the independent staging gate.

Upstream was refreshed before publication to
`9d580836` (Oregon Trail publication metadata). Intervening changes add
optional firmware LAN-room interfaces and other-game updates. Operation Wolf
and the canonical shared UART client are unchanged; this release qualifies
the tested central Room path, not the new optional LAN discovery modes.

## v0.9.3 release: menus, retry and mouse settling

Build 2026122702, SHA-256
`7f7fca451630aab34e5999d54757a70c6f57e7c9f5424a682371122f4d7e2061`,
uses 61,240 application flash bytes and unchanged static SRAM. The complete release qualification is recorded in the matching verification
reports distributed with source.

The native chooser explicitly selects LOCAL 1P, LOCAL 2P or UZENET. Cursor
setup follows for the active local players before local play or matchmaking.
The original attract loop and setup timeout are no longer part of this UI.
Retry invalidates renderer atlas tags and defers flipped/special artwork until
the source's first graphics transfer, preserving the original logical flags.

The controller reader clocks both ports together and requests motion if either
reports a mouse. Clearing the 128-byte cursor overlay now occupies latch-high;
the input-override path still clears it independently. Packet initialization
and menu/signature decoding also occupy settling intervals. Ordinary bit waits
are shorter while the button-to-motion gap has an explicit longer minimum.
The linked-instruction audit exercises 48 port/profile/menu cases without
interrupts, checks decoded input against C and verifies overlay clearing.
Minimum measured intervals are 652 cycles latch-high (22.77 us), 234 cycles
before first clock (8.17 us), 248 cycles between reads (8.66 us) and 468 cycles
at the motion boundary (16.34 us). These exceed the documented Hyperkin
170/336 SNES-master-cycle read/boundary floors. Electrical behavior and real
Hyperkin hardware remain unqualified.

Hash-matched emulator endurance checks pass 1,800 fields for each mouse mask
1, 2 and 3: 900 pictures, no late pictures, no raster/input misses, and 1,800
audio updates per window. These use explicit life/ammo refills. A separate
P2-only mouse scanout check observes 900 pictures across 1,800 fields and 899
consecutive intervals of exactly two fields. Menus, both tested retry routes,
SPI and vertical UART checks also pass for this candidate. This evidence does
not replace the complete release suite or an unassisted campaign playthrough.

The interrupt SPI audit now follows GCC's shared stack prologue after checking
its fixed Z continuation and that the helper preserves Z. All helper and
continuation instructions remain subject to the SPI prohibition; other
indirect control flow still fails closed.

The final candidate also passes the bounded 64-step two-console loopback
transport check, including native combat state comparisons, independent local
setup before pairing, online visible cadence, session CANCEL and warm rejoin
(`menu-network-transport.json`). All 35 frozen campaign sprite-form/pixel
fixtures pass. These are focused regressions, not complete release checks.

All 47 release commands pass for this exact UZE, including all twelve
original-quota AVR clears, all 32 timing windows, four visible-cadence checks
and the complete 512-step two-peer campaign regression. The online test covers
all mission handoffs, ending/replay, both ambushes, cancellation/warm rejoin,
missing-input stalls and usable local setup after Game Over.

Room cancellation completes before video is blanked for the title load.
CANCEL pumps WaitVsync, whose flag is set by completed scanout; blanking first
would leave the close waiting indefinitely. The terminal-route regression
exposes that ordering error. Physical Hyperkin and SPI RX/CS qualification
remain pending. Quota-clear tests use explicit resource/absolute-aim fixtures.

## v0.9.4 release: mouse/Uzenet picture scheduling

Build 2026122703, SHA-256
`a1f4e127aeb266fdca735d5c795c693fe162d6e227c7dc68e4d200e57705e5b2`,
uses 61,130 flash bytes and 3,328 static SRAM bytes, retaining the 768-byte reserve.

The combined mouse/Uzenet test exposed three-field/one-field picture pairs
that an average 30 fps counter hid. Heavy simulation could run near the end
of a picture's composition/publication window. The scheduler now accepts and
acknowledges a confirmed second half immediately, but commits its heavy work
after publication and before building the next picture. Heavy work cannot
interrupt a picture's composition/publication window. The first half stays in the existing game buffer; the accepted second half stays in wolf_inputs;
the following reply stays in the UART protocol buffer until the commit.
Private high bits in edge-history bytes track building/pending phases and
never enter wire inputs. No source-game RAM or extra SRAM is used. Input order and the one-accepted-grant-per-field
guard remain intact; no input is fabricated.
Shared output handoff preserves dead-cursor suppression and 60 Hz audio.

A completed RUN reply with empty TX has no polling work until consumption.
Its fast path retains READY flow service and the retry-origin refresh performed
by the shared wrapper; other phases and faults use the full path. Local and
online rendering retain fast row-mapped sprite caching. Full tile/form addresses
plus a valid bit identify entries; every stage/retry/ambush atlas replacement
is preceded by complete tag invalidation. Bounded slot and port scaling uses
shifts/swaps instead of multiplication.

Native row selection keeps the same eight-sprite SAT limit, priority order
and complete-footprint coverage. Bounded byte indexing and insertion sorting
replace repeated wide address arithmetic. All 35 frozen sprite-form/pixel
fixtures pass; local and online timing checks exercise the same selector.
The row selector saves 158 flash bytes. A stable native initial Y sort
saves another 148 bytes and uses no additional SRAM. Its 780 linked cases
cover every count 0..64, ties, reversed order and random complete records.
The 64-record reverse case drops from 105,903 to 51,607 cycles, saving
54,296 cycles (1.90 ms) before row composition. The final program leaves
310 bytes below the bootloader boundary, 110 more than v0.9.3.

Controller polling saves 366 cycles per 32-bit packet. Linked checks require
48 port/profile/menu cases and minimum intervals of 652 AVR cycles latch-high
(22.77 us), 234 before the first clock (8.17 us), 236 between reads (8.24 us),
468 at the motion boundary (16.34 us), and eight clock setup cycles. Required
overlay clearing remains useful work during latch-high.

The original focused port/owner arrangements each pass 600 fields with
300 pictures, 600 confirmed inputs, 300 world updates, 600 audio frames,
zero late draws and exact two-field intervals. Local mouse masks 1/2/3 each
pass 1,800 active fields with 900 pictures and zero late draws. All three final
online port/owner arrangements pass the synchronized continuous measurements
described below. With both mice attached, each console presents 300 pictures
in 600 fields, accepts 600 confirmed inputs, advances 300 world updates and
publishes 600 audio frames, with zero late draws and every visible interval
exactly two fields. The subsequent continuous run covers 303 fields on each
console with zero late draws and 302/303 confirmed inputs, respectively. Startup/resource
refills are declared fixtures; no simulation memory writes occur in measured
windows. These are not unassisted playthroughs or hardware qualification.

The network harness completes post-step submission before pausing a console;
its former first-entry breakpoint could strand a peer before sending input.
Native state comparisons and campaign assertions remain unchanged.
Continuous measurements allow 60 live fields for the emulator host pacers to
settle after breakpoint-driven checks. CUzeBox retains up to 225 ms of
pacing debt across debugger pauses. No guest pause or simulation write
occurs at the measurement boundary. Zero late draws and error checks cover
the settling interval too; the subsequent 300-plus-field run retains the
same 95% confirmed-input throughput threshold. Both console diagnostics are
saved before assertions, preventing stale second-peer evidence on failure.
The two peers now receive resume, live counter-snapshot and pause requests
concurrently. Serial API replies had left one peer running against a paused
peer and produced unequal measurement windows. The final reports require
synchronized boundaries, retain actual CPU-cycle/frame diagnostics, and
keep the 95% throughput and zero-late gates unchanged. Independent cases
use isolated services and files and run sequentially to keep emulator CPU
load bounded; their aggregate is written in a fixed order by one parent.

The NES warning reference test now probes the executed $D2DC caller and
$94 logical counter as well as the later NMI cue consumer. The old test
assumed a fixed 16 video-field gap; one full-suite capture observed 16/17/18
fields as NES work stretched frames. The replacement verifies the caller's
ROM bytes, every consecutive logical update, exact 16-update requests and
one ordered cue publication per request. Actual video gaps and queue delays
remain in the report. AVR warning suppression and all strict two-field
picture gates are unchanged.

All 48 final-artifact release checks pass, with an identical clean source rebuild. Physical Hyperkin hardware and SPI
RX/CS electrical margins remain unqualified. Upstream was refreshed to
`689078df`. Its shared-client specialization guards retain enabled defaults;
the refreshed Operation Wolf vendor files produce the identical tested UZE
in a clean assets/source rebuild. The snapshot records their exact hashes and
refresh commit. Room/Identity server code is unchanged by this upstream refresh.
This release tests the central Room path, not optional ready-lobby/LAN services.
Upstream main was rechecked at `67a21468`; its changes are confined to
Primal Rage build 5. The shared client, Room and Identity sources are unchanged.


## v0.9.5 release: optional local APU and UART burst initialization

Build 2026123001, SHA-256 `102cbf0fcc38e68949d1e074d97cd14ee19e1eb782c9ff47a07f6f2c93542e8b`, program
61368 bytes, static SRAM 3328 bytes. The
full 56-command final-artifact release qualification passes, including all
19 enhanced combat windows, four enhanced visible-cadence cases, both local
scene/retry handoffs and the existing native/two-peer release workloads.
The source build is byte-identical. Prior v0.9.4 evidence above remains scoped
to that earlier binary.

Local play releases PA7, holds BREAK for 3 ms, allows at least 6 ms recovery,
then probes with a CRC-verified binary PING_OPEN. Its
full 27-byte capability response leaves at 9600 baud and is CRC-checked before
using the requested 3,579,545-bps link (U2X0=1, UBRR0=0). A polled, write-only
44-byte APU_CONFIG + SET_BAUD burst then restores 275,350 bps (U2X0=1, UBRR0=12).
Both transitions wait at least the ESP-12F's 15 ms maximum handoff. The linked
AVR startup trace must show a valid 27-byte reply, divider zero and 44 valid
transmitted bytes. There is no fast-rate response to drain during that burst.

Continuous PCM stays at two fixed 32-cycle scanline RX/TX slots. A continuous
3.58-Mbps stream cannot fit that receiver and is not claimed supported. PA7
is never driven high into the ESP; mode entry/exit retains open-drain behavior.
Uzenet entry ends optional APU operation before returning the reused 76-byte
network workspace and 128-byte RX ring to the transport. Warm entered sessions
are preserved when audio is already suspended. Uzenet always uses native DDS.

The same ordered NES cue frames are converted into APU registers in the
60 Hz callback using SRAM/ROM only. This avoids a foreground UART wait that
failed the 30 fps budget. Scanline audio has fixed HSYNC/EQ timings; the extra
full-equalization path is 123 cycles. Native timing remains 208/145/93 cycles.
No audio SPI reads were added to interrupts. Noise period index bits are kept
in the prepared frame; native mixing masks only the mode bit. Missing, late,
malformed or dropped replies select native synthesis without stopping play.

The initialized HUD page and sprite cache share disjoint parts of the zeroed
palette-alignment gap, with linked bounds assertions. Straight-line native
helpers and foreground short calls save flash; helpers preserve registers and
SREG and add only call/return cycles. Full reference, quota and timing checks
are required against this binary before publication. The generated audio file
offset includes the UZE header/padding; the playback check compares every
loaded audio byte in SPI RAM against the embedded source data.

The new emulator qualification covers actual AVR audio output, automatic
fallback, 19 enhanced combat windows (all missions solo/co-op, mice on either
port and both, both ambushes), four enhanced visible-cadence cases, scene
handoffs and retry. Resource refills and frozen pixel fixtures are explicit
test aids. No physical Hyperkin, UART electrical or SPI receive/CS hardware
qualification is claimed.

The post-online local-start fixture now waits for the actual intro/video-ready
boundary instead of assuming twelve fields covers optional module probing
and SD loading. The paired presentation observer keeps both consoles running
through confirmed-Start SD loads before resuming debugger state comparisons.
Pausing the faster console there had starved the other console after warm
rejoin; independent free-running warm rejoin and combat passed. State equality,
network throughput and exact picture-cadence gates are retained. Interrupted
release runs retain only completed cases for the identical ROM and emulator;
partial combined mouse/network cases must be rerun.

## v0.9.6 release: native enemy artwork and sensitivity setup

Build 2026123101, SHA-256 `36e7d98dd9e32b739acf482e5123b9a9fe90751d63bd37ac2cd3aae4134e09e0`,
program 61404 bytes, static SRAM 3328 bytes. All 57 release commands pass for
this exact artifact, and a clean source rebuild is byte-identical. The prior
v0.9.5 evidence above remains scoped to that earlier binary.

The native art importer retains original palettes and complete 4x8 footprints.
It matches the existing shared rifleman family, then imports explicitly masked
military art from 21 normal/flipped/special atlases. The Jungle close-range and
Airport aircraft CHR are handled separately. All 539 mirrored/fixed primitive
pairs pass, and all 450 protected civilian/shared instances remain byte-identical.
Only selected sprite bytes change. Wrong canvas dimensions and colors outside
the mission palette are rejected. Native artwork adds no program bytes or SRAM.
Backgrounds, HUD and presentation are not repainted by default art builds.

Setup uses SPEED 1-6 and a meter, with independent player profiles. Right mouse
and Select cycle setup sensitivity; Select cycles joypad sensitivity during
play. Held buttons must not repeat. The compact HUD uses S1-S6. The DAC fixture
now expects S2 and explicitly permits S only in the two sensitivity positions,
while retaining the removed enemy-counter check and full scanline pixel oracle.
The larger setup changes account for the 36-byte increase from v0.9.5.

The existing SPI schedule, complete composition spans, cache bounds, 60 Hz
input/cursor/audio publication and assembly no-work guard remain intact.
Qualification includes all mission and ambush workloads, native and enhanced
audio, either-port/both-port mouse polling, exact visible two-field intervals,
scene/retry transitions, assisted original-quota clears and two-console online
campaign/cancellation/rejoin. Resource refills, absolute input and frozen pixel
scenes remain declared fixtures, not unassisted gameplay claims. No additional
physical Hyperkin, UART electrical or SPI receive/CS margin qualification is
claimed. Deployment requires only the padded OPWOLF.UZE containing its complete
asset/data payload. Source packages exclude the supplied SMS/NES ROMs.

## v0.9.7 release: title and art/results corrections

Build 2026123102, SHA-256 `6c72a344a81287c77d6489d221809ae0b1a96ec7dff5338079d12fd7da38b304`,
program 61404 bytes, static SRAM 3328 bytes, single padded UZE 716800 bytes.
All 57 release commands pass for this exact artifact, and its clean source
rebuild is byte-identical. Earlier evidence above remains scoped to its ROM.

The 128x84 static title uses the supplied WOLF wordmark with native lettering
and quiet green panels. Mode text remains at y=34,48,62, retaining joypad cursor
and either-port mouse hit targets. Every emitted title DAC pixel (21376) and
all 167 scanlines pass. Its palette retains cursor white/yellow. It adds no
runtime code, SRAM, extra read, animation or timing work.

Jungle/Airport walking and hit primitives now use the normal CHR's left/right
slots; the previous adaptation swapped them. All twelve valid directional
poses form one connected body. Vehicles/aircraft and the camp guard retain
691 original reduced-detail piece instances byte-for-byte. Original flipped
CHR retains its own 2:1 sampling phase rather than being forced to mirror the
reduced normal art. All 450 protected civilian/shared instances remain intact.
The original simplified helicopter authoring function has been removed.

Tally and combat-statistics cards contain short headings, labels and numbers.
Only cards 25/31 change; timing, transitions, cues and the intro stream retain
their prior bytes. Nonzero counter fixtures verify 25 shots/13 hits => 52 and
4 grenades/3 hits => 75 at the original numeric columns. Original source score,
bonus and percentage arithmetic remains unchanged.

The existing SPI schedule, complete composition spans, cache bounds, 60 Hz
input/cursor/audio publication and assembly no-work guard remain intact.
Qualification covers all missions/ambushes, native/enhanced sound, both-port
mouse workloads, exact visible two-field pictures, scene/retry transitions,
assisted original-quota clears and two-console campaign/cancel/rejoin. The two
independent network workloads use separate emulator folders, services, ports
and reports; no test coverage was removed. Resource refills, absolute input
and frozen pixel scenes remain declared fixtures, not unassisted playthroughs.
Physical Hyperkin, UART electrical and SPI receive/CS margins remain unqualified.
Only OPWOLF.UZE is required on the runtime SD card. Source archives exclude the
supplied SMS/NES ROMs.

## Destructible scenery development build (unpublished)

The cartridge now has 32 authored glass and wooden-panel damage sites in
Communication Center, Village, Ammunition Dump, Concentration Camp and Airport.
Accepted gun and grenade events feed a shared cosmetic queue; ammunition, health,
actor collision, quotas and score retain their existing logic. Stationary ambush
scenes and Jungle use their original backgrounds.

Damage updates the persistent restoration image and the framebuffer being
composed. The other framebuffer is patched after publication; the displayed
buffer is never changed early. Normal composition then restores/redraws complete
sprite footprints. Five state bytes occupy the previously unused cache-alignment
tail, with linked bounds checked before the HUD. Retry and mission loading reset
both the queue and the in-progress buffer phase and reload intact scenery.

The atlas address is calculated using exact division of its tile-group index,
replacing a 192-byte lookup table. Foreground repeated-sequence pooling preserves
skip boundaries and permits nested ordinary ABI helpers; it excludes video/IRQ
code. The scheduler guard, 60 Hz audio publication and mouse timing code remain
in place. Runtime game code is assembly; `src/scenery.c` is a development reference.

The single padded UZE is 716,800 bytes, with 61,382 flash bytes and 3,328 static
SRAM bytes (768-byte stack reserve). A repeat build was byte-identical. SHA-256:
`a2cb8dd72744f30dd5f80ab0d0c0ae41b0c5f5632d8112fb02948bb908d3f019`.
Hash-matched evidence is retained in `build/scenery-preview/verification/`:

- 32 native damage pixel fixtures verify restoration data, framebuffer/wrap
  copies, unchanged combat RAM and no displayed-buffer writes before publication.
- Committed shots from either solo port and both co-op shooters, grenade requests
  and empty-ammo behavior pass; native geometry covers 1,024 boundary/wrap cases.
- All 3,072 atlas byte pairs pass the linked native cache/address path.
- All twelve mission/solo-co-op AVR comparisons pass, including the existing
  special-phase and prisoner fixtures. Twelve 600-field combat timing windows
  each produce 300 pictures without late draws, missed raster lines, lost inputs
  or audio underruns. These windows are not exhaustive late-wave qualification.
- With enhanced local audio, a P2 physical-mouse workload and queued scenery
  updates, all 299 observed picture intervals are exactly two fields; the queue
  drains and audio advances on all 600 fields.
- Actual retry routes restore pristine scenery and clear queue/phase state.
  Private two-console Uzenet checks verify matching damaged pixels from confirmed
  shots, matching simulation state, two-field visible cadence, missing-input
  stalls, pause/resume and retry/presentation behavior.
- The linked SPI timing audit passes its existing TX/RX/CS software-model bounds.

This development build has not been published. The expanded release runner now
requires 61 checks, including scenery, address/geometry and damage-cadence checks;
the complete release suite was not run for this build. Physical SPI/Hyperkin
qualification remains outside these emulator results.

## v0.9.8 release: persistent cosmetic scenery damage

Build 2026123103, SHA-256 `b00d567e7f8239bf037136aef009b70007ba3c762f2bd00101acc18a09a41224`,
program 61382 bytes, static SRAM 3328 bytes, single padded UZE 716800 bytes.
All 61 exact-artifact release commands pass and the clean source build is
byte-identical. The validated coprocessor emulator is SHA-256
`c442345117a050469fd2e9448ca25338e54b85ec978dd0834acd75fc72caee07`.
The runner records the emulator hash, invalidates mismatched timing caches,
saves reports atomically and isolates free-running peer-clock checks from
CPU-heavy jobs. Capability validation captures the full 27-byte reply before
the AVR baud switch and checks its CRC and UART fault flags; this also avoids
misclassifying a buffered CRC byte using the emulator module's later baud label. The earlier development results remain scoped to their hashes.

Thirty-two authored glass/wood regions in five missions respond to accepted
weapon events. Damage is shared locally and online and resets on Retry and
mission load. Actor collision, health, ammunition, score and quotas retain their
existing logic. Geometry keeps original world coordinates independently of
presentation; Jungle and stationary ambush backdrops retain their original art.

The restoration image and buffer under composition are updated first. The
companion buffer follows after publication. Native pixel fixtures check all
32 regions, unchanged combat state and no early writes to the displayed buffer.
Committed events cover either solo port, both co-op shooters, grenades and empty
ammunition. Geometry covers 1024 boundary/wrap cases; native atlas address/cache
coverage checks all 3072 byte pairs against the former lookup-table formula.
Five state bytes use the verified alignment gap without increasing static SRAM.

The suite includes all missions, ambush variants, native/enhanced audio, either
mouse port, two mice, exact visible two-field intervals and queued-damage
composition. Both actual Uzenet consoles produce matching damaged pixels from
confirmed inputs and retain campaign, pause, retry, cancellation and rejoin
behavior. Assisted quota clears, refills, absolute inputs and frozen pixel
fixtures are explicitly identified tests, not unassisted playthroughs. Complete
sprite footprints, the assembly no-work guard, 60 Hz aiming/cursors/audio and
SPI-free interrupt audio remain intact. Physical mouse/UART/SPI margins remain
unqualified. Runtime distribution requires only the single embedded-data UZE;
source packages exclude the supplied SMS/NES ROMs.

## v0.9.9 candidate validation (not published)

Build 2027010101, UZE SHA-256
`b4517a05de7b84e34097e144bd8b919e12720f6314adae4d2cc72a9e101f50f4`.
Program 61390 bytes, static SRAM 3328 bytes. The supplies screen now uses
independent player/CLIPS/GRENADES tables, with P2 at right only in co-op.
Supplies text clears the outer eight logical pixels on either side; other
screens have not been qualified for the same margin. Solo P2 labeling,
independent quantities and advancement into combat pass native AVR checks.

The complete 62-command suite ran. Sixty-one commands pass; the combined
mouse/Uzenet command remains failed, so the official v0.9.8 release is retained.
Several online attempts recorded isolated late pictures (paired one/three-field
intervals despite a 30-fps average), and some free-running windows missed the
95% confirmed-input throughput requirement. No assertion was relaxed and the
candidate has not been staged or deployed as a passing release.

The audio-transition fixture now matches the observed show_card call rather
than every possible call site, avoiding ambiguity from byte-swapped return
addresses. Its native and enhanced checks pass. The free-running mouse test
now takes final counters before pausing either peer and sends controller
updates without periodic debugger reads during a six-second steady interval.
The original minimum 300 emulated fields, zero-late, audio and 95% throughput
gates remain. Measurements using the old boundary are invalidated in cache.
The latest single-mouse cases pass with this method. The latest two-mouse
field-by-field window shows 300 pictures/600 fields with no late draws, but
its free-running consoles show 294/322 and 289/312 confirmed inputs per field
window respectively, below the gate. All six available host CPUs were busy;
host contention may contribute, but the underlying timing issue is unresolved.
Compacted frontend comparison shows only supplies-card instruction changes,
without changed combat/scheduler instruction sequences. Physical hardware
and unassisted campaign play remain unqualified.

## v0.9.9 timing investigation: build 2027010103 (not deployed)

Candidate UZE SHA-256
`8b76b695f8d4c98c780335079f3814bd04ee57dba0f2fe1c390b45f39deeffe1`.
The scanout-return experiment in build 2027010102 was superseded before
publication. Build 2027010103 instead checks receive space in each scanline
UART service. Entered endpoints use one RX/TX slot and can only be paused by
the ISR; foreground um_flow remains responsible for resumption. Unarmed
legacy and enhanced-coprocessor paths retain their two-slot services.
The native service is balanced at 72 cycles. Mixer budgets and bitmap/HUD
waits compensate the added cycles. A private score-rendering helper removes
duplicated presentation code to fit 61432 program bytes; static SRAM remains
3328 bytes. Runtime packaging is one padded 716800-byte UZE.

Focused linked fixtures passed 2048 receive-space cases, 512 queued-second-byte
cases, 144 vertical UART cases, native mixer sync timing and the SPI audit.
The focused two-mouse Uzenet run completed 600 consecutive fields on each
console: 300 visible pictures, exclusively two-field intervals, 600 confirmed
inputs and audio frames, and zero late draws. Its separate free-running
throughput gate failed: console deltas were 388 fields / 317 confirmed inputs
and 418 fields / 313 confirmed inputs (49.02 and 44.93 inputs per nominal
60-Hz second). Both retained zero late draws and one audio update per field.
The six allowed host CPUs were heavily contended; emulators were pinned to
separate CPUs 0 and 1. These observations do not establish whether the
throughput shortfall is a game regression or host/network scheduling effect.
The required 95-percent throughput gate remains in place. The failed log is
`build/v099-release/line-flow-pinned-two-mouse.log`; it is not a passing
release qualification. Official publication remains held pending the full
exact-build suite and resolution of any failed gates. Instruction fixtures
and synthetic controller packets are not physical-hardware qualification.

The first build-2027010103 full-suite ambush command stopped at a resource
assertion after returning to the normal mission in co-op. The fixture used
RUN_FRAMES, which can stop in an IRQ while P2 temporarily owns the primary
weapon workspace. The diagnostic read primary rounds/clips/grenades as
7/6/1 and secondary as 18/3/2; after the native WolfGameSample returned, they
were the expected 18/3/2 and 7/6/1. No game bytes were changed for this
correction. The check now observes resources after a completed sample,
retains the exact original quantity assertions, and records the pre-boundary
snapshot. The complete ambush check is rerun; the original failed command is
retained in release-suite history. Diagnostic log:
`build/v099-flow-release/ambush-boundary-diagnostic.log`.

The completed build-2027010103 release suite has 62/63 passing commands after
the stable-boundary ambush rerun. Its remaining combined mouse/Uzenet failure
is a real visible deadline miss in case 1 (mouse masks 2/1, local ports 1/0),
console 0: 600 fields, 600 confirmed inputs, 300 world updates and pictures,
600 audio frames, but two late draws. Visible intervals were 297 two-field,
one three-field and one one-field interval. The gap occurred around fields
1733, 1736, 1738 and 1739. The full suite does not pass on an average of 30.

Case 0 passed with free-running field/input deltas 367/367 and 366/366.
Case 2 (both mouse ports on both consoles) passed with 366/366 on each peer.
All four free-running peers recorded zero late draws. Case 1 stopped at its
strict visible-interval assertion, before the free-running phase. The
baseline reports are preserved in
`build/v099-flow-release/baseline-103-reports/`; the full-suite failure remains
in `build/release-checks/2027010103/checks.json`. A longer case-1 diagnostic
window captures the first missed publication's foreground PC and stack.
These results do not satisfy the release gates. GitHub main, the catalog,
download and web emulator have not been updated; the public release remains
build 2026123103.

## Build 2027010104 poll optimization: pre-release measurements

UZE SHA-256 `fe4331e88634ab5add3ccf05c474031cab3476ee9809e343764a4040bb74f14a`.
Program 61428 bytes, static SRAM 3328 bytes, padded UZE 716800 bytes. The entire
embedded asset payload is byte-identical to build 2027010103. The per-line
72-cycle UART service, video waits, sprite footprints and scheduler no-work
assembly guard remain intact.

WolfNetPoll now takes its foreground fast path in established WAIT only when
there is no RX data, no producer length, no UART fault and the original
250 ms retry deadline is not due. It still calls the shared READY service.
RUN retains its existing retry-origin refresh. New RX, producer work, faults,
cold/failed states and due retries enter the original full path. No SPI or
static storage was added. Its C behavior reference and import hash were
updated alongside the direct assembly implementation.

Linked-instruction measurements, without interrupts or physical hardware,
show complete established empty-wait paths falling from 324 to 44 cycles
outside the atomic READY window, and from 422 to 93 inside it. The initial
250/348-cycle baseline fixture left link-entry flags unset; the established
measurement sets connection.entry to 3 (encoded flags 6). Both are archived. The new 768-case guard
fixture includes 249/250 ms boundaries, 16-bit wrap, RX/TX work, faults,
non-playing states, RUN refresh and callee/zero-register preservation. The
existing 2048 per-line flow cases and 512 queued-second-byte cases still pass.
These instruction fixtures establish a reduced polling cost, not a new FPS
qualification. The complete release suite is running against this new hash.

Private HUD map registers remove 21 repeated map-pointer copies; a shared
foreground poll wrapper removes another duplicate sequence. These cold HUD
changes preserve the text and BCD semantics and pay for the new guard while
reducing total flash by four bytes. Local enhanced play bypasses the changed
network-only wrapper branch. The P2-only online check now repeats its full
live window later in combat, with a declared initial resource refill before
each window, unchanged quotas, no simulation writes during either window,
and the same zero-late/exact-two-field/95-percent throughput requirements.
Neither the earlier 1200-field non-reproduction nor these cost fixtures clear
the failed build-2027010103 release gate. That failure remains archived.

## Build 2027010105: preserve independent pending timeout

Build 2027010104 was superseded before qualification; its partial suite is
explicitly marked interrupted, with eleven completed commands retained.
Review found its guard could defer a five-second pending-request timeout
following a recent retry. A linked fixture with request age 5000 ms and
retry age 10 ms left it in PLAY instead of entering error 7.

Build 2027010105 uses the original request timestamp for the fast-path window.
After the first retry becomes due it conservatively keeps the original full
path, including the independent pending timeout. Eight complete native cases
now assert error 7 at request age 5000/5001 ms despite a retry only 10 ms ago,
including 16-bit wraparound. All 768 guard-selection fixtures still pass.
Established empty paths remain 44/93 cycles compared with the corrected
324/422-cycle baseline. Program size remains 61428 bytes, SRAM 3328 bytes,
and per-line UART service remains 72 cycles. Both original timing policies
are retained without new state. New UZE SHA-256:
`9b2d35408f50026c0d69fad5834ff8fd651319f5d4aad6a359ccb122e3bf7235`.
The complete 63-command suite, including two P2-only live windows, is rerun
against this immutable artifact. Publication remains held until it passes.

## Build 2027010105 local throughput limit and isolated qualification

The local full suite completed with 62/63 commands passing. All three
600-field controller configurations recorded zero late draws and exclusively
two-field pictures, including the previously failing P2-only configuration.
The remaining command failed its free-running throughput gate under severe
host contention: the first pair advanced 334/341 fields and 297 confirmed
inputs each over 14.31 wall seconds, with host load averages over 40 on six
available CPUs. The first peer advanced only 23.33 guest fields per wall
second. READY stayed asserted, UART faults stayed zero and its RX/TX queues
were empty in the post-pause diagnostic. This is not a passing throughput
qualification. Original reports and helper sources remain in
`build/v099-flow-release/local-105-reports/` and `local-105-harness/`.

The same UZE and pinned emulator are therefore checked on the existing idle
maintenance host using unprivileged, low-priority, bounded processes and
private loopback services. Production database, audit, filesystem and service
paths are excluded from the test environment. The bundle includes no original
SMS/NES ROM. Network checks now share the unchanged ctypes state layout and a
lightweight fixture-write helper instead of importing ROM-reference tools.
The shared type sizes, offsets and aliases were verified; the runtime UZE is
unchanged. Host limits, source/file checksums and original reports accompany
any imported qualification. Importing checks artifact identities, and staging
independently rechecks every cadence/throughput gate, including both P2-only
windows. The failed local command stays in release-suite history.

The isolated network qualification passed all three configurations, including
two consecutive P2-only windows. Across four workload windows on each console,
every 600-field window produced 300 pictures, 299 measured two-field gaps and
zero late draws. Free-running field/input deltas were 367/367 and 366/367;
366/367 and 366/366; the repeated P2 window 368/368 and 366/366; and both-mouse
358/354 and 360/354. All retained zero late draws and met the unchanged
95-percent throughput requirement. Audio continued once per field without
UART, raster or controller faults. The remote job returned success, and all
file, model, UZE and pinned-emulator identities were verified on import.

The release runner reused these qualified identical-artifact cases and now
records all 63 commands passed, retaining the failed local throughput run in
history. `network-qualification-provenance.json` contains the bounded host
context, bundle/source identities and original report hashes. The idle-host
source bundle contains no original SMS/NES ROM or production credentials.
This is private loopback emulation, not physical Hyperkin/SPI qualification or
a claim that arbitrary internet links never stall confirmed game inputs.
A clean source rebuild and staged-file review remain required before release.

## v0.9.9 release build 2027010105: per-scanline UART backpressure

UZE SHA-256 `9b2d35408f50026c0d69fad5834ff8fd651319f5d4aad6a359ccb122e3bf7235`. Program 61428 bytes, static SRAM 3328 bytes,
single padded UZE 716800 bytes. All 63 exact-artifact release commands pass;
staging also requires a byte-identical source rebuild. Earlier candidate
attempts above retain their own hashes, failures and measurement scope.

Entered endpoints now check receive space after each scanline UART slot and
pause PA7 before the software ring fills. The reserve includes negotiated ESP
tail bytes and hardware FIFO headroom. ISR code can only pause; foreground
um_flow controls resumption, preserving intentional startup and baud holds.
Entered network mode services one RX/TX slot per line: at 115200 baud a byte
needs 2480 CPU cycles, longer than the 1820-cycle line. Unarmed legacy mode
and enhanced PCM retain their two-slot services. All native paths take 72
cycles and restore r1. Mixer budgets and scanout waits compensate the six
added cycles, retaining sync edges, pixel positions and scanline length.

The linked service fixture checks 2048 armed/held/ring/reserve/RX/TX cases and
512 queued-second-byte cases, including full rings and wraparound. It checks
15- and 57-byte reserves, exact cycles, pause-only behavior and untouched sync
pins. Linked audio and video checks separately cover sync timing. The SPI
call-graph audit traverses WolfFinish and existing IRQ callbacks; no SPI was
added there. Score rendering shares a private presentation-only BCD helper
to recover flash. Combat code, full sprite footprints, static SRAM and the
scheduler no-work guard remain unchanged by that deduplication.

Empty established waits use a foreground fast path while RX is empty and
no producer work, UART fault or due retry requires the full path. Its 768
linked fixtures cover cold/failed states, RX/TX work, faults, the 249/250 ms
boundary and 16-bit timer wrap. Eight complete native cases also verify
the independent five-second pending timeout after a recent retry. The fast
path uses the original request timestamp; retried requests use the full path.
Empty-path costs fell from 324/422 cycles
to 44/93 for the tested timer windows. Private HUD map registers and a shared
poll wrapper recover flash without changing combat or adding static SRAM.
The P2-only mouse case repeats its complete live window later in combat,
including a new declared initial resource refill and unchanged strict gates.

The supplies screen retains independent player/CLIPS/GRENADES tables, a P2
table at right only in co-op, and eight logical pixels of edge clearance.
Other screens have not been qualified for the same safe margin. Local
native/enhanced audio, all missions, ambush variants, either-port/two-mouse
polling and exact visible two-field intervals are checked. Uzenet mouse
measurements retain zero-late and 95% throughput thresholds, with live end
snapshots before pausing, no per-field debugger reads, at least 300 observed
fields and a 30-second host timeout. Emulator CPU affinity is recorded.
Controlled inputs, refills, completed-stage and pixel fixtures are not
unassisted playthroughs. Physical Hyperkin, UART and SPI electrical margins
remain unqualified. Runtime distribution requires only OPWOLF.UZE.
