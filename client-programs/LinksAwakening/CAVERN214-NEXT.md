# Cavern214 — original input gates and real kernel controller bridge

Whole-game goal ACTIVE/unfinished. Distribute one padded .UZE containing all
program images and asset/data through packrom dependency=. No runtime SD data
companions. Playable frontier remains181; this is input integration evidence,
not a new playable room, full source controller frame or complete game.

cavern_player_input_spi.h implements original00:281E..2886 directly over the
existing canonical source owners. C124 room transitions retain BOTH FFCB held
and FFCC fresh; noninteractive world phases clear both; pass-out motion7 with
physics4 bypasses the transition-sequence gate; ordinary interactive world input
requires sequence4 and zero DDD5 palette gate. Other gameplay types read input.
Fresh is (previous_held XOR sampled_held) AND sampled_held. FFCB/FFCC remain the
existing private115 bytes atF749/F74A. No CPU previous-input mirror, new static
production state or SPI reservation. A closed/error-latched owner rejects before
mutation. Gameplay type/subtype/palette arguments must come from real frame
owners; this module does not infer those from a menu or supply defaults.

CavernPlayerInputPoll calls real ReadJoypad(0), using the low8 physical serial
bits BEFORE the prototype Gamepad's Start/chord/keyboard remapping. It maps all
8 physical buttons to original GB bits; optional NES wiring swaps A/B only.
It preserves all opposite-direction raw combinations. Call once at the original
input phase; repeated input polling consumes fresh edges. Room-transition gating
retains source state even though the kernel continues physically sampling pads.
The legacy Gamepad and frozen181 release are unchanged.

Host source evidence input-source.json:141056 cases, full128KiB SPI exact per
case. Exhaustive256 raw samples x256 previous-held bytes x2 wirings=131072,
1792 all-byte gameplay/transition/motion/physics/sequence/palette gates,8192 stateful
input sequences. Original281E instructions execute unmodified; the P1 read model
supplies its direction/button nibbles and counts0 or10 reads. Inactive lease and
error latch reject without SPI mutation. This is source logic, not PPU timing.

Real hardware-path emulator fixture uses unchanged SHA-verified207 kernel/video/
controller/SPI/audio objects. It retains real VSync/serial ReadControllers and
ReadJoypad, with blank video, explicit diagnostic entry/gate state and no music.
The standard WaitVsync body is retained without linking the legacy renderer;
INTRO_LOGO=0 DisplayLogo and video initialization are diagnostic empty bodies.
No ordinary file boot, rendering, music or full-frame integration is claimed.
The first unexecuted build pad-harness lacked those WaitVsync/DisplayLogo symbols;
its source/objects/log are preserved. Fresh pad-harness2 fixes the harness linkage.

Frozen pad-harness2/PAD214.UZE, padded61952 bytes:
 SHAa147b3f4d15bf17af4d82c6dd36b6340a119556a32a61b58fb0e1bdde5e02b6c,
 text11152/data128/bss810 including the actual kernel/mixer and diagnostic arrays.
All sources/objects/ELF/hash manifest froze before first execution. Never rebuild.
Vector files are host-test intermediates, not required runtime SD files.

Initial native-pad1 full-memory checker reached47 cases, then rejected requested
raw48 vs actual16: Cuzebox's cu_ctr_mfilt mechanically filters simultaneous Up+
Down and Left+Right (Up/Left win). The original input routine is not changed to
clamp opposites: exhaustive host proof covers every raw byte. This emulator's
SET_INPUT controller model supplies filtered physical states; the final checker
records both requested and observed raw masks. Raw15 is the pre-existing kernel
Start+Select+B+Y reset chord and is excluded from ordinary input samples; source
mapping of15 is host-tested, actual game reset/save behavior remains unqualified.

The first watched checker native-pad2 timed out because it watched a legitimate
FF9C shared physics write as an unrelated mutation. The corrected watched checker
allows only private115 and the single shared physics byte1:1FC0; every other SPI
write is watched. Per case it checks all115 private bytes plus that physics byte,
then compares the final full128KiB SPI image. The guard trace debug-pad2 proves
canary filling leaves the saved stack unchanged and reaches WaitVsync,
GetVsyncFlag, real ReadControllers and input/sample labels. Keep failed logs.

Selected native-pad3 PASSED538 real controller/VSync frames:255 nonreset API
requests x2 wirings,12 held/released edge-sequence frames and16 gameplay-gate
frames. Real serial/controller IRQ/ReadJoypad data feeds the canonical source
input state. Every expected byte exact; outside-region write watches clear;
full final SPI exact; R1zero,SPstable,2825-byte SRAM guard. Guards exclude320 bytes
at the top for interrupt/main stacks; this is not a worst-case game stack proof.
Both earlier checkers and selected watched checker execute the SAME frozen ROM;
no native path was rebuilt. Instrumentation records each checker SHA separately.

Next join this input phase to the real source frame owner, selected-file/room
entry and health ledger/migration, actual gameplay gates, inventory/PPU/VRAM/
property owners and remaining213 facts. Complete effects/frame clears/equipment/
OAM/player-enemy-health ordering and measure the complete frame. Preserve207
menu/asset restoration and failed-frame gate. Then qualify normal room17 fight/
chest from earned181 and continue later dungeons/new-game-to-ending/save/reset.
The source input phase is now implemented and hardware-polled in a diagnostic;
no full-game frame or production entry/gate binding is established by this proof.

181 UZE SHA0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5;
checkpointf6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8.
North remains unsupported-active-actor error9. Whole-game flash/SRAM/frame timing,
save/reset/power-loss, physical controller wiring/debounce/timing, SD/SPM latency/
endurance, video/audio/EEPROM and entire-game completion remain unfinished.

214 evidence delta VERIFIED: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern214-real-controller-input-delta-20261214/evidence.tar.gz; 2950411 bytes/2430 members/36 exact duplicate hardlinks, SHAc19519289bf3e631ce7302c718f0fb7e6659fa4ba93a0fc3c96f85e2a93a13b3. All member readbacks, parent213 chain and all frozen diagnostics through214 plus180/181 runtime/checkpoint reverified. All own jobs terminal; selected native-pad3 passed, earlier checker failures retained. Host handle is absent and completed source report/vectors are authoritative. Never rebuild frozen pad-harness2. Goal active; frontier181 unchanged; full frame/file gates/health/effects/game/save/hardware remain unfinished.
