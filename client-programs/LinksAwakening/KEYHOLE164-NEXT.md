Source164: native transient storage and candidate shake scanout
============================================================

Goal ACTIVE: finish the entire game in ONE padded dependency `.UZE`.
Previous goal turn: progress through safe historical duplicate consolidation,
recovering656.8MiB allocated space while preserving every release/evidence
path and byte. This turn advances the Key Cavern gate's actual AVR storage
and the previously unresolved shake emitter. No subagents.

Verified game remains frozen native158, unchanged
------------------------------------------------

`default/chain-bundle158/LINKAWAK.UZE`:22263906bytes,
SHA256 `b413caf747f029f4938625d287c101d068778b9678dc0a76b64a6fcbbb690b69`.
29programs/83assets/111entries; deployment requires only that `.UZE`.
All2169 frozen files and82 current compiler dependency files rehashed exact
after this work (`default/keyhole164/native158-preserved.json`). Do not
rebuild158. Its earlier5125 targeted gameplay preparations remain the
latest actual controller/active-video progression evidence. This turn does
not add Key Cavern gameplay to that package or promote a public release.

Native SPI adapter
------------------

`slime_keyhole_store.h` implements the separate16-slot transient pool using
65SPI bytes:16types,16timers,16Xs,16Ys, replacement cursor. It preserves the
highest-free allocation and full-pool round-robin overwrite; never consumes
the Slime Key or borrows physical item slots. No extra static SRAM.
Caller-supplied bounds/IO and source-constructed inputs are mandatory.
Candidate placement1:5FB0..5FF0 follows the912-byte physical item store
1:5C20..5FAF, ending before the text font at1:6000. This isolated reservation
is NOT a completed all-owner/global-writer/transition/file-state audit.

`slime_keyhole_rumble_ai.h` now distinguishes stored countdown from the
shared source scratch byte. The original scheduler still invokes cached09
after clearing the type on expiry or transition. A zero countdown retains
the old scratch value; BG commands overwrite it with the top tile. The door
event checks the stored countdown again, so stale scratch8 does not by
itself unlock the door. The existing constructed223-update sequence is
unchanged. Other transient types are explicitly left for their handlers.

`tools/test_keyhole164_store.py` PASS:
-352 original trigger cases, all256 leaf values, all16 free/full choices.
-5176 original rumble updates:3568 complete-animation updates across all16
 slots plus1608 zero-countdown/transition/boundary cases.
-86 BG command packets exact;96 unrelated slot checks preserve the pool.
-Full64KiB host SPI image checked on every case.
-Lowest-free allocation and skipped cached removal-handler negative
 controls are both rejected.
-Isolated AVR adapter592text bytes,0static SRAM; excludes SPI driver,
 renderer, assets, file status, collision/entrance hooks and final link.

`tools/build_keyhole164_harness.py` froze the actual headers, diagnostic
source/binaries, tools and existing production154 `spiram.o` BEFORE running.
`default/keyhole164/native-harness/KEY164.UZE` is a diagnostic, NOT a playable
game package:61952bytes, SHA256
`02d8a380de037e8b897e25a12bd4f9de409b9174ea8e59bd9e3f470a2012c808`.
NEVER rebuild or modify this frozen harness; use a fresh version/directory
for changes.1160 total linked program bytes;94static SRAM are explicit test
fixture93 plus detected RAM size1, not production adapter overhead.

`tools/check_keyhole164_native_store.py` PASS5624 actual AVR cases, same
352+5176+96 comparisons as the original source. Production SPI driver SHA
`d8511aa528384b505a3387b9e33968c1840e74209d9bbe380fa81d8a9ae63685`.
Every case reads the actual65SPI bytes, checks a full128KiB outside-write
guard and restored SP/R1. A positive watch fires at1:5FB0. Full128KiB
before/after readback exact; loaded FLASH and every frozen file exact.
Fixture SRAM writes exist ONLY in the diagnostic, never gameplay. No
video/audio/interrupt deadline, whole-game fit or hardware claim.
Result: `default/keyhole164/native-check1/results.json`; own job2345 terminal0.

