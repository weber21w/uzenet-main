# Local build 117: join-state request scheduler in assembly

`tools/native_net_join_request_avr.S` implements `JoustNet_JoinRequest`, called
at the original final scheduling position in `JoustNet_Pump`, immediately after
`JoustNet_PollRequests`. The production C block is removed; its build-116 behavior
is preserved in `docs/reference/network_join_request.c.txt`.

The helper gates on upload/download/commit phase and both pending reply and TX
length. It sends the existing 16-byte chunks, reading game RAM and then CPU carry
and the two-byte network frame counter. Upload still borrows the frozen lobby's
workspace until reply and TX complete. Download and final commit use the existing
request buffer. The transfer-wide application timestamp is restored after every
submission, including rejection. The helper does not change presentation gating
or reply processing, so partial downloaded game RAM remains hidden.

Workspace selection precedes its callback, while cursor, upload decision and
submitted phase follow live state afterward. Each loop iteration reloads cursor;
carry callbacks cannot leave the next byte using a stale value. These details
match the original C even under the adversarial fixture callbacks.

The linked helper is 222 bytes. `JoustNet_Pump` shrinks from 2,196 to 1,962 bytes;
the final program shrinks from 61,342 to 61,332 bytes, leaving 108 before the
audio boundary. The build compatibility ID is 117; the displayed version remains
v1 development. Fixed SRAM stays 2,128 bytes, with 56 RAM tiles and 176 stack bytes.
Appended sample audio and the four SD score sectors match build 116 exactly.

`tools/check_net_join_request_assembly.py` passes 18,944 comparisons against the
independent C notes. It covers all 73 chunks plus the commit cursor, all relevant
and unrelated phases, independent pending/TX busy states, accepted and rejected
requests, both workspace positions, callback changes to phase/cursor/deadline/
frame, caller-register clobbers and the zero register. Full game RAM and guarded
network/workspace memory and ordered callback snapshots are compared. Both CPU carry
values (zero and one) are exercised. Worst fixture cost, including callbacks, improves
2,103 to 2,030 cycles; total measured assembly cost is 2,975,652 versus 3,708,424
reference cycles. The prior 16,384 setup-request/config comparisons also pass.

All 9,220 video fields pass with zero source-pixel, sync, cadence, image-hold
or compositor-overrun failures. SPI and synthesized audio each independently
verify all 56 tile slots. Worst preparation remains 79,234 cycles and composition
100,954. Attract transitions, SD sample loading, synthesized fallback and the
offline build pass. Paired play matches 138 shared states over 178 steps per peer,
including late join, both-seat re-entry, mapped names, prediction RAM/carry
isolation and BACK/QUIT. UART errors are zero and maximum scanline deviation is
two cycles. Peak stack remains 150 bytes, leaving 26 untouched with the explicit
16-byte guard enforced.

## Linux and CUEX

The transferred build 116 was reproduced byte for byte using AVR GCC 7.3.0 and
a local PackROM copy before converting the scheduler. Per the user's instruction,
all final emulator verification uses https://github.com/weber21w/cuzebox-ex at
commit `70a80ad5dff491d4dab2b171fa5c2160883f5085`.

Build CUEX with `FLAG_OPENSSL=1` for authenticated local Room/Identity tests.
Its default disables OpenSSL: the initial paired run then failed before gameplay
in both builds 116 and 117. Enabling TLS fixes that environment issue. The room
test's older audit compatibility shim now checks whether the newer CUEX helper
already includes `uzenet-audit/native.c`, avoiding a duplicate link. No shared
server, firmware or kernel was modified. Headless compositor fixtures explicitly
enable CUEX's Timer1 clock and GPIO options, matching its native build.

The verification report and source/log/ROM archive are
`default/native/iteration247-verification.json` and
`default/native/iteration247-build117/`. The finalizer accepts explicit CUEX and
shared-kernel paths rather than the old Windows/WSL audit paths. Consult the
report for video, paired-state, runtime audio, attract and stack measurements.
The emulator checkout and AVR tools are retained outside `/tmp`; see HANDOFF.md.
This build is local only. Published build remains 106. Physical hardware has not
been tested.
