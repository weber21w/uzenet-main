# UzeSpy embedded UzeNet Radio

UzeSpy embeds the UzeNet Radio client into UzeSpy as a normal UI tab.
It does not create a second network session. UzeSpy remains logged into one
UzeNet room and multiplexes services over that connection:

- tunnel 0: chat
- tunnel 1: radio
- tunnel 5: official ROM catalog/updater
- tunnel 4: sideload/file service

Radio playback continues while Chat, Rooms, Files, or Settings is selected.
The Radio tab only controls/searches/displays the radio subsystem.

## Radio tab controls

Joypad:

- SL / SR: previous / next UzeSpy tab
- Up / Down: select a favorite or search result
- Start: search when the `Q:` edit line contains text; otherwise play selection
- A: pause / resume current stream
- B: backspace while editing; with an empty query, stop playback
- X: save the selected search result, or delete the selected favorite
- Y: switch Favorites / Search Results
- Select: open the UzeSpy virtual keyboard

While the virtual keyboard is open: `A` types, `B` backspaces, `X` inserts a
space, `Y` toggles one-shot Shift, `Start` submits/searches, and `Select` closes
the overlay. Holding a D-pad direction repeats navigation.

PS/2 keyboard:

- Up / Down: select station
- Enter: search or play
- Ctrl+F: switch Favorites / Search Results
- Ctrl+P: pause / resume
- Ctrl+S: save the selected search result as a favorite
- Ctrl+D: delete the selected favorite
- normal editing keys operate on the `Q:` search line

The server commands are the same as the standalone UzeNet Radio client:
`Favorites`, `Search`, `FavoriteAdd`, `FavoriteDelete`, `PlayFavorite`,
`PlayIndex`, `Pause`, `Resume`, `Stop`, and `Ping`. Protocol v5 starts with
`Hello 5 03FF` and validates the eight-byte capability response before sending
commands. Audio supports the current independent 1/2/3/4-bit adaptive packets
(up to 80 bytes). One-second buffer reports advertise the actual 32,768-sample
capacity, fill, underruns, drops and pause/play flags. UzeSpy sends `Ping`
automatically after four seconds without other outbound traffic, well inside
the room server's 30-second non-game inactivity timeout. `PONG` is consumed as
liveness traffic instead of replacing the visible Radio status.

## SPI RAM layout

The combined build requires at least 128 KiB SPI RAM. `gameinfo.properties`
already advertises `spiram=128`, and startup refuses a smaller device.

Bank 0 remains UzeSpy/network state:

```text
0x0000..~0x28ff  Network.c TX/RX/parser storage
0x3000..0x30ef   chat edit buffer
0x3100..0x312f   rooms edit buffer
0x3180..0x31df   files edit buffer
0x3200..0x41ff   chat ring
0x4300..0x43ff   virtual keyboard saved tiles
0x4400..0x442f   radio search edit buffer
```

Bank 1 normally belongs to Radio:

```text
0x0000..0x7fff   32 KiB decoded PCM jitter buffer
0x8000..0x87ff   32 search result names
0x8800..0x8bff   favorite names
0x8c00..0x8c3f   radio status
0x8c40..0x8c8f   metadata/title
0x8ca0..0x8cdf   current station
0x8ce0..0x8d1f   pending tunnel command
```

Keeping the radio in bank 1 avoids collisions with UzeSpy's chat/editor state
and the network RX FIFO. Search results retain only their 64-byte display names;
the server keeps the corresponding URLs. The 32-result list therefore costs
only 2 KiB of SPI RAM.

## UART and mixer

UzeSpy still begins ESP8266 communication at 9600 baud so the normal AT
firmware boot/default path works. After the ESP answers, the client sends:

```text
AT+UART_CUR=115200,8,1,0,0
```

It then changes the AVR UART to 115200, proves command-mode communication with
`AT`, and returns to the existing saved TLS socket with `AT+CIPSEND`. It does
not open a new TCP connection. `UART_CUR` is intentional: the
next ESP reset still returns to its established boot/default baud.