Shake emitter prototype
-----------------------

`tools/keyhole164_shift_emitter.S` implements source SCX+1 and-2 streaming
paths with all8 per-cell palette pages. It does NOT assume the whole room,
hero and carried object fit in one16-color page. A low-nibble-first stream
lets each8-pixel cell load the following palette during the three-cycle
gap. Two-cell loops decrement their count in an earlier idle gap and use
CPSE/RJMP in the final gap for equal three-cycle branch paths, avoiding AVR
short-branch range limits. Edge DACs are explicit caller inputs.

`tools/test_keyhole164_shift_emitter.py` executes linked instructions with
cycle-timed SPI: PASS512line cases/81920DAC pixels, all8palette pages,
exact9CPUcycles between every pixel including blanking. Both active emitters
together use1040AVR text bytes. Prototype SRAM148 represents the isolated
test palette128 and attributes20, already existing in the game; this is not
a complete new private renderer allocation. Result under
`default/keyhole164/shift-emitter/results.json`.

An initial host observation failed because objdump omitted runs of zero-byte
NOPs; `avr-objdump -d -z` corrects disassembly coverage. It was not a game
runtime failure. The prototype is UNINSTALLED: no full HSYNC/porch/HUD,
ISR register-save test, whole Plain flash link or actual entry-dependent
offscreen edge proof. Preserve current shared/local video code; a new private
normal/unpacked Field video fork for Plain159 can integrate the emitters.
Do NOT copy the packed-attribute genie renderer for Field.

Joined source audio timing
-------------------------

`tools/probe_keyhole164_audio_timeline.py` calls the original B5 trigger,
then original world recurrent audio14:4ABC BEFORE transient02:5567 each
update, matching world-handler order00:0F22. PASS304world audio calls and
223transient calls. Trigger00:27F2 invokes1F:4003/7B5C and immediately resets
active music when hContinueMusicAfterWarp=0; it is not merely a fade timer.
It also clears active SFX/channel state. Future native hook must preserve
the conditional skip for hContinueMusicAfterWarp.

Zero-based update events: unlock noise4at0; open noise42at62; countdown10
sets music delay80at212; jingle35at214; rumble ends222; default music5 is
requested292. At rumble end the global music countdown is still70. The
staged original open effect is192updates long and the jingle78; jingle214+78
ends exactly at resume292. Keep native audio/global delay running after the
rumble completes; do not prematurely cut sound or restart music at223.
This is offline source scheduling, not native sample playback proof.

Next actual implementation
--------------------------

1. Integrate the1040-byte active emitters into a NEW private Plain159 normal
   video renderer. Qualify source edge pixels for real incoming room/scroll
   history; fullviewport source shake includes sprites but HUD stays fixed.
   Preserve1820-cycle HSYNC, first active offset298, all144lines, scroll and
   banner behavior, and existing IRQ register saves. No CPU framebuffer-copy
   shortcut: full shifting exceeds the normal preparation budget.
2. Install the separate transient store after auditing SPI writers and room/
   owner/file lifecycle. Bind trigger to actual B5 C0 collision/source UP2
   (native direction1), full223 busy/input gate, source global audio reset/
   countdown, patches and C2->E3 object+backup at8, per-file B5status and
   correct opened-room reentry. Do not invent leaf consumption or bush
   cache semantics for BackupObjectInRAM2.
3. Append existing staged1313-byte KEYHOLE.DAT as dependency entry112 inside
   fresh159 ONE padded `.UZE`; never require loose runtime files. Existing
  111offsets can remain intact; extended index capacity192, not128.
4. Freeze fresh159 before gameplay; use actual earned native158 Slime Key
   slot6 and normal travel/physical SPM into new Plain, rather than patching
   game position/key/state. Verify full scanout, sound tail/music resume,
   input lock, patches/collision, open reentry, file separation and entrance.
5. Implement Key Cavern and remaining game; generic physical/transient
   shared lifecycles, saves/new-file/EEPROM/power cycle, newgame-to-ending
   progression, all remaining owners and physical hardware remain pending.

No entire-game, complete-dungeon, native159 or hardware completion claim.
