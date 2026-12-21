# Keyhole174: equipped passage controls and earned B5 arrival

Whole-game goal ACTIVE and incomplete. Previous goal turn made progress:173ported the authored southern exit. This turn fixes passage equipment dispatch, traverses the return through Richard, reaches B5 with the earned key, then qualifies174through a complete B5/Richard/passage/B5controller roundtrip. No subagents. Authoritative worktree `/home/datastream/dev/uzebox-master/demos/M14Test-kiki-bridge-work`.

Deployment is ONLY `default/keyhole174/LINKAWAK.UZE`,22446080bytes,SHA256 `8dc2a143f3bd80af44eca8b1d843fe8f45ec02783e1c5379c65603e38fe473c6`. Real packrom dependency payload,29programs/84assets/112entries. Only RPATH changes from173;28other images/allassets/root/all112offsets preserved. No loose runtime SD data. RPATH57712flash/3533SRAM,3728application flash bytes free. Never rebuild executed174or older game/diagnostic artifacts; changes belong in175. Public release unchanged.

Latest qualified checkpoint: `default/keyhole174/native-game1/checkpoints/Link_s_Awakening_DX/slot_5.czs`,FieldB5(104,88),facingUP,health5,SlimeKey6,Bsword/AFeather. SHA256 `589bf205cb0854bdc6d5eb3d938bfa5c588bd358663832346eaf30a353dbb9d4`. It is the actual end of the new174roundtrip. Do not substitute an older/easier checkpoint or edit health/quest/position/FLASH.

Production controls
-------------------

The passage previously ignored Field's assigned inventory and used fixed legacy A=sword/B=shield/A+B=Feather. `equipment_buttons.h` plus the passage adapter now load the existing session binding schema without creating/resetting inventory: magic31514549 atSPI1:1890,per-file flags1894,bindings1854+file*16. Three extra SRAM bytes cache the bound flag/two items. Sword1,shield4,Feather10,powder12 use their assigned button. Shovel11 does not swing the sword inside the passage. A Feather press consumes its actual assigned button before sword dispatch. Unbound old checkpoints retain legacy controls. PassageLoad reloads bindings at room construction.

This is action dispatch, not a full passage inventory UI/HUD, Shovel, bomb/bow/hookshot/ocarina, bracelet/carry/throw or every indoor-owner equipment adapter. Contextual staircase A interactions remain existing behavior. Original airborne/ledge/terrain/corner-order and narrow physics2 staircase collision remain fidelity work; current native passage traversal is not full original per-field movement proof.

Host `equipment-host.json`:43904comparisons of actual production PassageEquipped and existing FieldEquipped across bound/unbound,14itemIDs and8virtual input combinations. This is Field parity, not original-ROM weapon-dispatch execution.

Distinct frozen `equipment-harness/EQUIP174.UZE` SHA256 `d13c3a483faf9840ed8317ec7fa6ef50a1825288422c84580f00d1f0debc7c2d`:12actual AVR production Opening calls on constructed floor/equipment states, actual SPI binding loader, both sword/Feather button assignments, shield,powder,Shovel negative and legacy fallback. R1zero/309-byte stack-guard prefix and frozen94files exact. It deliberately writes synthetic state/render data and proves neither normal progression nor source pixels/full SPI preservation. Initial three compile/link failures are retained in logs; only finalbuild4was frozen/executed. Never rebuild this diagnostic.

Controller evidence
-------------------

The old171route checker avoided C9's upper corridor to avoid the now-removed proximity warp. That restriction was obsolete with173. Correct return is C9upper/right edge(144,16) ->CA(0,16) ->CAstair(32,16) ->C8 ->D8 ->Richard ->exteriorD6. CAentry atY96was the wrong lower component for this purpose. C9has no registered upper staircase; the physics2corridor is a walking path.

native-return1records157preparations and realCA->C8load but stops because the checker applied an ordinary-frame budget to the load. native-return2resumes that exact C8state and records52preparations, stopping on a legitimate enemy hit9->8. native-return3continues from that state,804preparations to actual exteriorD6, with three further legitimate hits8->5. Its final assertion wrongly rejected an expected owner change with unchanged roomIDD6; it is not a passing complete checker. Those failed records/checkpoints are preserved and audited. Native passage combat there used old B presses that were shield, not sword. No health was restored artificially. Earlier169's explicit fall10->9remains in the lineage.

