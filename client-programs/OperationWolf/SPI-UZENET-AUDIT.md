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
