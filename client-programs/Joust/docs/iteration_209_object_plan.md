# Direct object rendering and 54 RAM tiles, local build 80

The expanded 38 x 4-byte source-cell array is gone from the production build.
`sprites` now aliases the last 152 bytes of RAM tile pixels as transient
lobby/score/name workspace; it has no separate SRAM allocation. The renderer
keeps an eight-byte object admission mask, a five-byte preview pose, four
control/stat bytes and a single four-byte emitted cell: 21 new permanent bytes
replace 152. Fixed SRAM, including alignment, falls from 2,234 to 2,103 bytes.
Normal automatic make selects **54 RAM tiles** (previously 50) and leaves 265
bytes for stack (previously 262), with 240 required.

`tools/native_object_plan.h` plans complete objects during the retained-image
logic field, then revisits gameplay state and regenerates only admitted objects
in the following blit field. There is no expanded source-cell cache. Bird body,
rider and invincible feet share one admission bit. Keys distinguish birds,
pterries, eggs, egg riders, explosions, particles, troll, points, sparkles and
flames. The old 38-cell ceiling is replaced by resource/time admission with a
byte counter capped below its failure sentinel. Gameplay object update order
and shared Room snapshot layout (1,165 gameplay bytes) are unchanged.

Both player slots are visited first without the decorative sprite-room early
exit. Player keys 0 and 1 are reserved ahead of the optional-object time cutoff;
the hard tile-pool limit still applies. Protected spawn asserts that both are
admitted through every tested alignment/palette phase, with actual scanout
deadlines checked. Occupied enemy slots 2..9 rotate their starting position every rendered
image, instead of every four images. Eggs/pterries precede riderless birds and
decorative effects; troll, points, explosions, particles and fire remain after
occupied birds. This gives every enemy a turn at the front of its queue each
eight images; it is not a hard visibility guarantee when even that bird cannot
fit after players/background.

The assembly cell generator streams coverage into admission during planning
and into `JoustBlitCommand` during replay. `tools/native_draw_plan_avr.S`
provides exact object-key lookup and a zero-stack replay gate that tail-calls
the existing compound builder. Kernel acquisition uses the current live pool
limit. Normal, tinted and flame-underlay pixel mixers remain assembly. The
legacy list/dispatcher paths remain available for earlier standalone oracles.
Scene traversal and object-plan orchestration still contain C.

For atomic rejection, occupancy marking records only newly touched destination
cells into a bounded 12-cell delta on the ordinary stack. The existing admitted-
bird diagnostic word temporarily lends its address as the delta pointer, then
is published as the accepted bird mask. Rejection clears only those new bits
and restores cost; accepted occupancy is not rebuilt by traversing every old
object. If the delta is full, an unrecorded bit is never written. Independent
full-rectangle analysis of 196,608 canonical bird poses (all x/y bytes and
three legal directions) finds at most 11 cells including feet/rider, viewport
clipping, wrapping and the score band. Prediction applies only to normal
state, with no spawn feet; its matching bird/rider pose has the same bound.
Other image rectangles are at most 16x16. The extra delta entry is defensive.

A valid plan must see the same world at replay. Foreground networking pumping
is deferred between completed planning and composition, while UART and audio
interrupts continue. The saved prediction pose is reused. Normal 60 Hz input/
NMI service only changes input/timers/audio, not the planned world geometry.
Join transfers admit no world objects while their snapshot is in flight.
The named paused/waiting/score UI, lobby and transfer reserve the final five
RAM tile slots; normal gameplay can allocate all 54. Before lending that tail,
`JoustBorrowWorkspace` detaches any retained VRAM references to those slots.
The existing title occupies the first 48 tiles; its UI workspace fits outside
that image in the default 54-tile profile. No permanent network buffer replaces
the removed command list, and shared firmware is unchanged.

The resource trade-off is explicit: flash grows 668 bytes to 61,176, leaving
264 application bytes. Across the original eight scenes, worst complete
preparation changes from 89,585 to 89,773 cycles; worst compositor grows from
70,477 to 109,435 cycles. Regenerating pieces costs CPU, so additional RAM does
not remove time-budget flicker in heavy scenes. There is no extra setup tick
amortized across later updates. All fifteen scenarios pass 6,020 fields with
zero source/DAC pixel mismatches, sync errors, deadline overruns, cadence misses,
retained-image failures or exact tile-admission mismatches. The headless harness
captures each streamed cell into host memory for independent source-pixel
reconstruction; there is no hidden AVR command array. Peak suite stack use is
213 bytes, leaving a 52-byte untouched guard. Video remains 60 Hz and game/
composition cadence remains 30 Hz. Physical hardware has not been tested.

Verification includes 16,384 AVR admission transactions against independent
occupancy accounting, empty/failing candidates, all quadrant masks, reuse,
byte wrapping, capacity/time boundaries, safe delta exhaustion and exact
bitmap/plan/counter recovery. Two workspace tests verify detachment before
writing without changing borrowed pixels or guards. Key lookup covers all
65,536 type/slot byte pairs; 131,072 replay-gate cases verify the exact selected
bit, ignored images, original arguments and r1. Live allocation passes 17,920
cases at 54 slots, including slot 53/exhaustion, plus 17,920 at the reserved
49-slot limit, with the real copy loop and publication order.

Controller GPIO passes 150 patterns at 338 cycles. The real paired ROM passes
123 matching states over 163 steps per peer, late join at frame 40 with host
progress preserved, both-seat BACK/QUIT and re-entry, solo wave-one restart,
name caches, isolated prediction and authenticated score submission. Mixed SPI
sample/synth audio has zero UART errors, at most two cycles line deviation and
an intact 48-byte watched guard. Deferring the pump makes this join take 88
fields versus the previous test's 57; the shared state remains synchronized.

The SD test passes five-entry ranking, initials, both-seat re-entry, separate
four-difficulty tables, all-button dismissal and persistence over real reset.
It leaves EEPROM, audio/program bytes and neighboring sectors unchanged. The
test now uses the packed RAM layout and rearms its live-game watchpoints after
reset: the resident bootloader legitimately clears SRAM during startup, which
previously caused a false stack alarm. The guard stays active across all actual
gameplay and SD score operations. All runtime evidence binds to the same final
full ROM. The 187,904-byte ROM retains the unchanged appended sample pack and
four score sectors. No deployment was performed; public remains build 59.

Evidence: `default/native/iteration209-verification.json` and
`default/native/iteration209-build80`.
