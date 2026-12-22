# Local build 112: network setup replies in assembly

`tools/native_net_setup_reply_avr.S` handles capability/format negotiation,
compact status updates, and both player-name replies. The networking pump calls
it at the original dispatch position. Receive budgets, timeout handling and
frame scheduling are unchanged. The rest of the pump remains C.

The helper preserves validation and failure ordering. Compact status and reason
are stored before a failed status invokes the existing failure backend. Names
remain eight bytes padded with spaces; absent-name replies remain accepted as
status 0 with length 3, or error 16 with length 4 and code 3. Name length and
player count are read again after the name callback, matching the C behavior.
Normal AVR register preservation and the zero-register invariant are retained.

The existing failure backend is exported as `JoustNet_Fail`, preserving its
body. The retained C handler is selected with `JOUST_C_NET_SETUP_REFERENCE` for
comparison tests and on non-AVR hosts. Compile-time checks bind assembly offsets,
phases and wire constants to the C definitions.

The standalone helper occupies 316 bytes. Outlining the handlers and retaining
the C dispatch grows the linked program by 96 bytes, from 61,266 to 61,362,
leaving 78 application flash bytes free. There is no additional persistent RAM:
56 RAM tiles, 2,128 fixed SRAM bytes and 176 stack bytes remain. Appended sample
audio and SD score sectors are unchanged.

`tools/check_net_setup_reply_assembly.py` passes 16,384 AVR comparisons against
the retained C model. It compares all game RAM, all networking state, guarded
packet/name storage, callback arguments/order and the zero register. Cases cover
invalid packets, failed status updates, absent names and unknown phases. Callback
stubs clobber caller registers and sometimes mutate the live name length and
player count. The worst reference case improves from 548 to 504 cycles; these
figures include synthetic callback work.

All 9,220 video fields pass with no source-pixel, sync, cadence, image-hold
or compositor-overrun failures. Both audio backends verify all 56 tile slots.
Worst preparation is 79,235 cycles and composition is 100,947. Actual-ROM
attract, SPI audio loading, synthesized fallback and the offline build pass.
Peak stack is 150 bytes, leaving 26 untouched. Paired play matches 138 completed
states at 178 steps per peer, including late join, both-seat re-entry, prediction
isolation and BACK/QUIT. It reports zero UART errors and a maximum two-cycle
scanline deviation.

Runtime verification and archived evidence are recorded in
`default/native/iteration242-verification.json` and
`default/native/iteration242-build112`. This is local build 112; published build
remains 106. Shared kernel and firmware are untouched. Physical hardware has
not been tested in this iteration.
