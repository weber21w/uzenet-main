# Local build 120: join-entry validation and setup in assembly

`tools/native_net_join_entry_avr.S` implements `JoustNet_JoinEntry`. The C pump
retains only the WAIT/JOINING dispatch gate and interprets the helper result:
zero falls through to ordinary reply handling, one continues RX, and two breaks
RX after frontend rejection. The removed C validation/setup body is preserved
in `docs/reference/network_join_entry.c.txt`.

The helper accepts only length 4 with entry type 1 or 2. It sets upload/download
phase, clears the transfer cursor, and stores the pump's saved timestamp before
calling `JoustFrontend_JoinPlayer2` for host entry. The entry type is re-read
after those stores, preserving the C behavior even when reply storage aliases a
cursor or timestamp byte. Nothing is read from the reply after the callback.

Successful entry freezes presentation in JLOBBY, preventing partial guest RAM
from reaching rendering. Rejection calls `JoustNet_Fail` and returns the explicit
break result without overwriting failure presentation. Callback changes to
phase, cursor, timestamp and game state are retained. Invalid length/type leaves
all state untouched for the existing ordinary error path; invalid lengths also
short-circuit safely with a null reply pointer. The helper uses only caller-saved
registers and creates no stack frame.

`tools/check_net_join_entry_assembly.py` passes 140,032 independent C/assembly
comparisons. The 8,192 primary cases compare full game RAM, guarded network and
reply storage, three return values, frontend/frame/buttons state and ordered
callback snapshots. Reply pointers include normal RX, separate buffers and
aliases of both cursor and timestamp bytes. Frontend and failure callbacks
mutate state and clobber caller registers to check exact ordering.

The second batch tests all 65,536 timestamp values for both upload and download,
then sweeps every length and type byte. Network/reply state is compared on every
case and game RAM plus guards remain canaries. Both batches keep the emulator's
existing cycle limit. Worst fixture cost improves 405 to 400 cycles; total
measured cost is 19,450,060 assembly versus 19,910,882 reference cycles. Adjacent
join-request and reply regressions pass 18,944 and 12,560 comparisons respectively.

The helper occupies 70 linked bytes; the C pump shrinks from 1,802 to 1,742 bytes.
The final program grows from 61,308 to 61,322 bytes, leaving 118 before the audio
boundary. Fixed SRAM remains 2,128 bytes, with 56 RAM tiles and a 176-byte stack
reserve. Appended sample audio and all four writable SD score sectors match
build 119 exactly. Compatibility ID is 120; display remains v1 development.

## Isolated CUEX verification

Final tests use the user's https://github.com/weber21w/cuzebox-ex at commit
`70a80ad5dff491d4dab2b171fa5c2160883f5085`, with OpenSSL, Timer1 clock and GPIO
options enabled. The isolated build is retained at
`/home/datastream/.local/share/joust-dev/cuex-70a80ad5-ssl`.

The first paired attempt failed before gameplay, before the join-entry helper
could execute. The shared CUEX source was clean at the expected commit, but its
executable hash had changed to
`6097d240cfe9f5123ffdfe480c182e334ec84c160b782292530da49c6049e94f`.
A fresh isolated build with the documented flags reproduced the previously
verified executable hash
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
The same game ROM then connected and entered late join. Final runtime checks
were rerun against that isolated build. The shared executable was not changed.

All 9,220 video fields pass, with zero source-pixel, sync, cadence, image-hold or
compositor-overrun failures. Both audio backends independently verify all 56 tile
slots. Worst preparation is 79,240 cycles and composition 100,952. Attract,
SD sample loading, synthesized fallback and offline build pass. Paired play
matches 138 shared states over 178 steps per console, including late join,
both-seat re-entry, mapped names, prediction RAM/carry isolation and BACK/QUIT.
UART errors are zero and maximum scanline deviation is two cycles. Peak stack
remains 150 bytes, leaving 26 untouched with the explicit 16-byte guard enforced.

Detailed final results are in `default/native/iteration250-verification.json`;
ROM, source snapshots and logs are in `default/native/iteration250-build120/`.
The new CUEX build log is archived and the finalizer checks source commit,
feature flags and executable hash, along with the ROM/HEX/audio/score tail,
stack guard, paired state and pixel checks.

The final production target remains standalone assembly with no compiled C,
including the private kernel. Pump dispatch, lifecycle/score code, startup/SD/
audio loading, private kernel utilities and asset/state declarations still need
conversion. No shared firmware, shared kernel or production service was changed.
Nothing was published; public build remains 106. Physical hardware was not tested.
