# UzeSpy

UzeSpy is the UzeNet chat/game-setup front-end for Uzebox. This checkpoint
includes the embedded **Radio** tab and a **global ROM updater** under Settings.
Both use the same UzeNet room connection.

- `RADIO_INTEGRATION.md` — radio controls, mixer, UART and SPI layout.
- `GLOBAL_ROM_UPDATER.md` — tunnel-5 official catalog, fixed SD slots and journaled recovery-safe update flow.
- `VALIDATION-20261021.md` — current build, native emulator evidence and hardware-test bundle.

Build from this checkout (kernel defaults to `C:/uzebox-master/kernel`):

```sh
cd client-programs/UzeSpy/default
make clean && make
```

To prepare UzeSpy's installed slot, bootable recovery copy and updater journal after Packrom succeeds:

```sh
make updater-sd
```

The combined build requires at least 128 KiB SPI RAM and an ESP8266 running the
current UzeNet firmware provisioned by UNTool, with a linked device certificate
and saved server tunnel. The account needs Radio and updater permissions.

The updater uses the current 32-bit transfer format, including the complete
8,514,048-byte UN_TOOL.UZE. Radio uses protocol v5. The two feature documents
above describe current behavior; the pass notes below are historical.

## Pass 2 build result and network pump

Measured linked usage from the first AVR build:

```text
Program: 54596 bytes
Data:     3392 bytes
```

The Makefile now runs `tools/verify_sram.py` and requires at least 640 bytes of
linked SRAM headroom. Override only for diagnostics with `make SRAM_RESERVE=...`.

The main wait uses `Uzenet_WaitVsyncPump()` so UART/ESP traffic is serviced
continuously until VSync instead of only once per frame.

## Pass 3 hardware joypad fix

The hardware test exposed that `CONTROLLERS_VSYNC_READ=0` had disabled the
kernel's normal controller scan while UzeSpy still used cached `ReadJoypad(0)`
state. The build now uses `CONTROLLERS_VSYNC_READ=1`, restoring the standard
VSync controller update. Player 1 remains `ReadJoypad(0)`.


## Pass 4 joypad virtual keyboard

The virtual keyboard is now designed for controller-first use. Press `Select` on
text-capable tabs to open it. The key grid is compact QWERTY with no blank
selectable cells, cursor movement wraps at every edge, and holding a D-pad
direction repeats after a short delay.

Joypad shortcuts while the keyboard is open:

```text
D-pad   move selection; hold to repeat
A       type selected key
B       backspace
X       space
Y       one-shot Shift
Start   Enter/send and close keyboard
Select  close keyboard without submitting
```

Caps Lock, Shift, Space, Enter and Backspace also remain selectable in the
bottom key row. Shifted/capital characters are previewed directly on the key
grid. The repeat implementation adds only two bytes of persistent AVR state.

## Pass 5 radio completion

The Radio tab now covers the full server-side station workflow: up to 32
curated name/genre search results, scrolling selection with a position/total
indicator, favorite playback, saving a selected search result, deleting a
selected favorite, pause/resume, stop, current station, ICY metadata, and
jitter-buffer diagnostics.

With the virtual keyboard closed, `X` saves the selected search result or
deletes the selected favorite. A physical keyboard uses `Ctrl+S` and `Ctrl+D`.
Radio commands now change local playback/pause state only after entering the
outgoing queue, while Stop replaces any unsent command so an obsolete Play
cannot start a stream after the local UI has stopped.

The host suite covers the complete radio command workflow, packet-local ADPCM
decode, both 262-sample mixer banks, SPI RAM separation, updater interaction,
and strict `-Werror` syntax checks. The Makefile also supports this repository's `client-programs/UzeSpy` location
and accepts `KERNEL_DIR`/`UZEBOX_ROOT` overrides.

## Network setup and recovery

Network provisioning belongs to **UNTool**. UNTool owns Wi-Fi, the preferred
UzeNet host, the ESP TLS client certificate, automatic SSL connection at boot,
and the persistent/default **9600 baud** UART setting. UzeSpy does not read a
host or eight-digit device code and does not issue `CIPSTART`.

UzeSpy starts at 9600 in the saved transparent TLS connection, verifies the
server with the raw `37`/`38` ping exchange, then sends its certificate-only
Room identity. After the RSVP response (including an unreserved lobby), it uses
guarded `+++` and `UART_CUR=115200`, verifies the new baud and resumes the same
transparent connection with `AT+CIPSEND`. It never writes `UART_DEF`.
Timeouts advance once per video frame while UART traffic is pumped continuously.
See `TLS_SERVER_SELECTION.md` for the complete startup contract.

Run UNTool if Wi-Fi, preferred-server auto-link or certificate provisioning
needs repair. During a healthy session Radio continues to use its tunneled
Ping/PONG liveness traffic.

After each authenticated connection UzeSpy sends one compact updater CHECK for
`UZESPY00` and its compiled build. This feeds the server dashboard's client-build
visibility; if a newer official UzeSpy exists, Settings reports that an update is
available.

The Settings ROM updater uses official Room tunnel 5 and the same catalog
managed by the UzeNet admin website. `make updater-sd` creates `UZESPY.UZE`,
`UZRECOVR.UZE`, and `UZUPD.JRN`; keep all three on the card so an interrupted
install can finish forward without network access.


### Shared official ROM identity

The client uses `uzenet_rom_identity.h` plus `tools/uzenet_rom_metadata.py`.
`official-rom.json` supplies the build number and the compiled UZE carries the
canonical 20-byte `UZROMID1 + Room ID + little-endian build` marker verified by
the server uploader.

## Current local build and connection test

This copy builds from `client-programs/UzeSpy/default` using the adjacent
Uzebox kernel. The custom PCM mixer replaces the stock Track-based music engine;
the Makefile omits that unused C object. Packrom waits for the completed HEX file
and its errors fail the build. The UART mixer preserves its cycle count while
forming transmit addresses without assuming interrupted register r1 is zero.

The local cartridge test uses the real Room and Identity services, a temporary
client certificate/account, and the emulator's normal UART path. It requires
five seconds continuously network-ready at 115200, an open TLS link, no UART
overrun/framing errors, and server identification as UZESPY00/account 1001.
It also verifies that the packaged ROM matches the ELF used for inspection.

```sh
python3 tests/test_local_room.py /path/to/cuzebox /path/to/cuzebox-ex-main
```

Evidence is saved under the server checkout's `build/uzespy-room/`, including
`result.json`, serial trace, server status and `connected.png`. This verifies
local connection; radio/updater services and physical hardware are not covered.

Validated 2026-10-20: `build/uzespy-room/20261020-124211/result.json` in the
server checkout records successful certificate authentication as account 1001,
300 consecutive ready frames, 115200-baud transparent operation and no UART
errors. The screenshot shows `NET online`. Final linked sizes: 59,928 bytes of
program and 3,428 bytes of static SRAM (668 bytes headroom). The Linux/WSL test
used the current emulator; hardware connectivity has not been retested.
