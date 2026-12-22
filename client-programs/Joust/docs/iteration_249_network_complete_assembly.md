# Local build 119: confirmed-step completion in assembly

`tools/native_net_complete_avr.S` implements `JoustNet_Complete`. The production
C body is removed from `joust_net.c` and retained only in
`docs/reference/network_complete.c.txt`. Calls from the tick path now reach the
standalone assembly implementation directly.

The routine gates on STEP, retires the preview queue against the selected
player's confirmed button sample, clears the preview-age status nibble,
increments the 16-bit frame counter and marks the chat stamp. The exported
`joust_network_step_done` NOP stays immediately after those updates and before
name/score/next-phase scheduling. The paired test continues to use this exact
boundary to compare completed game state.

Preview retirement uses constant nibble operations rather than variable shifts.
A disabled prefix stays unchanged; neutral prefixes decrement; missing or
mismatching input disables prediction. A matching queue drops its first nibble
and decrements its count. The Seat query is the existing pure flags-and-one
operation, so it is read directly without a C call. The routine uses only
caller-saved registers and does not create its own stack frame.

Menu-name blanking still calls `JoustNet_Name(0)` and clears exactly 16 bytes of
the returned buffer. Menu option, flags, seat, lives and demo state are read
fresh after that callback. A live player clears the submitted bit; an eligible
dead player queues its score. Other paths tail-call the existing
`JoustNet_CompleteStep` assembly, retaining hash and name-refresh priority.
The C layout checks now also verify the chat-stamp byte's assembly offset.

`tools/check_net_complete_assembly.py` passes 143,360 comparisons against the
independent C notes and existing C preview model. The 8,192 primary cases compare
full game RAM, guarded network/chat/name storage, ordered callback snapshots,
frame/buttons/menu state, score scheduling and caller-register clobbers.
Name callbacks mutate live state and return either half of the guarded name
workspace; step callbacks also mutate state to catch stores after a tail call.

The lightweight sweep checks all 65,536 queue words twice, with matching and
mismatching input. Another 4,096 cases combine all 256 raw button bytes with all
16 queue-head nibbles. The unselected seat receives different input, and the
selected seat alternates. Network/chat/name state is compared on every case;
game RAM and its guards are checked as canaries after the sweep. Full frame-word
wrap and all preview prefixes/counts are included. Tests run in two bounded
emulator batches rather than increasing the runner's cycle limit.

Worst measured fixture cost drops from 629 to 553 cycles; the exhaustive sweep's
maximum drops from 264 to 220. Total assembly cost across the 143,360 cases is
26,337,281 cycles versus 30,550,857 reference cycles. The real step-dispatch
regression passes 393,216 frame/menu/clock cases.

The linked helper shrinks from 326 C bytes to 252 assembly bytes. The complete
program shrinks from 61,396 to 61,308 bytes, recovering 88 bytes and leaving 132
before the audio boundary. Fixed SRAM remains 2,128 bytes, with 56 RAM tiles and
a 176-byte stack reserve. Compatibility ID is 119; the displayed version stays
v1 development. Appended sample audio and all four SD score sectors match
build 118 exactly.

All final emulation uses the user's CUEX at commit
`70a80ad5dff491d4dab2b171fa5c2160883f5085`, with OpenSSL, Timer1 clock and GPIO
enabled. All 9,220 video fields pass with zero source-pixel, sync, cadence,
image-hold or compositor-overrun failures. SPI and synth each independently
verify all 56 tile slots. Worst preparation remains 79,226 cycles and composition
100,945. Attract transitions, SD samples, synthesized fallback and offline build
pass. Paired play matches 138 shared states over 178 steps per console, including
late join, both-seat re-entry, mapped names, prediction RAM/carry isolation and
BACK/QUIT. UART errors are zero and maximum scanline deviation is two cycles.
Peak stack remains 150 bytes, leaving 26 untouched with the explicit 16-byte
guard enforced. Detailed results are recorded in
`default/native/iteration249-verification.json`; ROM, source and logs are in
`default/native/iteration249-build119/`. The finalizer also checks the step-done
marker is a NOP inside the assembly routine.

The target remains a standalone assembly production game and private kernel
with no compiled C. C still remains in the pump, startup/stop, scores, SD/audio
loading, some private kernel utilities and asset/state declarations. The private
UART transport already uses assembly, regardless of its C-like API names.
No shared kernel, shared firmware or production service was changed. Nothing
was published; public build remains 106. Physical hardware was not tested.
