# SPI-backed item storage and queued rendering158

Goal ACTIVE. Prior157 and current158 continuations PROGRESS. Native gameplay
candidate154 remains immutable; these adapters are not wired into gameplay.
No full-game, native SlimeKey pickup, graphics/frame timing or hardware claim.

New field_item_store_abi.h/field_item_store.h provide native SPI reads/writes,
six native-index bindings, full source-room IDs, source status occupancy,
per-slot render jobs, opaque loader metadata and256 room-clear-history bytes.
Caller supplies explicit IO/base/limit. There is NO automatic global memory
reservation or loader/file-policy initialization. Static assertions verify
33-byte entity and raw pickup-owner callback offsets (X0,Y1,type9,status10).
Render jobs are SIX bytes: cachedX, renderedY, type, variant, kind, flags.
They preserve every byte, including flash flags, rather than packing away
unproven variants or losing an unload-frame request.

Layout relative to caller base, total912 bytes:
0..527 sixteen33B entities;528..543 source rooms;544..639 sixteen6B jobs;
640..645 six native bindings;646..655 ten loader-owned bytes;
656..911 source256-room load-order clear history.
At prospective bank1:5C20 this ends5FB0, leaving80B below6000. This is only
a candidate placement. The complete all-owner writer/transition/file-policy
audit is still required before installing it. Legacy six-byte FAT indexes
overwrite part of the prospective entity region; fresh room loading and
retained-item transport must respect actual owner boundaries. History would
start5EB0, but this does not itself prove all old programs preserve it.

New field_item_frame.h reads and writes ONE33B entity at a time, schedules
15..0, loads its actual source room, applies the verified transition/timer/
active/fall code and commits clear-history effects. Non-item/after callbacks
are mandatory. Existing array scheduler and SPI scheduler share extracted
drop_frame_gate.h for boss/busy/pass-out ordering. The caller must provide
107B of idle tile-cache scratch (entity33+context74); no new permanent SRAM
array is allocated and these structs must not simply be added to game stack.
Queue writes preserve the source cached pose before physics and can survive
the same update disabling stored status. Drawing/compositing and native
non-item adapters are still required.

Original unmodified ROM comparisons with mock SPI IO:
-1280 whole398D multi-item cohort frames,15717 active updates: all16 entity
 records, modeled globals,256-byte clear history and storage guards exact.
-Another1280 whole398D frames with both view modes and flash countdowns:
4526 six-byte jobs match read-only observations inside the ORIGINAL single/
pair renderers, after their actual clipping/side-Y adjustment.62 jobs occur
after stored status becomes disabled;2511 differ from the final physics pose.
No original instructions/calls are skipped or replaced. These observations
verify requests, not native item pixels/PPU ordering or non-item handlers.
First host compile failed because owner offsetof used a type not yet declared;
raw ABI constants plus compile-time checks fix it. Failed log retained.

Actual AVR emulator storage test (isolated diagnostic ROM):
-Frozen19-file harness before first native execution,846B code, production
chain-plain154/spiram.o byte-exact SHA
d8511aa528384b505a3387b9e33968c1840e74209d9bbe380fa81d8a9ae63685.
-One padded61952B STORE158.UZE SHA
74ab846a2d68837e0e6172446b176a7c66f7ef3f6ec557862f3774adc1a66fff,
no runtime data files. This is a DIAGNOSTIC, never a gameplay candidate.
Host fixture SRAM writes occur only in this test ROM. No gameplay writes.
-269 corrected source scene records, all16 physical slots, actual native
bulk construction/read/write, occupancy search, job writes and history/header/
mapping roundtrip pass. Source fixture bytes intact; ABI R1 zero and SP exact.
Every912-byte result compared; full128KiB RAM snapshot before/after exact.
An emulator outside-write guard covers the full SPIRAM region on every case;
positive control observed a real SPI write at89120, then the control watch
was removed while the outside guard stayed armed. No outside writes.
-First checker verified at least33 complete128KiB comparisons throughR20.
It was deliberately interrupted while confirmed live to replace512 debug
reads/case with the range guard and exact block readback. Not a timeout,
native failure, or ROM rebuild. Original log/intentional-stop record retained.
Fast checker uses the SAME frozen ROM;269-case final report passes.
No kernel video/audio/interrupts, game timing or physical hardware is covered
by this isolated test; it specifically verifies the production SPI adapter.

Complete isolated top-down item/transition/pool/dig plus SPI frame object:
3904B text,0B static data; frame compiler stack18B (not aggregate peak).
External terrain/non-item/effect/render callbacks, driver/link/interrupt
costs are excluded. Existing154 minimum free1908B cannot fit it unchanged.

Compile-only additional C6 room-owner prototype: source metadata confirms
NO placed legacy native actors, source key in physical slot0. It retains
hero/menu/dig/rock/Bow/SD/audio but omits C6's empty legacy actor drawing/update
loops so the new generic item system can own its real key and random drops.
Other rooms/actors stay in their existing owners; no routing/package was
changed. Base55506B flash,3755B static SRAM, plus3904B isolated backend leaves
2030B BEFORE missing callbacks/loader/art/palette/render/facts. This is a
budget bound, not a linked fit/playability proof. Probe files are isolated
under default/drops158/c6-owner-budget; no production functions removed.

Next: finish the proposed C6 internal room owner (new program inside the
same UZE, no per-item/menu SPM), full source constructor/follower/held-rock
occupancy and release/transport adapters, original physics/fine/conveyor
data, item/fall art and per-room palette binding, cached-job compositing,
SlimeKey A2 dialog and selected-file fact commits, then real controller dig/
contact/104-hold/grant/revisit progression and KeyCavern/rest of game. Audit
all writers before global placement; a new room owner must not hide omitted
actors or substitute a small demo for the whole-game goal. Current154 single
padded22082048B dependency UZE still has28programs81assets108entries and2692
targeted native preparations. New-game-to-ending/durable saves and physical
SD/SPM/endurance/reset/powerloss/audio/video/controllers remain unfinished.
