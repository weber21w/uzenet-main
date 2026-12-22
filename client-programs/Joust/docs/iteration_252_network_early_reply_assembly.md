# Local build 122: early WAIT and expired replies in assembly

`tools/native_net_early_reply_avr.S` implements `JoustNet_EarlyReply`, replacing
the C pump's early zero-status WAIT acknowledgments and expired END/FINISH
handling. The original body is retained only as noncompiled reference text in
`docs/reference/network_early_reply.c.txt`.

The helper returns zero for unhandled replies, one to continue receiving, and
two to return from the entire pump after Stop. A length-3 zero-status reply
moves WAITING to STATUS_LOBBY, WAIT to STATUS_INPUT and CHECK to HASH; BARRIER,
FINISH and END continue receiving without a phase change. An END/FINISH error
reply stops only for length 4 and reason 9. Every other reply falls through to
the existing join and ordinary handlers, in their original order.

Only the expired case reads reply storage. Other cases safely short-circuit
with a null pointer. Stop can change phase and game/network state and clobber
all caller-saved registers; the helper still returns the explicit pump-return
result without further state access. It uses only caller-saved registers and
has no local stack frame. The error-status branch comes first to reduce the
worst Stop path while keeping the worst zero-status path below the reference.

The AVR fixture passes 204,800 independent C comparisons. Its 8,192 primary
cases compare full game RAM, guarded network/reply storage, callback snapshots
and all three results, with aliased replies, null short circuits, callback
mutations and caller-register clobbers. Three additional binaries sweep all
phase/status pairs, phase/length pairs and phase/reason pairs. Network/reply
state is compared in every case and game RAM remains a canary in the sweeps.
All binaries stay within the existing emulator cycle limit.

Every batch improves its worst measured fixture cost by one cycle: 907 to 906,
38 to 37, 46 to 45 and 100 to 99. The first includes deliberately expensive Stop
callback mutations; these are fixture costs, not complete pump or frame costs.
Total measured cost falls from 6,781,271 to 6,024,291 cycles. Adjacent ordinary
room-reply and join-entry regressions pass 205,056 and 140,032 cases.

The helper occupies 90 bytes. The C pump shrinks from 1,558 to 1,476 bytes. The
final program grows from 61,314 to 61,320 bytes, leaving 120 before the audio
boundary. Fixed SRAM remains 2,128 bytes, with 56 RAM tiles and a 176-byte stack
reserve. The packaged sample audio and four SD score sectors match build 121
exactly. Compatibility ID is 122; displayed version remains v1 development.

The user's CUEX remote HEAD remains
`70a80ad5dff491d4dab2b171fa5c2160883f5085`. Tests use the clean isolated OpenSSL,
Timer1 and GPIO build at `/home/datastream/.local/share/joust-dev/cuex-70a80ad5-ssl`;
its executable SHA-256 remains
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
The shared emulator executable was not rebuilt. Every ROM test uses an explicit
16-byte guard with all 176 stack bytes reserved.

All 9,220 video fields pass, including independent source-pixel verification of
all 56 RAM tile slots for both audio backends. Worst preparation is 79,220 cycles
and composition 100,952. Six injected END cases pass, including expired END and
FINISH and preserved ordinary errors. Attract mode, SD sample loading, synthesized fallback
and offline build pass. Peak stack remains 150 bytes, leaving 26 untouched.

Paired play matches 138 shared states over 178 steps per console, including
late join, both-seat re-entry, mapped names, prediction RAM/carry isolation and
BACK/QUIT. UART errors are zero; maximum scanline deviation is two cycles.
Attract mode confirms two moving AI players, wave 20, both exit paths and
untouched SD/EEPROM. Final runtime results and the ROM hash are in
`default/native/iteration252-verification.json`. The archive
`default/native/iteration252-build122/` retains ROM/ELF/HEX/map, source snapshots,
logs and comparison reports; its manifest covers every archived file.

The production target remains standalone assembly with no compiled C. The pump
still contains UART transport control, chat/score dispatch, setup/join gates,
score replies and score request scheduling. Lifecycle/score code, startup/SD/
audio loading, private kernel utilities and asset/state declarations also need
conversion. No shared firmware, shared kernel or production service was changed.
Nothing was published; public build remains 106. Physical hardware was not tested.
