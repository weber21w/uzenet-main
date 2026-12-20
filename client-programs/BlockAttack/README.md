# Block Attack Uzenet

Development copy of `C:/uzebox-master/demos/BlockAttack`, imported October 22,
2026. All 409 original files were verified byte-for-byte before editing. The
original game directory and ColumnsUzenet are unchanged.

## Play

Use **`default/BlockAttackNet.uze`** on both consoles. It offers local VERSUS
and UZENET. The separate **`default/BlockAttack.uze`** retains SINGLE and its
CPU difficulty levels. The network ROM omits the CPU player to fit the AVR
flash budget, while retaining the original graphics, music, mouse support,
garbage rules, and independent scrolling wells.

The hardware setup matches `../ColumnsUzenet`: custom UART-v4 firmware,
provisioned Wi-Fi and a saved Room connection, with the ESP already at
**115200 baud, 8N1**. PA7 connects to ESP GPIO0; PD3 connects to ESP reset.
Select **UZENET** on both consoles. One identical ROM handles both seats;
matchmaking assigns P1 (left) or P2 (right), shown at the bottom of the center
column. Both screens keep the same well order. Each console uses its primary
controller or supported mouse for its assigned player.

- B or SELECT cancels matchmaking.
- START+SELECT disconnects during a match.
- START or B returns to the title after the result animation.
- A `W` under the player indicator means loading or final-result confirmation is pending.
- Connection failure or mismatched game state returns to the title with
  `ERROR`. Select UZENET again to reconnect.

Startup uses direct PA7 binary entry, as Columns does. It sends no AT commands,
changes no saved provisioning, and does not flash the module. Disconnect sends
the binary session EXIT to release the Room lease, drains replies for at most
15 fields, disables UART transmission, releases PA7 and pulses ESP reset through PD3.

## Networking

`ba_network.c` uses the shared `custom-firmware/client/un_minimal_avr.S`
client with independent INPUT_SEND/INPUT_READ operations (32/33). Its eight-byte
game ID is `BLKATK01`, and matches have two seats with three-byte samples.
A source/asset/rules fingerprint separates incompatible builds. Room supplies
the shared seed; both consoles initialize the game before the loading barrier.
This ROM requires updated firmware/emulator endpoints, Room and browser gateway
supporting these operations and profile-6 widths 3/4.

Each console advances its own board and applies cursor/swap/raise input locally.
Every captured owner record is submitted individually, without a batch-fill
wait or a peer acknowledgement prerequisite. Its UART reply also returns one
already available remote record when possible; it never waits for one. The opponent's board replays
received records, catching up by at most two ticks per display update. The
endpoint's 64-frame recovery window retains input until it is safe to release;
retries repair loss without preventing submission of newer input. Network
latency delays the opponent display and incoming attacks, not local movement.

Outgoing garbage retains its 150-frame attack/telegraph/drop pipeline. Mature
attacks enter ordered recipient queues. The recipient accepts one attack only
when its board can receive it and records that decision on its own timeline.
The other console verifies the earned attack and applies it at that same owner
tick. Normal and gray garbage, busy-board deferral, HUD counters and warning
icons are preserved. Each board has its own existing gameplay RNG state.

Every eighth record and each final record carries a 16-bit owner-state
fingerprint, excluding cosmetic pop buffers. Intermediate records are sent
immediately with a zero fingerprint field.
The final result waits for both owners' final records; independent losses give
a draw. Identical repeated packets are harmless; conflicts, sequence gaps,
invalid attacks, state disagreement and bounded queue overflow end the match
with an error. There is no prediction, rollback, EXCHANGE or REPLAY operation.

The local queue holds 128 ticks plus one submitting record; the remote queue holds
64 ticks. Sustained congestion that exhausts these queues ends the connection
instead of freezing local input or discarding actions. UART replies retry the
same tag. Entry, loading and peer silence have bounded timeouts. Disconnect
releases PA7 and explicitly restores ESP reset high before another match.
Both players must use matching ROMs; incompatible source/rules fingerprints do not pair.

