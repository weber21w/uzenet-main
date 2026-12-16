# UzeWormhole for Uzebox with 128 KiB SPI RAM

A controller-operated Magic Wormhole file-transfer client for Uzebox. The AVR
performs SPAKE2, encryption, authentication and file hashing. The ESP8266
supplies Wi-Fi and TCP/TLS; the SPI RAM holds larger messages and records.

**Use the normal desktop `wormhole` command. No desktop launcher or special
chunk-size/listener flags are needed.** Host interoperability and AVR instruction
tests pass. Physical ESP/SD end-to-end testing remains outstanding.

## Build and deploy

From `client-programs/WormHole/` with a sibling `uzebox-master` checkout,
or from `demos/WormHole/` inside an Uzebox checkout:

```sh
make
```

To select another Uzebox kernel/tools checkout:

```sh
make UZEBOX_ROOT=/absolute/path/to/uzebox-master
```

Copy **only `default/WormHole.uze`** to the SD card and launch it. This is a
single padded UZE with its data payload appended using packrom `dependency=`.
It advertises two 64 KiB SPI RAM banks in its header. No separate runtime data
files are required. Files you send or receive are ordinary user data.

A 128 KiB SPI RAM expansion is required. Startup initializes the SD card first
on the shared SPI bus, probes the RAM, selects sequential mode and checks its
mode register. A missing card or RAM produces a visible error and retry screen.
The normal PA4 RAM chip select and PD6 SD chip select are used.

The build generates private copies of the kernel entropy assembly, SD driver
and FatFs allocator. It adds the 32-byte startup entropy pool and SD timeout hook, sets a
224 kHz SD initialization clock, and corrects the stock SD shutdown masks.
Shared kernel and emulator sources are not modified.

## Desktop commands and controls

To send a desktop file to the Uzebox:

```sh
wormhole send GAME.UZE
```

Choose **B: Receive** on the Uzebox, enter the desktop code, and press Start.
Left/right chooses a character, A appends it, B erases it, and Y returns.

To send an SD file to the desktop:

1. Choose **A: Send** on the Uzebox.
2. Up/down selects a root-directory file; A or Start sends, B returns.
3. Enter the displayed code in lowercase on the desktop:

```sh
wormhole receive 17-a3-f4
```

The TV font displays uppercase letters, but Wormhole codes use lowercase.
B cancels while waiting for the peer. PAKE runs on the AVR and can take a few
minutes; allow it to finish. The startup entropy collector adds about two
seconds before the menu.

Received data goes into the first unused `RECV000.UZE` through `RECV999.UZE`
in the SD root. Existing files are never overwritten. Desktop filenames,
including long and Unicode names, are not used as local paths. All received
files use the generated `.UZE` extension. Sending uses existing FAT 8.3 root
filenames. Directory and text-message transfers are not supported.

Contiguous receive is **ON by default**. Press **X** on the main menu to toggle
it for subsequent receives; restarting the ROM restores ON. Before reading
file data, the receiver reserves one contiguous FAT cluster chain large enough
for the advertised file size, rounded up to whole clusters. Empty files need
no clusters. If no single free run fits, it shows **NO CONTIGUOUS SPACE** and
ends the transfer, even if the card has enough total free space. There is no
automatic fallback. Turn the option OFF to allow ordinary incremental,
potentially fragmented allocation. Sending existing files is unaffected.

The completion screen shows the local filename. Failed receives delete their
new destination and release its reserved clusters. Card errors or power loss
can prevent cleanup. Only the completion screen and desktop SHA-256 acknowledgement
indicate success. Contiguous allocation concerns FAT clusters; the SD card
controls its own physical flash placement. There is no automatic execution of received ROMs. Files have
a fixed 1980-01-01 FAT timestamp because there is no RTC.

## How the RAM is used

During rendezvous, incoming WebSocket JSON is stored in the second bank, with
up to 32,768 bytes per message. Encrypted mailbox bodies are decoded into the
first bank and authenticated on the AVR. The parser selects the relay hint
from ordinary desktop messages that also contain local interface addresses.
It then passes a compact control message to the file-session coordinator.
Long offered filenames need no large internal buffer because local filenames
are generated independently.

