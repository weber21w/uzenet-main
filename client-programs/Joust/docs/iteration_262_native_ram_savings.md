# Local build 132: sixteen bytes of SRAM recovered

The native game-state block shrinks from 1,165 to 1,149 bytes. Fourteen bytes
at original addresses 0x2200..0x220d belonged to the old title-border animation.
Production title rendering already reads ROM border data and uses the existing
LeftFlameAnimationIndex; it does not use these bytes. Removing them requires no
new bit packing, scratch storage or per-access unpacking. Two trailing padding
bytes are also removed. The 25 packed object-flag bytes and five remaining pad
bytes retain exact 16-byte Room packets: state plus carry plus frame is now
1,152 bytes instead of 1,168. Compatibility ID advances to 132.

The new native layout is `include/joust7800_native_ram_layout.h`.
JOUST_TRIM_TITLE_RAM selects it for AVR native video, and generated video_config.h
selects it for the host scanout harness. The portable reference frontend still
uses the old packed layout, since its title implementation still owns those
addresses. The original representation is retained without compilation in
`docs/reference/native_title_ram_layout.h.txt`. All retained original-address
aliases stay intact; offsets after the deleted region move down 14 bytes.
Packed flags now start at 1119. Python decoding explicitly supports both maps.

Fixed SRAM drops from 2,128 to 2,112 bytes. The 56 tiles still occupy 1,792 bytes;
stack availability rises from 176 to 192 bytes. The required stack reserve is
still 176 bytes and every runtime ROM test explicitly uses a 16-byte guard.
Peak measured stack is 150 bytes, now leaving 42 untouched. Flash remains
61,246 bytes, with 194 free before the audio boundary. The single-file UZE is
187,904 bytes; appended audio and all four SD score sectors match build 131.
No shared firmware, shared kernel or emulator executable was modified.

Verification compares 96 deterministic states through four actual AVR Frame
updates each against build 131. All 1,199 retained canonical bytes and the game
carry match across 384 updates. Removed title bytes are the only excluded
canonical addresses. Both ROMs have stack guards. Portable packed/unpacked
parity also passes 19,200 frames. The relocated packed fields pass 49,920 cases
plus 2,624 scenery reads. The encoded flag accessor passes 503,552 cases across
25 valid object slots, preserving neighboring bits, guards and r1. The old
fixture's accesses to slots 25..31 described padding rather than game objects;
those are excluded from the updated encoded-access fixture. The older field
fixture also now links the existing assembly encoded accessor explicitly.

All 9,220 video fields pass, including independent source-pixel checks covering
every RAM tile slot on both audio backends. Worst preparation remains 79,075
cycles and composition 100,951. Attract and offline builds pass. Paired play
checks late join, prediction, both-seat reentry, mapped names and BACK/QUIT.

Sound continues without SPI RAM. Explicit no-SPI boots with and without resident
BL5 select backend 2 and play synthesized effects. All 19 recipes are checked
on both channels using actual audio-scope samples, including non-silence and
stop-to-silence checks. SPI-loaded samples remain backend 1 when available.
The fixture now derives pitch-cursor addresses from the active packed layout
instead of the older unpacked map. Physical hardware has not been tested.

Verification uses the clean isolated OpenSSL/Timer1/GPIO CUEX build at commit
`70a80ad5dff491d4dab2b171fa5c2160883f5085`, checked against remote HEAD, binary
SHA `68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
Build-128 authenticated automatic TLS results remain historical evidence.
Score submission remains unverified because CUEX lacks its score-service adapter
override. Production C conversion remains ongoing. Nothing was published;
public build remains 106.

`default/native/iteration262-verification.json` records the results and hashes
for every file in `default/native/iteration262-build132/`. The archive includes
final artifacts, source snapshots, parity results, audio scopes and logs.
Credentials are excluded.