Each UART sample contains a record byte and little-endian 16-bit fingerprint.
The transport carries the full 32-bit frame number. The game uses its low 16
bits for bounded local queue comparisons.
Input bits 0–5 are left/right/up/down/swap/raise and bit 6 records accepted
garbage. Bit 7 marks a final record; its bit 6 indicates loss and bits 0–5 must
be zero. Sequence numbers wrap at 65,536 with bounded modular comparisons.

The private `network_kernel` mixer is copied from ColumnsUzenet and includes
its UART=2 TX pointer fix. The shared Uzebox kernel is not edited. Active builds
use `kernel_patch/blockattackMode20`. Obsolete video-mode drafts and duplicate
historical notes were moved out of this copy; the originals also remain in
`C:/uzebox-master/demos/BlockAttack`.

## Build and verify (Ubuntu WSL)

```sh
cd /mnt/c/uzenet-master/client-programs/BlockAttack
make                      # default/BlockAttackNet.uze
make offline              # default/BlockAttack.uze, including CPU opponent
make test                 # gameplay regressions and actual firmware endpoint
python3 tools/check_uzenet_local.py
python3 tools/check_visual.py
python3 tools/check_visual.py BlockAttack
```

Requires AVR GCC/binutils, make, Python 3.9 or newer, and the adjacent `uzebox-master`
checkout. Host endpoint tests also require a C compiler and OpenSSL headers.
Both build profiles accept `UZEBOX_ROOT`, `KERNEL_DIR` and `UZEBIN_DIR`;
the network makefile additionally accepts `UZENET_FIRMWARE`.
Network objects live in `default/net`; offline builds use `default/offline-dep`
instead of imported dependency files pointing to the original checkout.

The paired AVR test launches an isolated real Room TLS/UDP server with temporary
test identities and two native CUzeboxEX instances. Set `CUZEBOX` to an emulator
with custom firmware UART-v4 support. It measures local cursor response, pauses
one peer while checking that the other continues, checks replay fingerprints,
and reconnects both consoles. No production account is required. Visual checks
accept `UZEBOX_EMULATOR` and use an isolated configuration.

The network ROM uses **61,296 flash bytes and 3,385 static SRAM bytes**;
the offline ROM uses **60,954 flash bytes and 2,867 static SRAM bytes**.
Builds enforce the 61,440-byte application limit and reserve at least 384 bytes
for the stack. The additional 512-byte `.uze` file header occupies no AVR flash.

Host checks cover the original game and legacy cable lockstep, plus independent
owner timelines, delayed normal/gray garbage, both winners and draws, duplicate
and conflicting packets, sequence wrap, corruption, bounded queues, and lost
UART replies through the real firmware endpoint. The asynchronous gameplay
fixture compares 6,635 owner states under half-second radio outages, while the
local board advances each field. Transport checks cross two 16-bit sequence
wraps and include encrypted relay traffic with delay, jitter, packet loss and
one deliberately lost UART reply. These simulated measurements are not WAN
or physical-hardware latency measurements. Current logs are saved in
`default/latency-network-tests.log` and `default/latency-local-room.log`.
The paired AVR run verified over 1,200 owner records on each side, one-field
local input response, 30 local updates during a paused peer, and rematching.
The measured untouched stack margin was 256 bytes on each emulator.
Original copyright and license notices are retained. The imported README files
describe the historical source; this README documents the active Uzenet port.
`default/release-build2` preserves the published release and verification records;
`default/async-before` preserves the earlier source snapshot for rollback.

The October 31 cleanup moved obsolete imports, build intermediates and stale
logs to `C:/uzenet-master/build/cleanup-archives/BlockAttack-20261031`.
Its `manifest.json` records original and archive paths for recovery. Current
ROMs, ELF/debug files, assets, tests, release records and timing investigations
remain in the project.
