# Key Cavern first jar/shutter and stack optimization — 180

Whole-game goal ACTIVE and unfinished. This turn is progress: normal controller
jar pickup/throw opens the first north shutter. Previous cleanup was maintenance;
179/180 now change the playable game and provide original-source/emulator proof.
Worktree: /home/datastream/dev/uzebox-master/demos/M14Test-kiki-bridge-work.
Never rebuild executed180/179/178/177/176 or earlier frozen images.

ONE padded packrom dependency UZE: default/cavern180/LINKAWAK.UZE
22766943 bytes, SHA256 6659492e966a2b92542dbc5696fb9c67a78fab6ba6f243b904fae5261671721b.
31 programs including root,87 assets,117 directory entries. No runtime companions.
179 inherits178, replaces only CAVERN and appends CAVPOT.DAT;116 old offsets
retained.180 replaces only CAVERN; all30 other programs/all87assets/all117offsets
are byte-exact179.179 frozen.scope prose is stale178 packaging text; its recorded
hash/counts are correct. The new180 scope accurately describes the final change.

## Latest primary checkpoint and earned passage

LATEST PRIMARY after actual return/reentry and original shutter re-close:
default/cavern180/native-reentry1/checkpoints/Link_s_Awakening_DX/slot_5.czs
SHA256 7b1b53387cda59feddc605b90566cd4ef2f01c2284fd1f808159fb707bca02c8.
Map2/interior242/context18/raw52,Link72,88 UP,HP5,key6,B sword/A bracelet.
North door closed,jar at source object62 restored,source warp0 retained.

Earlier earned north passage in the SAME ancestry (before return/reentry):
default/cavern180/native-game1/checkpoints/Link_s_Awakening_DX/slot_5.czs
SHA256 ffd7239ef053e51cdef5efef1ea83a5c45443f1f577f722864fa42f56bce7d5d.
Link72,4 UP,HP5,B sword/A bracelet,door open,source object62 floor0D.
Reentry is source-correct: the shutter and pots reset. No fake permanent clear bit.
No health/quest/position/FLASH injections. Metadata-only VFAT refresh, normal
controller inputs, full FLASH handoff verification and free-SRAM canaries only.

## Runtime and source changes

cavern_pot_native.h dispatches true type5 actors in the source16-slot pool,
highest-free allocation and highest-first scheduling. Full pool fails pickup
without overwriting placed warp0. Multiple independent thrown actors are retained.
Source52-field records stay in SPI1:F880..FBBF,objectsEF00..EFFF originally
D711..D810 (NOT D700). Found/fixed an erroneous extra17 index before freezing179.
MetadataFBC0..FBFF;16 render jobsFC00..FC3F belowNAVFC80. AtlasE000..EA8B
belowobjects; inventory endsDE93/UIstateDFC0. Source jars are type5,not bomb2.

CAVPOT.DAT25951B:21659B repacked full room prefix,1592B physics/fine/spawn/floor/
shutter/audio data,2700B flat atlas. Source BG repack20480 pixels exact; source
hero and pot palette inks reserved losslessly. Original pot/carry/fragment art,
source close/unlock/solved SFX and original lift/throw/smash sounds used. Private
SPI0 data12408..13999; atlasSPI1E000. WorldLoad selects new prefix onlyroom18.

Original00:0FBC room events precede AnimateEntities00:0FE0. Eight-field close/open
movies update only inner2x2 native8px tiles through PatchGrid9. Original bounds,
source35/36 and43/44 object transitions, asymmetric vertical-object throw trigger,
input blocking during movie and room-local trigger reset are implemented. Dormant
warp97 remains intact and inactive; any other unimplemented actor fails live_error9.

179 actual279 preparations equipped bracelet through native inventory, lifted
source bottom-left pot from reachable44,88 facingLEFT (A+RIGHT pull), carried it,
threw UP and reached72,4. Guard31<64 FAILED; don't treat179 as qualified release.
An earlier49-field attempt targeted unreachable32,88 and failed onlyits planner;
its Slot0 was continued. Both failures/checkpoints retained. Artificial source
pickup fixture32,88 is useful for arithmetic but is not a playable approach.

180 reuses compositor sprite scratch for temporary52-byte records while actor
updates run, invalidating cached_graphic; removes stack arrays. Source14:5373
selects bracelet's equipped button for release. Carry handler updatesposition
before status5 release; flight begins NEXT actor update. Source comparisons now
check all52 fields through56 pickup/carry updates, ignored sword press, release
and first flight. No premature XY movement or arbitrary sword-button throwing.
18048338flash/3752staticSRAM (17948640/3751). Dynamic guard169/171 verified.

## Verification and preserved failures

Source: pot-native-source.json/all-fields-source.json, actual compiled native
header vs original instructions;56 source carry updates/all52 fields, release+
first flight,4096 room collision cases,full-pool retention/highest-free14/warp
preservation,16 shutter movie fields and movement lock. Source BG repack report
in179 verifies20480 original decoded pixels. Original constructor109 actors/
31rooms preserved through frozen177 store, not silently omitted oldD02 actors.

180native-game1 PASS395 preparations/two actual FLASH handoffs179->Gate177->180;
jar lift/carry/throw/shutter/open passage,HP5/key6/104quest+Gate flags retained,
errors0,ordinary measured max107682<212800 cycles,guard169. Source-equipped
bracelet was earned by actual179 inventory interaction and inherited normally.
180native-reentry1 PASS144 preparations/two handoffs180->Gate177->180; restores
all832 source actor bytes/256objects,jar62 andnorthshutter,thenwalk88 re-closes
it,HP5/equipment/facts unchanged,guard171. Primary checkpoint above.
180native-pixels2 PASS8 neutralpreparations from earned northSlot5,19328 actual
IRQ source BG pixels (hero32x40 excluded/clippedtop),liftedcell62 plusoriginal
open door exact. entry.png inspected. pixels1 failed expected-image construction
beforeemulatorlaunch because immutable attrs bytes;fixedexplicitbytearray.
All failed attempts and SHM build/test/export logs are retained under179/180logs.

## Next work and incomplete fidelity

Next181: source raw51/context17 (north of entrance) has Gel1C slot0, bouncing
Bombites55 slots1/2 and sword Moblin14 slot3. Right raw53/context19 tractor53
slot0. Implement original actor physics/combat/render/drops, room puzzles/keys,
then all remaining KeyCavern and whole game. Do not cross into these handlers
until implemented: current expliciterror9 is intentional evidence of incomplete
port. Do not use exploration shortcuts or reset earned HP/quest/position.

Full hero animation/global clock/offscreen OBJ/cross-room carry/general room
mutation history, complete new-file/EEPROM saves/menus and restgame unfinished.
Hardware still needs SD seek/latency, embedded-program SPM/returns,controllers,
video/audio/frame timing,EEPROM/reset/powerloss and long-session verification.
Only the single .UZE is deployment input. No public canonical promotion claimed.
No subagents. Runtime/source hashes reverified before archival.

ARCHIVE179+180 VERIFIED: 6254members/13194270B SHAd687d8ab4bff88f87a801c098870920db6972d20dabc1d10af4ee6ae8f09c81c original default/evidence/cavern179-180-jar-shutter-stack-reentry-20261213/evidence.tar.gz. Sorted/everymember byte readback;179/180/178runtime+source hashes exact. All own build/test/controller/pixel/reentry/archive handles terminal. Whole-game goal remains ACTIVE. Disk ~149MB free; TMPDIR=/dev/shm builds/package, protected normal/tmp VFAT runner for games.
