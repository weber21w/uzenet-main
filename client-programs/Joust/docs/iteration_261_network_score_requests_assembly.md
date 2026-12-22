# Local build 131: score request scheduling in assembly

`tools/native_net_score_requests_avr.S` replaces the three score-request blocks
in `JoustNet_Pump`: submission queue, pending submission/top query, and timed row
read. Behavioral C is retained without compilation in
`docs/reference/network_score_requests.c.txt`; the finalizer checks it against
the build-130 source snapshot.

The gates remain sequential. A request callback can change phase and advance
through later blocks during the same call. Each gate reloads phase and transport
busy state. Pending flags are reloaded after an accepted request before clearing
PENDING. Workspace pointers remain captured separately for each original borrow;
metadata can come from a different pointer than the outbound body. The caller's
time sample survives callbacks, while the row gate reads the current started
value and uses unsigned modular age with a 100-tick threshold. Ordinary gameplay
phases return before saving registers. The helper preserves r1 and callee-saved
registers. Private ABI checks cover the wire operations and row phase.

All 466,944 fixture comparisons pass: a mixed 8,192-case full game-RAM check,
all phase/flag pairs, pending/length pairs at each of the three gates, all modular
ages, score low words with both seats, and all frontend/flag pairs. Guarded
workspaces, changing pointers, callback mutation, caller clobbers, zero register,
accept/reject paths and eight-callback sequential chains are checked. Every
batch improves its maximum; the overall fixture maximum drops from 6,665 to
6,613 cycles. Total measured fixture cost is 163,289,113 versus 169,225,120 C
cycles. These are fixture costs, not whole-frame measurements.

Pump shrinks from 1,278 to 970 bytes. The helper is 354 bytes, so the complete
program grows by 46 to 61,246 bytes, leaving 194 before appended audio. Fixed
SRAM remains 2,128 bytes, with 56 RAM tiles and a 176-byte stack reserve. Complete
remains 250 bytes, um_write 40, LocalBegin 42. The 46-byte workspace borrower and
88-byte score converter remain byte-identical at their relocated addresses.
Audio and four SD score sectors match build 130. Compatibility ID is 131;
displayed version remains v1 development.

Verification uses the clean isolated OpenSSL/Timer1/GPIO CUEX build at commit
`70a80ad5dff491d4dab2b171fa5c2160883f5085`, matching remote HEAD. Executable SHA
is `68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
The shared emulator executable, firmware and kernel were not modified. Runtime
ROM tests explicitly enforce a 16-byte guard within the full 176-byte reserve.

All 9,220 video fields pass, including independent source-pixel checks covering
slots 0..55 on both audio backends. Worst preparation is 79,075 cycles and
composition 100,951. Attract, SPI loading, synth fallback, 19 synth effects and
the offline build pass. Peak stack is 150 bytes, leaving 26 untouched.
Paired play matches 138 shared states through 178 steps per seat, checking late
join, both-seat reentry, prediction, mapped names and BACK/QUIT, with zero UART
errors. Physical hardware was not tested.

Build-128 authenticated automatic TLS results remain historical evidence.
Score submission remains unverified because CUEX lacks its score-service adapter
override. The online-leaderboard UI remains disabled. Nothing was published;
public build remains 106. Production C still includes Start/Stop, transport and
dispatch in Pump, score ROW replies, private startup/SD/audio/kernel utilities
and asset/state declarations.

`default/native/iteration261-verification.json` records results and hashes for
every file in `default/native/iteration261-build131/`, including final artifacts,
source snapshots, disassemblies and logs. Credentials are excluded.
