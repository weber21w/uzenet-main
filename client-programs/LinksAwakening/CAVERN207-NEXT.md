# Cavern207 — native hero pixels, embedded glyph owner and inventory restoration

Whole-game goal ACTIVE/unfinished. One padded .UZE contains all programs/assets
through packrom dependency=. No separate runtime SD files.

## Verified integration

Selected frozen build: default/cavern207/hero-scene4/LINKAWAK.UZE
SHA256 d612bd6ed6937979b5da3ffc3005ecb046e99b1c0aa6f7b1624f0aba65430386
22,925,744 bytes;119 embedded entries. Prior117 offsets unchanged,116 old payloads
unchanged. Existing CAVERN.DAT replaced with the actual199 constructor of the same
size; CAVENEMY.DAT and HERO207.DAT appended. Never rebuild an executed fixture.

Original20:54F5 glyph copying and00:1D2E OAM production now feed the real Mode14
consumer through the actual206 hero owner. Input is an explicitly controlled
source-state entry, NOT controller-driven motion or a gameplay bootstrap. The
fixture loads actual199 room17/context17/raw81 actor/object/schema bytes. It seeds
115 private+44 combat+10 health+64 FX+120 OAM+43 hero bytes from explicit source
snapshots, including the actual DB5A HUD byte; it does not infer source health.
Facts are explicitly GBC1/VBK254 in this fixture. No fallback for unknown facts.

HERO207.DAT has a checked32-byte header,15376 asset bytes and92x416 input records.
Its source bank44 glyph window5800..680F is copied into chip1 CC00..DC0F; no
simulated native pose replay. Hero VRAM updates read those actual embedded ROM
bytes and write the bank0 tile bytes consumed by the renderer. PrefixA000..DC0F
also holds both sprite banks, BG-zero masks, priority bits and source DAC colours.
CAVENEMY room palette remapping is lossless for all selected hero colours, including
opaque native ink0 during flash. The live OAM always comes from canonical fixedFX,
hero and dynamicFX owners; the unused prefix OAM bytes are not the live stream.

Rendering owns a stable exclusive source lease and closes it afterward. Headers,
selected file and restored asset tag are checked before and after rendering. Per
entry readers verify the lease and read physical canonical owners; callbacks only
read source state and write framebuffer/cache, not jobs. Menu opening invalidates
asset ownership; actual close restores enemy/hero assets and rebuilds the scene.
No legacy CavernEnemy/Pot draw jobs are mixed into this controlled source lease.

Actual AVR/emulator:92 source cases,102 full frames including10 actual inventory
cycles entered/exited through InventoryInput(Start). All3 tunics and flash0/4
covered across menu restores; hiddenFF/offscreen/byte-wrapped positions included.
All398 tracked source bytes,64 changed glyph bytes,remaining15312 prefix bytes,
actor pool/objects/legacy hero and full10240-byte framebuffer exact each frame.
2,088,960 source framebuffer pixels and512,000 actual IRQ pixels checked.
R1zero,77-byte cumulative stack guard,0 additional music underruns. Text56558,
data202,bss3589:3791 static SRAM bytes. These are fixture costs, NOT a combined
full-game memory or timing budget. Prepare range19829..567196 clocks; missed
counter advanced93. Real-time full-game performance is NOT qualified.

## Stack failure and fix

Retain failed hero-scene and hero-scene3 unchanged: both rendered exact state/
pixels/assets through first menu close but failed the64-byte guard with55 bytes.
hero-scene2 is frozen but NEVER EXECUTED, superseded by scene3's menu schedule.
Switching paint to in-place did not resolve the guard. Read-only trace of scene3
caught actual low-stack writes in base/dac/GbRegisterWrite/GbStreamFrame/music
under InventoryOpen, not in the hero painter. CALLSTACK is heuristic; raw stack,
watch PC and ELF/sources are retained in stack-trace1.

Root inventory_native.h now initializes/persists its24-byte cursor state in a
separate noinline helper AFTER the menu asset load. Menu population reads its
items from INV_UI_STATE, so cursor state no longer stays on the stack across
asset/music calls, including quest overlays. Inventory remains inactive until
population/background completion. Actual old/new first-menu16020 asset bytes,
24 cursor bytes,11520 framebuffer bytes and128 palette bytes compare exactly.
Selected fixture additionally uses the real Start entry handler rather than
calling InventoryOpen directly. No guard thresholds were weakened.

Three explicitly logged diagnostic faults (missing asset tag, wrong-file tag,
invalid hero gate) reject before producer writes with error9/busy1. The monitored
source regionF680..FFFF and15376 asset bytes stay unchanged after each injected
fault. Each actual IRQ field has20480 black pixels; failed work is not presented.
These are injected faults, not normal gameplay inputs.

Evidence: verified-summary.json; native-hero-scene4/results.json;
menu-equality1/results.json; asset-failure1/results.json. Checker hashes and
frozen ROM sources verified; all prior frozen variants preserved.

## Next work toward the whole game

This is still the VBlank hero producer, NOT ApplyLinkMotionState00:1794 or its
753A ground helper, sword/magic-rod/projectile OAM, shield/equipment phase,
per-frame clear, controller/animation choice, actual entry/file/facts/health
binding or full CavernFrame. Do not substitute this controlled input sequence
for normal playable progression. Port the missing ground/side/motion callbacks
and command consumer202, bind real owners and complete player/enemy/health/frame
ordering, then verify normal room17 fight/chest and subsequent rooms/dungeons.
Room/scroll/SPM/file handoffs must invalidate assets/close/reseed leases; old
frozen images lack the newer role invalidators. No live room-scroll proof here.

Normal playable frontier181 remains unchanged. North still hits unsupported
active actor error9; do not describe207 as a new playable release.
ROM0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5;
checkpointf6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8.
New-game-to-ending, later dungeons, save/reset/power-loss, physical SD/SPM/video/
audio/controllers/EEPROM/endurance all remain unfinished or unverified.

207 evidence delta verified: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern207-hero-menu-integration-delta-20261213/evidence.tar.gz, 12953784B, 2829members/387hardlinks, SHA 4212be588ec19482f0ac53556fd177a721d3b35572b697eddb06ccfa83a36f70. Parent206 3de689b74ca7f236fcefcb5acdc42bce5ac6efad97548b6cc7ba8a6e48752bfc. All prior181/180 runtime/checkpoint and all frozen diagnostics through207 reverified. Goal active; normal playable frontier181 unchanged, whole-game/frame timing/save-powerloss/hardware incomplete.
