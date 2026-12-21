# Key Cavern palette repair and Bombite prerequisites — 181

Whole-game goal ACTIVE/unfinished. Previous180 was progress: actual first jar,
shutter, north passage, source-correct reset and stack fix. This181 turn is
progress: verified Bombite helpers/north-room assets AND repairs a discovered
palette regression in the playable jar room. Northern room is NOT playable yet.
Worktree /home/datastream/dev/uzebox-master/demos/M14Test-kiki-bridge-work.
Never rebuild executed181 bundle/diagnostic,180/179/178 or earlier frozen images.

## Current single game UZE and earned checkpoint

ONE padded packrom dependency default/cavern181/LINKAWAK.UZE
22766943B SHA256 0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5.
All31 program images,including CAVERN180,are byte-exact180; only CAVPOT.DAT
changes.87assets/117entries/all117offsets/root61952bytes unchanged180.
No runtime companions. Native symbol map remains default/cavern180/cavern.
181/source181 snapshot includes staged files; executable compiler-source parent
is explicitly180/source180. Do not mistake staged181 headers for compiled game.

LATEST PRIMARY default/cavern181/native-game1/checkpoints/Link_s_Awakening_DX/slot_5.czs
SHA256 f6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8.
Inside242/context18/raw52,Link72,4 UP HP5/key6/B sword/A bracelet.
North door OPEN and source jar62 lifted to floor0D. Same earned lineage as
180reentrySlot5 (72,88/closed);181actual controller return->Gate177->Cavern180
loads repaired embedded asset, then replays jar puzzle and reaches north passage.
No HP/quest/position/FLASH writes. Only metadata refresh/canary writes as before.

## Palette regression found and repaired

179 scene_palette export omitted reserved white ink4 and erased palette7 HUD
colors.180 inherited it. Its BG-only IRQ oracle EXCLUDED hero/HUD and therefore
did not prove those colors. This is a real gap; don't claim180HUD correct.
CAVPOT179 had all8 ink4 values0 and black/incorrectHUD palette7.
New181 exporter reserves (4,191), repacks BG/floor/shutter patches losslessly,
and preserves the complete original16-byte HUD palette7.3153assetbytes change;
physics/fine/spawn templates/audio/atlas bytes and all offsets/length25951 exact.
No executed179/180 asset or program was modified. North asset exporter has the
same palette7 preservation. Both room BGs40960source pixels+HUD bytes exact.

181native-game1 PASS311 controller preparations/two full-FLASH-verified SPMs,
180->Gate177->180 within NEW181bundle. Real equipped bracelet/jar/shutter/reached
north,HP5/key6/104quest/Gateflags retained,engine/audioerrors0,guard169.
181native-pixels1 PASS8neutralpreps from earned181Slot5:19328originalBG IRQ pixels
(hero rectangleexcluded),192original exported heart-HUD glyph pixels/colors,
and all8 native palette ink4=191. Actual entry.png available and inspected next.
This does not prove full hero animation, all UI/HUD icons or hardware parity.

## Staged original Bombite helpers — NOT installed in game

cavern_bombite_ai.h: original04:7E0D..7EE4, states0walking/1turn/2lit, RNG
consumption/order, sword special03:7048 velocity AWAY48 via compute-toward-then-
negate,64timer/8private, bouncehorizontalpriority, explosionevent. Retains OLD
hActiveEntityState dispatch even when melee changes stored state this update.
A hit while oldstate1 therefore still executes turning/reset behavior. Caller
hooks common recoil, damage, background and inter-actor impact in sourceorder.
Source test8192cases/21456hookcalls/489strikes plus225signed-boundary vectors PASS.
First failed oracle nestedcall usedDFFF within an active original call and broke
return stack/bank; fixed direct source branch+restore bank4. Original dispatch
snapshot difference also found/fixed BEFORE diagnostic freeze. Logs retained.

cavern_bombite_contact.h: original03:75A6..762D Bombite-to-Bombite branch. Old
rendered X/visualY vs target CURRENT XY/Z, target-index parity, status>=5,
physics40noclip/hiddenFF filtering; copies current velocities, targetstate2/
64timer/8private, active timer0, includingalready-lit targets.8192 UNMOCKED source
cases/932ignitions,all52fields inall16slots checked forallowedwrites PASS.
Non-Bombite projectile damage branch still needs implementation.

cavern_bombite_spawn.h: allocation highestfree BEFORE clearing dying Bombite.
A full pool yields no bomb and no sound, but clears source. Constructor preserves
stale unused_A/recoilX/Y/fallX/Y rather than memset. Source child type2/status5,
physicsD2,hitbox1,hp2,healthgroup2,options10,ignore1,room=currentraw,load/throwFF,
parentXY/signs; timer23/private4=1 marks ENEMY bomb.4096unmockedsource cases,
all16x52fields,3072spawns/1024full failures/all16destination slots PASS.
OriginalSpawn copies parent CURRENT memory XY, not old hActive render XY.
Bomb explosion later damage/destructible objects still pending; enemy-bomb
private4=1 hits Link, not generic actor blast. Source sound noise12 iff allocated.

