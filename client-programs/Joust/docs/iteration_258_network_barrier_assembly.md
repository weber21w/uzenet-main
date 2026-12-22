# Local build 128: barrier gates and workspace aliases in assembly

`tools/native_net_barrier_avr.S` implements JoustNet_Begin and JoustNet_End with
no local stack. Begin requires ROOM and idle, clears both local buttons, writes
barrier argument one, and tail-calls Request. End requires only idle and submits
barrier argument two in FINISH phase. It still waits for both applications to
consume the terminal grant; it does not substitute a direct END command. Failed
gates tail-call Fail. The request's boolean result is ignored as before.
The retained C is `docs/reference/network_barrier_gates.c.txt`.

Both gates inline the pending-OR-length predicate instead of calling the C idle
helper. They share request/failure tails. The linked code keeps the chained
button assignment's second-byte-then-first-byte order before publishing the
request argument. There are no callbacks inside the idle predicate; all request
and failure callback mutations remain visible after return.

JoustNet_Workspace and JoustScores_Data are now function aliases defined in the
same assembly object as JoustBorrowWorkspace. Both names have exactly the
borrower's address, with no forwarding body, jump or additional stack. All 46
borrower bytes match build 127. Its detach/limit behavior is unchanged. The old
C forwarding notes are retained in `docs/reference/network_workspace.c.txt`.
Each previous out-of-line Workspace forwarding jump is removed from execution.

The barrier fixture passes 270,336 comparisons: 8,192 primary cases compare full
game RAM, guarded network and button storage, phase and callback snapshots.
Request/Fail callbacks mutate state and clobber caller registers. Eight sweeps
cover all pending/length pairs and all phase/button-byte pairs for both gates;
the sweep game RAM stays a canary. Tests verify exactly one callback, correct
arguments, ignored request results and r1 preservation. The primary mutation
cases reset full game state between versions; sweeps do not mutate that canary.
Both versions use the same assembly invocation wrapper for cycle measurement.

Worst fixture cost falls from 832 to 821 cycles, including adversarial callbacks;
total cost falls from 31,503,148 to 29,146,156. Every batch has a non-increasing
maximum. The separate renderer/control fixture passes 290,816 cases across online
and offline profiles. The online profile checks alias address equality and calls
both aliases across all raw tile-limit values while verifying VRAM, sprite pixels
and guards. That established fixture deliberately retains its 54-tile constants;
production's 56 slots are independently checked by both video backends.

Begin occupies 34 bytes and End, including the shared tails, 28: 62 combined,
versus 68 bytes of C. Removing the four-byte C workspace wrapper makes the final
program 61,208 bytes, 10 fewer than build 127, leaving 232 before the audio
boundary. The pump remains 1,278 bytes; Complete remains 250. Fixed SRAM stays
2,128 bytes, with 56 RAM tiles and a 176-byte stack reserve. Audio and all four
SD score sectors match build 127 exactly. Compatibility ID is 128; display stays
v1 development.

CUEX remote HEAD is still `70a80ad5dff491d4dab2b171fa5c2160883f5085`. All emulator
verification uses the clean isolated OpenSSL, Timer1 and GPIO build at
`/home/datastream/.local/share/joust-dev/cuex-70a80ad5-ssl`, binary SHA
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
The shared executable was not rebuilt. Runtime ROM tests explicitly enforce a
16-byte guard with all 176 bytes reserved.

All 9,220 video fields pass with zero source-pixel mismatches and both backends
covering all 56 slots. Worst preparation remains 79,075 cycles and composition
100,951. Attract, SPI loading, synth fallback, 19 synth effects and offline build
pass. Peak stack remains 150 bytes, leaving 26 untouched. Physical hardware was
not tested.

Paired play matches 138 shared states through 178 steps per seat. Late join
preserves host progress; both-seat reentry, prediction, mapped names and BACK/QUIT
pass. UART checks report zero errors and maximum line deviation of two.

## Development identity and live automatic TLS

The user approved local handling of a UzeNet development certificate despite the
unavailable aws-secrets-manager skill. The existing CUEX 4 identity was downloaded
from the signed-in account page. No identity was revoked or replaced. The ZIP
and extracted credentials remain outside the repository; private directories are
0700 and credential/config files 0600. No private key enters evidence archives.

The persistent isolated profile is
`/home/datastream/.local/share/joust-dev/live-uzenet/player-4.cfg`; the launcher is
`/home/datastream/.local/share/joust-dev/live-uzenet/run-joust.sh`. It copies the
latest packaged ROM into the private runtime directory before launching CUEX.
The profile uses UART-v4, 115200 baud for this game's current transport, saved SSL
to `uzenet.us:34567`, SNI `uzenet.us`, PKI/CA slot 4 and mutual authentication mode
3. Server CA and hostname verification remain enabled. This configures the
emulated ESP; no physical ESP module was flashed or provisioned.

`tools/check_uzenet_autotls.py` checks the client key/certificate match and verifies
a TLS connection plus authenticated LINK_PONG from UzeNet. It then boots the
actual ROM twice with the saved emulator config, a 16-byte stack guard, and no
game input. Both boots open SSL link 0 and enter transparent mode automatically,
with zero UART errors and the title remaining outside matchmaking. Each reaches
the checked state after 180 fields; stack use is 65 bytes, leaving 111 untouched.
The sanitized result is `default/native/auto-tls128.json`.

No public room or score was created. Authenticated connectivity is now verified
against the live service, but score submission remains unverified: CUEX's current
UART-v4 adapter still has no override for the weak ue_scores hook, whose zero
return produces UE_BAD_REQUEST. A certificate cannot implement that missing
bridge. The earlier private-service attempt and source proof remain archived;
the unsupported score test was not repeated. Future adapter work must use the
user's current CUEX fork and review the old fixture before porting it.

Final results are `default/native/iteration258-verification.json`; the archive
`default/native/iteration258-build128/` retains the ROM, ELF, HEX, map, source
snapshots, comparisons, pixel/timing evidence, sanitized TLS results and hashes
for every archived file. No shared firmware or kernel was changed. Nothing was
published; the public build remains 106. Production C remains in pump dispatch,
ROW replies, score scheduling/lifecycle, startup/SD/audio loading, private kernel
utilities and asset/state declarations.
