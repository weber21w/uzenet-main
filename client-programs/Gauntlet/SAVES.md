# Three save slots

The normal BL5 cartridge starts with the selected hero's normal health, zero
bombs, and no level picker. Choose UZENET on the player-count screen for online play.

Press **Start** to pause, then **Select** for saves. Choose a slot
with the D-pad, press A/Start to write, or B to return. After character selection,
the LOAD SLOTS screen offers the same slots; B NEW GAME starts without loading. All three slots appear together, each using the player-selection border and
font. Unused slots show EMPTY; valid slots show level, player count (P), and
the first hero's HP and gold. ERROR means neither record passed validation. Successful saves return to the pause screen.

A save restarts its level with the saved hero class, rank, health, treasure,
keys, bombs, upgrades, and the original orb-password clue key. Monsters, collected objects, positions, and temporary
effects restart with the level. Local co-op saves both heroes. Once an online
party is connected, only the host can open the save menu; its checkpoint stores
the level, both hero profiles, and both orb-password clue keys. Network identities
and connections are not stored.

## Resume an online party

1. Both consoles use the same ROM build. On the host, select UZENET and load
   the two-player checkpoint **before the partner starts a game**. The host
   shows WAIT PLAYER and holds the saved party without advancing the world.
2. The partner selects UZENET, chooses any hero, and presses **B NEW GAME**.
   Synchronization restores the checkpoint's second hero, including its saved
   class and inventory; the new character choice does not replace it.
3. Play resumes after both consoles complete the readiness barrier. Press
   Start while waiting to cancel back to the title; the stored slot remains.

A loaded party must become the network host. If it is assigned the guest seat,
ERR LINK PRESS START requires a new attempt with the checkpoint host starting
first. A two-player local save can also be loaded as an online party. Existing
one-player saves keep their normal solo/drop-in behavior. The GSV1 record
format and slot sizes are unchanged.

Development build 7 is published on [uzenet.us](https://uzenet.us/try/).
The [single-file ROM](https://uzenet.us/downloads/gauntlet-development-build7/GAUNT128.UZE)
fixes the post-join preview stack corruption and UART startup race. Four private
paired checkpoint startups pass with both profiles restored. The exact release
also passes focused save, visible-error/retry, and offline checks; see
build/startup-reliability/verification.json. Earlier post-join tests passed
120 matching updates per scenario on the preceding local ROM. Public browser
and physical hardware play remain unverified. An earlier isolated snapshot
integrity rejection has not recurred; its cause remains unresolved.

## Storage and updates

Keep **GAUNT128.UZE** (128K build) or **GAUNT256.UZE** (256K build) in the SD
root. Each cartridge has its own saves. The file contains a 3,072-byte
reserved SAVES.DAT extent, catalog entry 11. It is embedded data, not a loose
file and not AVR program flash. Firmware CRC and size exclude this mutable area.
The release ships with all three slots blank.

Each slot alternates between two 512-byte sectors. Records contain GSV1, slot,
an 8-bit generation, a 22-byte payload, zero padding, and the game's CRC16 at
bytes 510–511. Reads select the newest valid generation; writes preserve the
previous copy and verify the replacement by reading it back. This detects torn
or corrupted sectors, but cannot guarantee recovery from physical SD failure.

BL5 5.0.6+ supplies FAT traversal, SD commands, and CRC primitives. Its write
vectors are reserved RET instructions, so bootfs-io.S implements CMD24's data,
CRC, response, bounded busy wait, and card release. Both SDHC and SDSC addressing
are handled. Only existing reserved sectors are written; no FAT allocation or
directory update is needed. Physical hardware has not yet been tested.

Replacing the UZE also replaces its saves. Keep the old cartridge and migrate
its slots into a newly downloaded cartridge before copying that to the SD card:

```
python tools/save_slots.py old/GAUNT128.UZE downloaded/GAUNT128.UZE merged/GAUNT128.UZE
```

The output directory must exist. The tool refuses to overwrite a file and
changes only the new cartridge's save extent. Local `make` packaging preserves
slots already present in its target UZE; publication must use blank slots.

## Development and verification

`TEST_PRESET=1 UZENET=0` is the tested development configuration for the level
picker, 9999 health, and nine bombs (60,296 flash bytes). The default network
cartridge uses normal progression and 61,440 flash bytes (0 free), with 3,903 static SRAM
bytes and 193 bytes for the stack. TAS builds retain their reference path.
The test preset participates in the network compatibility fingerprint.

The read/seek adapter uses a single inactive-video FATFS workspace. Assembly
helpers rely on its documented layout; reference C remains available. Linker
object selectors use wildcards so a disabled feature cannot pull stale objects
from an earlier build back into the image.

Focused evidence lives under build/saves/: the native and AVR storage fault
suites each cover 12,103 checks, including every torn-sector length, generation
wrap, and single-bit corruption. The real CUzeBox test writes all three slots,
restarts the process, loads through the frontend, checks both local co-op
profiles, and verifies that no bytes outside the save extent changed. It uses
the existing native default/cuzebox (or cuzebox.exe on Windows). No full TAS replay was repeated for this pass.

The modal PAUSE.DAT build intermediate contains three 3,840-byte GPS2
pages: pause, SAVE SLOTS, and LOAD SLOTS. All are embedded in the single
cartridge. The save menu keeps 27 bytes of summaries
on its stack while the SD loader reuses video memory; its native save/load
fixture retains a 57-byte stack guard. Save selection rereads the selected
record with rendering disabled before applying it.

Packaging uses packrom's `dependency=` support to pad the program and append
the asset catalog/payload. Only GAUNT128.UZE is deployed; no separate runtime
data files are needed. Current panel checks and screenshots are under
build/save-slot-panels/ and build/saves/emulator/. Shared checkpoint evidence
is under build/shared-checkpoints/: real BL5 writes and reload, both saved
profiles through the actual AVR snapshot codec, a frozen WAIT PLAYER display,
guest save-menu blocking, cancellation, and barrier release into a confirmed
update. That test supplies transport replies; it does not certify two live
Room peers. Native endpoint tests also cover checkpoint host/receiver recovery,
a wrong-seat rejection, and waiting without solo updates.
