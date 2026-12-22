# Local build 121: ordinary room/gameplay replies in assembly

`tools/native_net_room_reply_avr.S` implements `JoustNet_RoomReply`. It handles
room metadata, WAIT-to-RUN, barrier/check/finish acknowledgments, END completion
and ordinary reply errors. The C pump retains the earlier setup/join dispatch,
zero-status WAIT replies and expired END/FINISH special case. The helper returns
zero to break RX after failure, one to continue RX, or two to return the whole
pump after stopping. The old body is noncompiled reference text in
`docs/reference/network_room_reply.c.txt`.

Invalid metadata cannot partially update room state. Score flags are written
before seed loads, preserving the original order even with aliased reply
storage. RUN preserves the high status nibble. An END error with reason 3 stops
normally; other errors preserve failure handling and set the masked reason only
for length 4. Stop and Fail callbacks may change state and clobber every
caller-saved register. The helper creates no local stack frame and does not
access reply data after either callback. The layout checks now also cover the
seed alias and running-status constant.

The independent AVR fixture passes 205,056 comparisons: 8,192 primary cases
compare full game RAM, guarded network/reply storage, callback snapshots and
return values. Three additional binaries sweep every phase/status pair, every
phase/length pair, every seat/player metadata pair and every version byte.
Sweep game RAM remains a canary. The tests include separate and aliased replies,
null-pointer short circuits, callback mutations, register clobbers and r1 zero.
All batches stay within the existing emulator cycle limit.

Worst fixture cost improves from 917 to 914 cycles, including deliberately
expensive callback mutations. Total measured cost falls from 23,845,678 to
23,458,841 cycles. This is not a uniform improvement: the metadata sweep's
maximum is 109 assembly versus 108 C cycles. Adjacent join-entry and join-reply
regressions pass 140,032 and 12,560 comparisons respectively.

The linked helper is 184 bytes. The C pump shrinks from 1,742 to 1,558 bytes;
whole-program code falls from 61,322 to 61,314 bytes, leaving 126 bytes before
the audio boundary. Fixed SRAM is 2,128 bytes, with 56 RAM tiles and a 176-byte
stack reserve. Compatibility ID is 121; display remains v1 development. The
packaged audio and four SD score sectors match build 120 exactly.

The user's CUEX remote HEAD remains
`70a80ad5dff491d4dab2b171fa5c2160883f5085`. Tests use the clean isolated OpenSSL,
Timer1 and GPIO build at `/home/datastream/.local/share/joust-dev/cuex-70a80ad5-ssl`;
its executable SHA-256 remains
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
All ROM tests explicitly enforce a 16-byte stack guard. The shared emulator
executable was not rebuilt.

All 9,220 video fields pass, including independent source-pixel checks of every
RAM tile slot for SPI and synthesized audio. Worst preparation is 79,236 cycles
and composition 100,954. Attract, SD sample loading, synthesized fallback and
offline build pass. Peak stack is 150 bytes, leaving 26 untouched.

Paired play matches 138 shared states over 178 steps per console, including
late join, both-seat re-entry, mapped names, prediction RAM/carry isolation and
BACK/QUIT. UART errors are zero; maximum scanline deviation is two cycles. Six
injected UART END cases verify normal completion, peer-closed completion, both
expired END/FINISH paths and preserved gameplay/ordinary END errors. Their
stack guards pass with all 176 bytes reserved. Final results and the ROM hash are in
`default/native/iteration251-verification.json`. The archive
`default/native/iteration251-build121/` retains ROM/ELF/HEX/map, source snapshots,
logs and comparison reports; its manifest covers every archived file.

The production goal remains standalone assembly with no compiled C. Pump
transport/dispatch, lifecycle/score code, startup/SD/audio loading, private
kernel utilities and asset/state declarations still require conversion. No
shared firmware, shared kernel or production service was changed. Nothing was
published; public build remains 106. Physical hardware was not tested.
