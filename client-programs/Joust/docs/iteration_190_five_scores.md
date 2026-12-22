# Five EEPROM scores and initials: local build 61

One existing Uzebox EEPROM block (ID 0x4a78) now stores five descending entries.
Its 30-byte payload is exactly five six-byte records, with no new block or
persistent RAM allocation. Each record contains the existing three-byte
big-endian packed-BCD score in tens and three native character codes. The final
units zero is supplied when drawing, preserving scores through 9,999,990.
Initials use 0 for space, 1..10 for digits 0..9, and 23..48 for A..Z. These are
font codes, not ASCII. The table remains combined across skill levels and
player counts, matching the previous best-score policy.

The prior three-byte best is recognized by its unwritten initials byte and
retained with AAA initials. Empty/zero runs are ignored. Existing equal scores
remain above a later equal score. Insertion shifts complete six-byte entries,
then updates only changed EEPROM bytes; a new block's ID is written after its
payload. There is no added checksum or transactional journal. If the block is
absent and no free block exists, insertion is rejected without touching another
block. The native scan respects the reserved first EEPROM block.

Qualifying finished local games prompt for three uppercase initials. UP/DOWN
changes the letter or space, LEFT/RIGHT selects the position, A advances and
confirms the third character, and START saves all three. The active entry is
labelled P1/P2 and underlined. A rank mask tracks both local players even when
the second insertion moves the first entry. The ordinary five-row table exits
on any mapped button and stays readable for roughly 8.5..12.8 seconds before
attract play. The timer-rollover edge case is verified explicitly. Re-entry saves only the eliminated seat before its score
is cleared; a late join does not prematurely record the survivor's ongoing run.
Active games, re-entry and UzeNet solo restarts do not stop for initials; those
entries retain P1/P2 labels. No online-profile initials lookup was added.

Load/save/insertion, rank tracking and initials input are standalone AVR
assembly. Their transient cache occupies the first 32 bytes of the existing
sprite-command pool (two-byte EEPROM address plus 30-byte table). The editor
uses the native front end's otherwise idle previous-console-switch bytes at
original addresses 0x57..0x59 for pending ranks, selected rank and cursor, and
menu bytes 0x54..0x56 for the three editable letters. Those meanings are used
only outside gameplay. EEPROM operations leave interrupts running while writes
complete, and no write is performed when simply viewing the table.

To fit the feature, the textured title is encoded losslessly with a byte-indexed
Huffman tree: 1,232 encoded bytes become 874, including its zero pad byte.
The encoder independently verifies decoding before accepting its output.
A standalone AVR decoder and title/border presenter replace the earlier C
path. The existing title state byte also tracks bitmap validity: logo tiles
are retained across ordinary menu/high-score screens and invalidated when
gameplay reuses the tile pool. A rebuild occurs with VRAM already black, so a
screen transition cannot expose a partially decoded logo. Steady title frames
only redraw its map and animated border; the measured background maximum is
19,712 cycles. Original PNG pixels, all colour entries and border timing are
retained. No shared kernel or firmware sources were edited.

The dormant online leaderboard UI had no menu entry. It remains available in
source behind the default-off JOUST_ONLINE_LEADERBOARD_UI compile-time macro,
freeing its display/navigation code for this local table. Automatic online
score submission and networking are retained; firmware/browser/server rollout
for online scores remains separate.

Program: 61,028 bytes, 400 fewer than build 60; 412 application bytes free.
Fixed SRAM: 2,288 bytes; 49 RAM tiles and a 240-byte stack reserve. The existing
single-file UZE remains 185,756 bytes, with the unchanged 123,804-byte sample
pack at offset 61,952. Metadata remains spiram=2, sd=fast. Build 60's lava/base
correction and original 7800 footstep cadence are retained.

Verification passes:
- 96 ranking cases run through the actual AVR EEPROM registers, plus ties,
  zero-score rejection, full EEPROM, legacy migration, maximum score, scratch
  bounds and neighbouring-block preservation.
- Actual-ROM controller tests cover all five displayed scores, BAD initials,
  cursor navigation, both qualifying players, re-entry, late join, reset
  persistence and dismissal with every mapped button on either controller.
  The 48-byte untouched stack guard remains intact.
- Host front-end policy tests pass with and without UzeNet.
- All 14 standard video scenes pass (5,720 fields), plus score fixtures using
  both audio backends and synthesized priority stress (900 fields). DAC/source
  pixels, sync, composition deadlines, image holds and cadence have zero errors.
  Minimum untouched video stack guard: 50 bytes.
- Paired networking passes 105 matching states, 145 steps per peer, a 60-field
  late-join transfer, solo restart, both-seat re-entry and prediction isolation.
  Mixed sample/synth audio passes, UART errors are zero, maximum line deviation
  is two cycles, and the paired stack guard retains 48 bytes.
- All 47 shared kernel source hashes and the appended sample data are unchanged.
  Source provenance and final ROM hashes match their tested artifacts.

Hardware testing is not claimed.
Report: default/native/iteration190-verification.json.
Archive: default/native/iteration190-build61/.
ROM SHA256: c393fb0b10f3ef67f57ce76d4d335b0794d2ebec4bea342e25885d732c985469.
Local only; public UzeNet remains build 59.