cavern_ground_background.h: grounded low-hitbox0 probes, source51 walls/fine/
ledges, no aerial/falling/conveyor claim.8192unmockedsource03:7893 points for
Bombite85/swordMoblin20 PASS allcollisionmasks/rollback,fullbytewrap. Gel vertical
and recoil paths need their existing richer qualified helpers/adapters.

## Frozen actual AVR diagnostic

DISTINCT development-only default/cavern181/bombite-harness/BOMB181.UZE
SHA256 17ffc2b407b148e0ab5bd1e607d4927ed3e56f9044f7cd2c327e4d189e7af31c. NEVER REBUILD. Not a game upgrade or deployment.
Minimal1508text/23staticSRAM,no IRQ/controller/video. Frozen copied headers and
spiram.o source180.8192state+8192pair records original-reference golden data fed
through diagnostic API into SPI only. Actual16384records EXACT,SPequal/R1zero,
122880guardSPIbytes and complete128KiBimage exact,SRAMguard3817. Native host
spawn and grounded tests are separate; NOT part of this frozen AVR diagnostic.
All diagnostic inputs/expected/source/manifests/results preserved under181.

## Staged next-room asset — NOT embedded yet

CAVENEMY.DAT28374B: full21659room51prefix,715private bytes,6000atlas bytes.
SHA asset read north-assets-source.json (palette7 fix changes prior staged SHA).
Source room51/context17 placed roster from immutable177: Gel1Cslot0,
Bombite55slots1/2,swordMoblin14slot3. Sourceevent61 (kill-all/small-key effect),
NOT the constructor helper's default C18E0. Do not suppress the reward.

Original OAM:8swordposes/2Gel/2Bombite/key/4death/4explosion/shadow =22rows,
40deduplicated16x16flat150Bframes,4796sourceactorpixels verified. Source Moblin
weapon parts included; source bank7 renderer, Gelbank6/Bombitebank4 pairtables,
real bomb/death renderers executed. Export g.call uses trueDFFFstack.
Lossless source BG20480pixels/palette7 full16bytes/8white inks verified.
PrivateSPI0=12408..13122; physics256,fine80,sword60,weapon32,22x13poses,event1.
AtlasSPI1A000..B76F (6000bytes); menu overwrites A000..DE93, so MUST restore
atlas on inventory close WITHOUT resetting actors. Scroll reloads perroom.
Rows sword0,gel8,bombite10,key12,death13,explosion17,shadow21.
Potential graphic mapping224+frame first32,160+(frame-32) next8; verify actual
Draw normalized IDs and flatmask path. Existing pot uses original192..209.
New entry will be118th asset record: append INSIDE next singleUZE, do notadd
runtime SDcompanions. Current181game does notinclude this staged DAT.

## Next182 required integration

Implement north actors, common sword/body/recoil/death/drop paths in full52-byte
pool, joined Bombite collision against Gel/Moblin and explosion lifetime/Link
hurt/object effects, source room61 kill-all key/event/persistence and native
poses/render. Reuse original BottleMoblin/Zol/Gel qualified helpers carefully;
CastleInside ABI uses64-byte slots and is NOT interchangeable with52-byte pool.
Ground physical object storage is D711..D810: don't reintroduce extra17 bug.
CurrentCavernFrame stillerror9foranyunknown actor: crossinginto17isnotplayable.
Only after handlers/assets are concrete, build fresh182; leave allolder images
frozen. ContinuePRIMARY181northSlot5throughnormalreturn/reentry/SPM forupgrade.
No exploration or HP/quest/position resets. Keep source fullpool semantics.

Still whole KeyCavern/restgame incomplete. Source global animation/fullhero/
offscreenOBJ/crossroomcarry,complete newfile/EEPROMsaves/menus unfinished.
Hardware SDseeks/latency,SPM/return,reset/powerloss/EEPROM,video/audio/controller/
long-session checks remain. Whole goal stays ACTIVE,no publicpromotion/subagents.

ARCHIVE181 VERIFIED: 4125members/8116333B SHA6009b39809c6569a52d98c8d525d8b6d0311fcfe942a1ee6b9a9f63c8c720ea6 original default/evidence/cavern181-palette-repair-bombite-prerequisites-20261213/evidence.tar.gz. Sorted/everymember byte readback;181/180runtime+sources and frozenBombiteAVR diagnostic exact. entry.png visually inspected: restored HUD visible. All own test/build/controller/pixel/archive jobs terminal. Goal ACTIVE; next182fullnorthintegration.