`WorldWalker.walk` now accepts explicit held_buttons/jump_button. Old defaults retain legacy behavior. Modern bound callers use held_buttons=0 rather than holding B=sword while walking. native-approach1's990stationary preparations were this checker fault. native-approach2applied the correction but hit ENOSPC:76complete trace rows plus partial last row,invalid zero-byteSlot0,and valid latestSlot7. native-approach3resumes that Slot7and passes335preparations toB5,health5/key6,104facts,livevideo/zeroerrors,two fullFLASH SPMs,three sourceBGseed/transitions,179-byte guard.

New174 `native-game1/results.json` PASS1108preparations: B5Plain170 ->C5Field170 ->C6Items170 ->Richard170 ->authentic solid block push ->newRPATH174 ->Richard170 ->exteriorD6Items170 ->C5Field170 ->B5Plain170. Eight physicalSPMs/fulltargetFLASH verification;104quest bytes preserved; health5throughout/key6;active video,zero live_error/live_missed/chain_error/music underruns; ordinary checked frames<212800cycles;final179-byte guard. Actual B sword at preparation592hasattack14; A Feather at609hasjump159and completes landing. NewRPATH binding cache is1,[1,10]. source BGhistory checks cover7seeds/transitions across the roundtrip. Exact checker copy and finalSlot5are retained. The keyhole remains C0/closed; no unlock,KeyCavern entrance or whole-game completion claim.

Gate context readback
---------------------

`gate-context/results.json` reloads finalSlot5 read-only. Actual B5relative origin96,0,phase1; ALLthree BGmargin columns/both planes are known (zero missing samples). History SHA256 a6275f3844bed79fdc5821291bbd30120b46dc36e3b9a9b368ecf99dc2d0b411. Bow absent,placed native entities0,rock context inactive. This supplies actual history for the next renderer binding; it is not decoded source edge-pixel/full offscreen-OBJ qualification. Header animation count/offset are0,0and not a qualified global source clock. Do not treat them as one. General Bow/carried/bomb edge contexts remain pending.

Packaging/provenance/storage
----------------------------

`verification-current.json` rehashes117runtimefiles/2012frozen sourcefiles/91unique actual compiler dependencies and94diagnosticfiles. The174snapshot explicitly captures every current .d dependency, including generated network-id.h. Inherited earlier snapshots' internal hashes alone do not establish that a regenerated network header was captured for a fresh compile; use174compiled-dependencies.json and ELF for174. No network compatibility/playthrough is qualified; SPM assumes disconnected roles.169/170/171/172/173runtime+source and2169frozen158sourcefiles also reverified exact.

The first174package copy failed with ENOSPC; its never-executed incomplete17825792-byte UZE was deleted. The successful package preallocates the whole destination before publishing it, then freezes before execution. No executed artifact was replaced. ExtendedKEYHOLE.DAT5697bytes is still staged/unembedded; current game has only existing BGHIST among the166new assets. Add the extended gate payload INSIDE a future padded UZE.

`low_disk_machine174.py` avoids a second22MB disk copy: non-root only, chmod frozen source UZE read-only, verify r+b open denied, hardlink it into normal/tmp, rehash source/working file afterward. This preserves real FAT ordering and prevents host SDwrites from changing the immutable ROM. Actual donor game cluster2/22446080bytes verified before checkpoint loads. Earlier tmpfs donor gavecluster4and is disqualified; no earned checkpoint loaded there.174provider from B5has all nonVFATchunks exact (same-size file metadata in fact produced an identical refreshed state). Frozen173/174UZE modes are now0444; copy before experimenting. Temporary runner files are not deployment dependencies.

Next175
-------

Continue from final174B5Slot5. Install complete native C0/UP1->sourceUP2/key6 trigger, separate164transient pool and223updates/input gate/per-file room status, full source graphics/colors/animation/global clock and165shake cache/known margins/OBJcomposition, patch24/8/C2->E3/object backup, source noise/jingle/music including70post-rumble updates, actual entrance/reentry. B5's current actual BGmargins are known; qualify their rendering and persistent animation phase rather than inventing pixels/clock resets. Freeze fresh images before controller progress. Then KeyCavern/rest ofgame, generic entities, complete menus/durable saves/newgame-to-ending. Physical SD/FAT latency,seeks,residentSPM,reset/powerloss,EEPROM,video/audio/controllers and long sessions remain UNVERIFIED. Goal is far from complete.
