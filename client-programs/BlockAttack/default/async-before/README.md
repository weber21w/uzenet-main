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
- A `W` under the player indicator means the game is waiting for the peer.
- Connection failure or mismatched game state returns to the title with
  `ERROR`. Select UZENET again to reconnect.

Startup uses direct PA7 binary entry, as Columns does. It sends no AT commands,
changes no saved provisioning, and does not flash the module. Disconnect releases
PA7 and pulses ESP reset through PD3.

## Networking

`ba_network.c` uses the shared `custom-firmware/client/un_minimal_avr.S`
client and reliable CHAT service. Its eight-byte game ID is `BLKATK01`,
channel is `0xba`, and matches have two seats. A source/asset/rules fingerprint
separates incompatible builds. Room supplies the shared seed; both consoles
initialize their game before completing the load barrier.

Block Attack retains its deterministic delayed lockstep simulation. Local input
is scheduled six simulation frames ahead (100 ms at 60 Hz). Both wells advance
only when both players' inputs are present and the local input has been retained
for transmission. Up to eight contiguous inputs share a reliable message.
Unlike Columns' independently advancing wells, a delayed peer can pause this
game's simulation. Rendering, input polling and the firmware client stay active.
There is no prediction, rollback, EXCHANGE or REPLAY operation.

State hashes are sent every 60 simulation frames and at the final result.
Conflicting input, invalid messages, future input outside the bounded window,
hash disagreement, or five seconds without peer traffic ends the connection.
The load barrier and outstanding UART commands also have bounded timeouts.
Lost UART replies retry the same command tag without sending a duplicate game
input. Local input cannot be discarded by advancing past an unsent frame.

The private `network_kernel` mixer is copied from ColumnsUzenet and includes
its UART=2 TX pointer fix. The shared Uzebox kernel is not edited. The old,
unused `kernel_patch/videoMode20` import is preserved under
`legacy_kernel/videoMode20`; active builds use `kernel_patch/blockattackMode20`.

## Build and verify (Ubuntu WSL)

```sh
cd /mnt/c/uzenet-master/client-programs/BlockAttack
make                      # default/BlockAttackNet.uze
make offline              # default/BlockAttack.uze, including CPU opponent
make test                 # gameplay regressions and actual firmware endpoint
python3 tools/check_network_avr.py
python3 tools/check_visual.py
python3 tools/check_visual.py BlockAttack
```

Requires AVR GCC/binutils, make, Python 3, and the adjacent `uzebox-master`
checkout. Host endpoint tests also require a C compiler and OpenSSL headers.
Both build profiles accept `UZEBOX_ROOT`, `KERNEL_DIR` and `UZEBIN_DIR`;
the network makefile additionally accepts `UZENET_FIRMWARE`.
Network objects live in `default/net`; offline builds use `default/offline-dep`
instead of imported dependency files pointing to the original checkout.

The paired AVR test uses SFA2's existing private timed-UART emulator fixture
and debug helper. Build `demos/SFA2/tools/check_network_stack.py` first if that
fixture is absent. The visual test uses the adjacent current CUzeboxEX binary
(override `UZEBOX_EMULATOR`) with resident bootloader disabled in its private
test config, so it starts the application directly.

The network ROM uses **61,040 flash bytes and 3,269 static SRAM bytes**;
the offline ROM uses **61,240 flash bytes and 2,867 static SRAM bytes**.
Builds enforce the 61,440-byte application limit and reserve at least 384 bytes
for the stack. The additional 512-byte `.uze` file header occupies no AVR flash.

Host tests cover the original game and lockstep behavior plus the actual
UART-v4 endpoint: matchmaking, load barrier, reliable input batches, a lost
UART reply, malformed messages, unsent-input protection, and timeouts.
The paired AVR fixture compares game state at equal simulation frames under
asymmetric transport stalls and a lost reply, including an authored garbage
attack. Reports are in `default/network-test/results.json` and
`default/visual-test/`. Its radio is serviced at display-frame intervals, so
that fixture measures correctness under congestion rather than real-time
network performance.

Physical consoles, real Wi-Fi and public Room matchmaking remain untested.
Original copyright and license notices are retained. The other imported
README/CHANGELOG/VALIDATION files describe the historical source; this README
documents the active Uzenet port.
