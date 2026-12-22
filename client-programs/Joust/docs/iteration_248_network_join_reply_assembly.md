# Local build 118: join-state replies in assembly

`tools/native_net_join_reply_avr.S` implements `JoustNet_JoinReply`. The C pump
retains its upload/download/commit dispatch gate and calls this helper at the
original position. A true result continues receiving; false breaks the RX loop
after failure cleanup. The removed C body is retained only in
`docs/reference/network_join_reply.c.txt`.

Successful download replies still require 19 bytes and update exactly 16 state
bytes. Contiguous game RAM runs use a live destination pointer rather than
rebuilding it for every byte. No callback changes the cursor during such a run.
At the RAM boundary the helper calls `Cpu_SetCarry`, then reloads cursor and
source bytes for the frame-counter tail. It also reloads cursor before advancing
it by 16, preserving callback changes. Only the carry path saves registers on
the stack; ordinary RAM chunks use caller-saved registers throughout.

Upload acknowledgments still require length 3 and advance the cursor. WAIT
replies accept only status zero and length 3. Other malformed/error replies call
`JoustNet_Fail` and return false. Successful commit preserves the original
length-independent acceptance, resets the preview queue to `0x8000`, clears the
status high nibble and both buttons, selects JWAIT or JGAME from the lobby timer,
and enters NEXT. Presentation remains frozen in the lobby until this commit;
no partially downloaded game state becomes visible.

`tools/check_net_join_reply_assembly.py` passes 12,560 AVR comparisons against
the independent C notes. The primary cases cover all 73 chunk cursors across
phases, status/length classes, callback mutation and both aliased and separate
reply storage. Additional sweeps cover every status and length byte for each
phase and every carry byte with and without callback mutation. Full game RAM,
guarded network/reply storage, return value, mode/buttons/frame/carry, ordered
callback snapshots, caller-register clobbers and the zero register are compared.
Both commit modes and valid WAIT replies are explicitly required. The adjacent
join-request regression also passes all 18,944 comparisons.

Worst fixture cost improves from 727 to 504 cycles, including synthetic callback
work; total measured cost is 2,427,369 assembly versus 2,816,398 reference cycles.
All work stays in the original RX/tick position and existing 16-byte chunk bound.
There is no new deferred heavy tick and the RX budget remains 32.

The assembly helper occupies 206 linked bytes. The C pump shrinks from 1,962 to
1,802 bytes. The whole final program grows from 61,332 to 61,396 bytes, leaving
44 before the audio boundary. This is a speed/assembly conversion that consumes
flash space; SRAM is unchanged at 2,128 fixed bytes, 56 RAM tiles and a 176-byte
stack reserve. The appended sample audio and four writable SD score sectors are
identical to build 117. Compatibility ID is 118; display remains v1 development.

All final emulator checks use the user's CUEX at commit
`70a80ad5dff491d4dab2b171fa5c2160883f5085`, with OpenSSL, Timer1 clock and GPIO
options enabled. The saved CUEX binary matches build 117's verified binary.
All 9,220 video fields pass, with both audio backends independently verifying
all 56 tile slots. Worst preparation is 79,226 cycles and composition 100,945.
Attract transitions, SD sample loading, synthesized fallback and offline build
pass. Paired play matches 138 shared states over 178 steps per console, including
late join, both-seat re-entry, mapped names, prediction RAM/carry isolation and
BACK/QUIT. UART errors are zero and maximum scanline deviation is two cycles.
Peak stack stays at 150 bytes, leaving 26 untouched; the explicit 16-byte guard
is enforced throughout. Detailed results are recorded in
`default/native/iteration248-verification.json`, with ROM, source snapshots and
logs in `default/native/iteration248-build118/`.

The final production target remains standalone assembly with no compiled C,
including the private kernel. Networking dispatch/lifecycle/scores and parts of
startup/SD/audio/kernel utilities still need conversion. Build 118 is one bounded
step toward that target. Shared kernel, shared firmware and production services
were not changed. Nothing was published; public build remains 106. Physical
hardware was not tested.

## Remaining C and completion criteria

Selected linked production C bodies in build 118, checked against source guards
and final ELF symbols (not an exhaustive count, because LTO also inlines code):

| Body | Linked bytes |
| --- | ---: |
| `JoustNet_Pump` | 1,802 |
| `JoustAudio_LoadPack` | 458 |
| `JoustNet_Complete` | 326 |
| `JoustNet_Stop` | 292 |
| `JoustScores_Observe` | 238 |
| `JoustNet_Start` | 172 |

`JoustNet_Complete` is a candidate for the next conversion that may recover
flash; keep its exported step-done marker and compare prediction retirement and
score/name branches independently. The remaining source list also includes C
asset/state declarations and private kernel utilities. These must eventually
move to assembly/data inputs, followed by removal of C translation units from
the production build. Merely linking away C behavior or saving compiler-produced
assembly is insufficient for the standalone-source target. C models/tests and
`.c.txt` notes are independent development references, not production inputs.