After the mailbox closes, the whole 128 KiB can stage one encrypted Transit
packet. Default desktop 16 KiB records, 64 KiB records and larger records up to
131,072 bytes including the 40-byte nonce/MAC overhead fit. Each complete record
is authenticated **before decryption or any SD write**. Authenticated plaintext
is then written and hashed in pieces of at most 512 bytes. Nonce replay,
authentication failures and oversized lengths terminate the transfer.

**128 KiB is a per-record staging capacity, not a whole-file size limit.** Files
are streamed record by record to the SD card. Outgoing records remain 512-byte
chunks, which the ordinary desktop client accepts.

The ATmega644 still has only 4 KiB for ordinary C data and the stack. The ROM
uses a small mode-5 text display, no audio, 256-byte UART RX and 32-byte TX
rings, flash-resident constants and shared internal workspaces. SPI RAM is
accessed explicitly rather than treated as directly addressable C memory.

## ESP and flow control

Configure Wi-Fi and the saved UzeNet TLS link with UNTool/ESPSETUP first. The
client verifies the saved 9600-baud link before taking it over. It changes
**UART_CUR only** to 115200, sets `SYSSTORE=0`, and opens the public mailbox or
Transit relay. Closing restores UART_CUR/local UART to 9600 and resets the ESP
to recover its saved settings. UART_DEF is never changed.

The intended firmware is UzeNet's ESP-AT compatibility interface, supporting
`CIPRECVMODE=1`, `CIPRECVDATA`, `CIPDINFO` and TLS/SNI. This is not the older
NONOS AT 1.7 overlay. Normal-mode `CIPSEND` and passive receive keep pending
TCP/SSL data on the ESP while the AVR is busy. See Espressif's
[passive receive documentation](https://docs.espressif.com/projects/esp-at/en/release-v2.2.0.0_esp8266/AT_Command_Set/TCP-IP_AT_Commands.html#at-ciprecvmode-query-set-socket-receiving-mode).

On the PA7 UzeNet board, PROG is PA7 connected to ESP GPIO0. The custom game
protocol uses it for entry and flow control. UzeWormhole stays in the ordinary
AT interface and leaves PA7 released without an AVR pull-up. The SPI RAM mode
register is configured as described in Microchip's
[23LC1024 datasheet](https://ww1.microchip.com/downloads/en/DeviceDoc/20005142C.pdf).

## Validation

```sh
make test             # FAT allocation, host crypto/protocol and SPI-backed records
make sd-test          # only FAT12/16/32 reservation and cleanup checks
make desktop-test     # installed ordinary desktop hint/record code, both directions
make avr-test         # production startup, PAKE, file boundaries and actual SPI instructions
make interop          # 50 C/Python SPAKE2 cases
make interop-secretbox
make interop-transit
```

`sd-test` requires a host C compiler with Address/UndefinedBehaviorSanitizer
support and `mkfs.fat`/`fsck.fat` from dosfstools. It uses temporary card images.

`desktop-test` requires the Python Magic Wormhole package. It uses its normal
16 KiB FileSender and record encryption/decryption code without importing or
applying the legacy desktop launcher. It verifies both directions for a file
larger than the SPI RAM, SHA-256 ACKs, many interface hints, long/Unicode names,
tampering, replay, and a maximum-size staging packet.

`avr-test` requires `g++`, SDL2 development headers, PyNaCl and the checkout's
`tools/uzem2` sources. It builds a private CPU runner with SD and 23LC1024 device
models under `default/build/smoke`. The tests exercise actual AVR SPI assembly,
mode-register setup, both RAM banks, full-chip authenticated decryption, PAKE
and file callback boundaries. They take several minutes. The stack allowance
check includes an application/interrupt reserve.

`tools/check_rom.py` verifies the linked ELF's 61,440-byte flash limit before
accepting packrom output, along with SRAM, CRC, padding, SPI RAM header and
embedded payload. This catches packrom truncation of oversized HEX input.

These tests do not establish electrical timing, physical SD writes or a live
public-relay transfer. Startup entropy quality also needs hardware measurement;
protocol vectors cannot establish the entropy of a real board. See
`doc/validation.md` for the current measured results.

Root C/header files are the active implementation. `src/` and
`uzenet-uzebox-client-base/` are historical snapshots. The legacy
`tools/wormhole_uzebox.py` launcher is optional and is no longer required.
