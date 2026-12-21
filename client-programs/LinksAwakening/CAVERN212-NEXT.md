# Cavern212 — direct source motion and controller timing

Whole-game goal ACTIVE/unfinished. Deployment remains one padded .UZE with all
program images and assets/data embedded through packrom dependency=. No runtime
SD data companions. Normal playable frontier remains181; this stage does not
claim a new room, controller progression, visible pixels or a finished game.

The211 AVR evidence exposed isolated Default calls up to309771 cycles, before
full actor/render/audio work. The motion adapter was eagerly reading51 bytes,
comparing/flushing the full view before every callback, then reloading the full
view and comparing/flushing it again. This overhead applied even to paths using
only a few fields, including Air/Final/Z unnecessarily requiring externalDBAE.

cavern_player_motion_direct_spi.h now implements original02:436C/44ED and
00:21A8/21E1 directly over the canonical source bus. It preserves actual read/
write order, fraction carry and signed byte velocity, side dispatch, recoil/
collision/draw order, boots turns/running FX, power/free movement, direction
aliases, all cadence gates, inventory suppression, ground clearing/map checks,
air steering/gravity/landing resets, source ground and splash callbacks. Writes
are live before each actual callback; callback changes are read directly when
needed. There is no second mutable51-byte projection or callback replay.

cavern_player_motion_spi.h defaults to this implementation with the same public
signature; workspace is unused. CAVEN_PLAYER_MOTION_PROJECTED retains the old
adapter only for controlled historical comparisons. Existing frozen images and
all their sources stay unchanged. No production static CPU or SPI storage was
added. The unused128-byte diagnostic motion workspace is removed by linker GC.
World callback documentation now describes both direct and projected contracts.

Host evidence:13316 original-source cases, full128KiB SPI exact per case. The
first9216 input/output records are byte-identical to211: random helpers, Default,
raw byte aliases, fresh sword/beam, boots/feather/rod. Added4096 direct motion
cases (1024 each walk/air/final/Z, all facing directions per mode), plus4 external
DBAE fault cases. Walk rejects when the room fact is actually read; Air/Final/Z
succeed without reading it, matching original instructions. This intentionally
removes an eager unrelated-fact dependency rather than weakening a used owner.

Initial unfrozen host run passed9216 inherited cases. The first expanded recipe
passed13312 cases but its added negative fixture tried to inject fact failures
for addresses already in canonical storage; the native fact adapter could not
fault those addresses. The source-side read fault consequently disagreed. Fixed
the fixture to testDBAE, the only external fact in the motion view. Host3 passes
13316; host4 additionally separates phase selection from facing direction to
cover all directions in every helper and passes13316. Logs are retained. This
was a diagnostic fault-selection error, not a production motion correction.

Frozen diagnostic default/cavern212/control-harness/CONTROL212.UZE is padded61952
bytes, SHA26d2ade36b06eff99ef168e296fe726b702f5724278d1c1af59433cf6b0170d9.
Text46430/data4/bss355, versus211's45154/4/483. These include the harness and
additional direct-helper dispatch/contracts, not pure production-only deltas.
The flash increase buys direct accesses; stack/frame timing must be measured.
Sources/vectors/file hashes were frozen before execution. Native qualification
PASSED:13316 cases/all1792 output bytes, final128KiB SPI exact, R1zero/SPstable,
3481-byte guard; all five error/null-callback contracts reject without mutation. No frozen path is rebuilt.

The checker uses the same memory/vector/SP/guard checks and emulator cycle
boundaries. Client TCP_NODELAY/TCP_QUICKACK only avoid localhost JSON transport
stalls; these do not change emulated cycles or game state. Final contract checks
reject invalid controller kind, error-latched/closed leases and missing walk/air
callbacks without any SPI mutation. comparison.json pairs the identical
first9216 records and303 sampled Default calls against actual211 AVR results.

The101 explicit external facts, real selected-file/bootstrap/health/PPU/property
bindings, source frame clears/count rebuilds/OAM/equipment ordering, remaining
item/dialog/terrain/music effects and full player/enemy/health frame remain
unfinished. Preserve207's real menu/asset restoration and failed-frame gate.
Next bind real owners and optimize the remaining measured costs, then qualify
normal room17 fight/chest from the earned181 checkpoint and continue the game.
Diagnostic timing excludes real video/audio interrupts, full actors and rendering;
passing isolated controller timing cannot establish whole-game frame budget.

Read-only save follow-up: root save.h version1 stores names, equipment/story
flags, wallet, shells and powder (bytes4..14); it contains no source health ledger.
combat.c stubs SaveLoad/SaveFrame for CHAIN_IMAGE. A source health bootstrap must
therefore use an explicit versioned selected-file ledger/migration, not claim
that v1 EEPROM already contains original eighth-heart health or copy temporary
Actor.hp/HUD. Full save/new-file/reset/power-loss behavior remains a game-wide
requirement. No such migration is implemented by this timing change.

181 UZE SHA0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5;
earnedSlot5 checkpointf6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8.
North remains unsupported-active-actor error9. Later dungeons/new-game-to-ending,
combined flash/SRAM/frame budget, save/reset/power-loss and physical SD/SPM
latency/endurance/video/audio/controllers/EEPROM remain unfinished.

Actual AVR comparison: all303 paired Default samples are faster. Aggregate
cycles fell23.1996%, median saving41279 cycles. Range99285..309771 becomes
43121..254271. Samples above212800 fall178->72; this is still too slow for
a full game frame and excludes rendering, actors, audio and real IRQs. Worst
new samples4832=254271,4664=249483,4776=247463,4536=246661,5792=246169. Profile
remaining canonical-bus accesses, real external fact owners and actual callback
work; do not optimize only the diagnostic fact lookup and call it a game gain.
The historical projected option also compiles with current headers (compile
only, projected-option-compile.json). All source/host/native jobs terminal/pass.

212 evidence delta VERIFIED: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern212-direct-motion-performance-delta-20261214/evidence.tar.gz; 12320924 bytes, 2406 members/42 verified duplicate hardlinks, SHA2475ace6ebf69b5465dc990a8d8f5f3c81aca5b9765afbb3dfb3d96212bd90f9. All member readbacks, parent211 chain, all frozen diagnostics through212 and181/180 runtime/checkpoint reverified. All own jobs terminal. Never rebuild frozen212. Goal active; normal frontier181 unchanged; real source entry/effects/full frame/save/hardware/full-game remain unfinished.