`radioMixer/soundMixerSpyRadio.s` is a double-buffered 8-bit PCM mixer using
262 samples per television frame. It retains UzeSpy's `UART=2` half-duplex
service inside the sound output path, so incoming radio/chat/game packets and
outgoing commands continue while PCM is playing.

The custom mixer timings used by the Makefile are:

```text
AUDIO_OUT_VSYNC_CYCLES = 73
AUDIO_OUT_HSYNC_CYCLES = 140
```

## Network parser correction

The original UzeSpy code could keep a sequential SPI-RAM read active while its
tunnel parser performed random SPI-RAM reads/writes. Those operations all
control the same chip-select line, so nesting them can terminate/corrupt the
sequential transfer.

The parser now closes the RX FIFO sequential transaction before feeding a
tunnel byte and reopens it afterward. This is important once tunnel 1 starts
carrying continuous audio traffic.

Tunnel frames are also parsed directly from SPI RAM instead of first copying a
whole frame to a 255-byte local array. This reduces AVR stack pressure, which
matters because the PCM mixer adds a 524-byte two-bank buffer to SRAM.

## Audio buffering

Radio packets contain packet-local adaptive 1/2/3/4-bit PCM. `Radio.c` decodes
each packet directly into the bank-1 jitter buffer. Playback starts after three
262-sample banks are buffered. Only the mixer bank that is not currently being
played is filled from SPI RAM.

A host regression compares the embedded decoder output against the standalone
radio protocol decoder byte-for-byte.

## Validation

Run:

```sh
./tests/run_host_tests.sh
```

This checks:

- favorite and search protocol handling
- favorite add/delete command generation
- `PlayFavorite` and `PlayIndex` command generation
- pause/resume/stop
- busy-command rejection without false local playback/pause state changes
- 1,000 sample sets at all four code depths against the current server codec
- both 262-byte PCM mixer banks
- SPI RAM bank-0/bank-1 layout separation
- important Makefile/protocol integration constants

The AVR build is guarded for flash and SRAM limits. The live integration test
runs the linked cartridge with private real Room/Identity/Radio services and a
deterministic FFmpeg station. Physical hardware playback remains a separate check.

## Global ROM updater interaction

Software update is no longer a Radio feature. The Settings tab owns the global
ROM updater. During a selected ROM download/install, UzeSpy stops Radio and
waits for the server to acknowledge Stop, then claims all of bank 1 for the
ordinary ROM image or a bounded block of a larger dependency-bearing ROM. Once SD read-back CRC
verification completes (or the operation fails before commit), Radio is
reinitialized and its favorites are requested again.

See `GLOBAL_ROM_UPDATER.md`.

## Current protocol testing

The host decoder test uses the current server encoder/decoder as its oracle,
covering all four code depths and saturation. It no longer relies on a copied
old codec. Real cartridge testing uses `tests/test_local_services.py` with
FFmpeg, a deterministic local station, mutual TLS, and the actual audio mixer.
Audio banks are serviced inside the continuous network pump as well as the UI
loop. The full standalone Radio app exposes additional v5 management controls;
UzeSpy retains its station, favorites and playback interface.

The decoder services released PCM banks and drains the UART after every 32
samples, with the SPI transaction closed first. This avoids missing audio banks
or overflowing UART RX while Mode 80 leaves only a short foreground interval.
Radio uses `-O2`; less time-sensitive application modules use `-Os`. The common
1-bit path avoids a signed multiply and variable 16-bit shift per sample.

Room keepalives continue independently of Radio, including during SD work.
They use elapsed video frames, so blocking SD waits do not stretch the interval.
A connection with no server traffic for 15 seconds is retried; an active radio
stream is stopped locally while reconnecting. Server idle deadlines use a
monotonic clock so NTP corrections cannot expire a healthy connection.
