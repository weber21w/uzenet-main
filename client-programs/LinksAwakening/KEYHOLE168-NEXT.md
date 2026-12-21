Source168: source-exact history, validity, publication and record reader
====================================================================

Goal ACTIVE: entire playable game in ONE padded packrom dependency .UZE,
normal controller progression, emulator verification and hardware validation.
Previous167 and current168 goal turns are progress. No subagents. No new
game bundle, game controller progression or installed history hooks yet.
Native158 remains the last verified game, public release unchanged.

Production helpers
------------------
world_bg_store.h uses the167 reserved SPI1 layout:256 known-mask bytes at
4E80,32 header bytes at4F80,2048 history bytes at5000. Header WBG1 includes
file/room/SCX/SCY/phase/animation counters; caller supplies the32-byte packet.
No permanent SRAM is added. Startup invalidates the header and clears only
validity; hidden/unobserved history stays unknown. Commands mark only bytes
actually written. WorldBgForget invalidates both tile+attribute planes for
an untracked source mutation. WorldBgStateRead rejects dirty/wrong-file
state. A consumer MUST validate the state and then require edge validity;
WorldBgEdgesKnown alone does not validate the header/selection. It only
handles tile-aligned SCY. Source origin/lifecycle is a caller obligation.

world_bg_room.h seeds a qualified20x16 SOURCE tile/attribute record and
applies complete source transitions: right/left20 column updates (16data+
4EE skipped), up/down16 row updates. Source direction0right/1left/2up/3down
DIFFERS from the native direction encoding. Original target-origin changes,
32-column wrapping, skip semantics, data/attributes and untouched hidden
cells are preserved. A supplied640-byte record must represent CURRENT
source mutations; status0 canonical data is not automatically current.
Animation bytes are transported, not advanced/reset by transitions; global
clock/IRQ ordering is still a separate installation task.

world_bg_record.h reads embedded BGHIST.DAT163840bytes with a full32-bit
room*640 offset. Shared SeekAsset is16-bit and cannot be used. The new
reader walks fragmented FAT16/FAT32 chains with bounded yields, preserving
the preceding-sector boundary cursor required by real PetitFS. Music/FAT
helpers borrow pixels[0..511], so its record is staged atpixels+512..1151,
state at+1152..1183,20-byte command scratch at+1184..1203. Static size assert
requires1204 tile-cache bytes. It uses existing scratch and PSTR for filename,
not permanent RAM. Canonical record mutation/lifecycle hooks remain needed.

Verification
------------
-Updated source256 cases: all4directions,8SCX origins,2SCY origins,4controlled
 hidden-map seeds,3files. 9216 unchanged original command executions.
 Whole128KiB host image exact, validity independently uses ORIGINAL VRAM write
 tracking, wrong-file/dirty state rejected, unknown edges/mutations rejected.
-All256 canonical overworld rooms x4directions =1024 additional cases,
 36864 original commands; full128KiB image/validity/header exact. Controlled
 fixtures, not reachable history or source quest mutation coverage.
-Record reader4096 cases:256rooms x8cluster sizes xFAT16/FAT32. Uses the
 ACTUAL kernel PetitFS pf_read and extracted production FAT walk, fragmented
 chains and destructive music/FAT scratch yields.8fault/short/wrong-size
 checks pass. Maximum321 yields on a512-byte-cluster volume. Not actual SD
 timing, mount or directory lookup proof.
-Isolated current AVR core+record reader1557text/0static SRAM; excludes caller,
 real driver, IRQ and game fit. Current game still needs fresh profiles.

Frozen real-AVR diagnostics (NEVER rebuild)
-----------------------------------------
default/worldbg168/native-harness/BG168.UZE61952bytes SHA
8f68b86dbb5e8a511e20f9e2d21e74ca2edd974705201982c342526a3eca87f9.
This preserves the FIRST pre-publication-fix header writer. Actual production
SPI driver passes256 cases/9216original commands, each full128KiB exact,
12800 dirty yield observations, all scratch guards/SP/R1 and frozen files
exact. Core history/validity arithmetic is identical to current source;
WorldBgFinish is its ONLY store-header difference. Its final snapshots do
NOT qualify its intermediate publication order. Do not rebuild it as new.

default/worldbg168/commit-harness/COMMIT.UZE61952bytes SHA
f090b1852da9acda6c592262f334605f35f6a5902ac1830834fd01b2bb3028f7.
It snapshots CURRENT world_bg_store.h. Fixed WorldBgFinish writes all32bytes
with phase0, then a separate final phase1 byte. Actual per-byte SPI watches
PASS33writes: every intermediate header rejects readiness, and nonzero clock
and reserved bytes are complete when phase1 appears. Full128KiB outside the
header unchanged, SP/R1/frozen files exact. Native negative control reexecutes
old BG168 (read-only watches) and exposes its early phase1 with incomplete
header tail at watch11. Old failure mechanism is therefore demonstrated,
not inferred only from source. Both diagnostics have all data in the UZE.
Neither is gameplay, SPM lifecycle, IRQ scheduling or physical hardware proof.

Preservation/next actual integration
-----------------------------------
The first full native case run took~12minutes because its API reads every
128KiB byte for every case. It finished normally; no timeout restart or
frozen rebuild. All own jobs terminal before handoff. An externally filling
disk was relieved by deleting ONLY91 regenerable unexecuted167 disassembly/
HEX/EEPROM/superseded-object intermediates (37826649bytes); linked ELF/BIN/
UZE/SYM, inputs, archives, checkpoints and all frozen files retained. Report
is default/layout167/regenerable-cleanup168.json. Disk later freed externally.

NEXT: install these APIs in fresh game profiles, not another replacement
fixed-margin approximation. Transport qualified source origins and header
across SPM; newgame/warp/menu/indoor lifecycle; source cut/dig/door/object
mutation hooks and complete incoming offscreen history. Do not silently treat
untracked canonical status0 data as current. Some owners need real flash
optimization. Protect state/record scratch from music and loaders. Add
BGHIST and extended166 KEYHOLE data INSIDE the one future padded .UZE.
Connect source166 global animation clock/B5GFX and165 private edge cache,
offscreen OBJ qualification,164transient pool/key6/C0 collision/timer223/
status/audio+70tail/source door patches/normal entrance. Freeze fresh game
before earned158 checkpoint/actual SPM/normal-controller progression and
pixels/stack/audio/timing regressions. Then Key Cavern and every later area,
complete newgame-to-ending, menus/durable saves. Physical SD/latency/SPM/
reset/powerloss/EEPROM/video/audio/controllers/long-session validation remains.
