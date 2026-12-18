# Columns Uzenet

Development copy of `C:/uzebox-master/demos/Columns`. All 194 original files
were copied and verified byte-for-byte before editing. The source directory
and the Amoebax/SFA2 projects are unchanged.

## ROMs

- `default/COLUNET.UZE`: local VERSUS and two-console UZENET, including music.
  `default/ColumnsNet.uze` is an identical build alias; use **COLUNET.UZE** on SD.
- `default/columns.uze`: SINGLE, local VERSUS and CPU level selection.

The network ROM omits the CPU player to fit networking in the ATmega644's
4 KiB SRAM. It retains Columns' graphics, music, attacks and curses. Pause
and rematches remain available in local VERSUS; network rounds use a shared
start barrier and a final-result handshake. It uses the current Uzebox Mode 3 kernel; the offline ROM uses the
copied original kernel with const declarations updated for the current AVR GCC.
The old nonfunctional Uzenet menu is hidden in the offline ROM.

## Connect

Use two consoles running the same `COLUNET.UZE`, with the same custom
UART v4 firmware/provisioned Wi-Fi and saved Room connection as SFA2.
The ESP must already use **115200 baud, 8N1**. Wire PA7 to ESP GPIO0 and PD3
to ESP reset, as in SFA2. Select **UZENET** on both consoles to match.

Startup follows SFA2: the AVR sets its UART to 115200 and requests binary
entry through PA7. It sends **no `+++`, AT commands or baud changes to the ESP**.
It does not provision Wi-Fi, change saved settings or flash firmware.
Amoebax's separate 9600-to-57600 bootstrap is deliberately not used here.

Each console uses controller 1. Matchmaking assigns the left or right player,
shown before play; both screens retain the same board order. Network play starts
automatically after the load barrier and player notice. Rotate/drop/attack controls
are unchanged, and local input takes effect immediately. START is ignored online;
START+SELECT disconnects during play or after the result. Re-enter UZENET to play
another round. SELECT cancels connection. Connection errors stop play and offer
START/SELECT to return to the title.
Disconnect releases PA7 and resets the ESP through PD3.

## Networking

The client uses `un_minimal_avr.S` and the firmware's independent-input stream
through UART BURST (36), source 2. It requests up to eight remote records,
with a 16-byte data budget and a record count capped by free remote queue slots.
The reply is validated before records enter the existing queue. Local input
submission remains immediate; neither side waits to fill a batch. This requires
the matching burst-capable firmware/emulator, without changing UART rings or
static SRAM. Game ID is `COLUNET1`, with two seats,
automatic room selection, shared seed and a load barrier. A compatibility
fingerprint covers the game sources, local mixer, rules and compiled assets.

Each console owns its local well and advances it immediately at 30 Hz, independent
of received inputs. The remote well replays recorded owner ticks, catching up by
up to two ticks per display update. Each two-byte record is submitted immediately
after capture, without waiting for more inputs or a network acknowledgment.
The firmware retains and retransmits authenticated records until acknowledged.

Garbage and curses have separate credit counters. Replaying an earned attack
credits the recipient; the recipient records the exact garbage amount and curse
accepted on its next local tick. Its peer verifies those credits and applies the
effect on that same recipient tick. Repeated curses retain separate credits.
Garbage is accepted in chunks of at most thirteen rows (a lethal full well).
Owner-specific gameplay RNG prevents asynchronous board order from changing
pieces or curses; cosmetic debris retains its separate RNG.

The first observed loss stops that owner, and both owners send final records.
The result waits for both finals and treats two independently recorded losses as
a draw. No input prediction, rollback, snapshots, EXCHANGE or REPLAY operation is
used. No game-state hash is exchanged; matching builds and deterministic playback
are required. The compatibility fingerprint rejects older lockstep builds.

The AVR buffers sixteen unsent ticks plus one submitted input record. Sustained
transport congestion that exhausts this buffer ends the connection instead of
silently dropping input or freezing the well. Malformed messages, unearned effects,
sequence gaps, credit overflow and five seconds without peer progress also end the
connection. Tick counters wrap safely; duplicate records do not replay attacks.

The local `network_kernel/soundMixerInline.s` fixes the stock UART=2 TX pointer
calculation: the mixer leaves audio data in r1, so it cannot be used as a zero
register there. The replacement takes the same six cycles. No shared kernel
files are changed. The network build uses 34 RAM tiles (all required graphics
fit), disables unused sprite restoration, and checks bootloader/stack space.
The old custom music tempo call maps to the current kernel's bounded song speed.

## SPI RAM music

The network ROM uses the existing kernel `MUSIC_ENGINE=STREAM`,
`STREAM_MUSIC_RAM=1` consumer with a **24-byte ring (23 usable)**. The converter
reports 21 bytes in the largest original tick; tempo-aware validation finds a
22-byte burst at maximum speed. A 12-byte ring would stretch those events.
`STREAM_MUSIC_DEBUG` keeps an underrun counter for AVR verification.

Both original songs are converted by the bundled upstream `mconvert` tool.
The 6,144-byte sector-aligned music pack is appended to the UZE at byte 61,952.
At boot, Petit FatFs opens **COLUNET.UZE**, validates the pack CRC, loads it into
SPI RAM bank 0, and verifies the SPI copy. This requires the standard 128-KiB
SPI RAM expansion and the complete UZE on SD (the browser/emulator provides
those devices virtually). Missing RAM, a missing/misnamed/truncated bundle, or
corrupt data disables music; the game and sound effects remain usable.

The FAT object and 512-byte boot buffer temporarily use unused RAM tiles; neither
remains allocated during gameplay. A post-VSync callback fills the ring from
SPI RAM only. Loop boundaries are handled by the producer, so no SD reads occur
during play and no large look-ahead buffer is needed. Instruments, waveforms and
PCM sound effects remain in flash. The offline ROM keeps its original flash music.

Moving 8,085 song bytes out of flash recovers **3,452 bytes net** after adding the
loader and STREAM support, leaving **6,208 bytes** below the bootloader limit for
future title graphics and code. Network queues retain their original capacities.
To fit SRAM, startup borrows an idle receive queue, curse credits use independent
four-bit counters (overflow is rejected), and off-screen-checked debris X positions
use eight bits. Unused global sections are discarded with `-fno-common`.

## Build (Ubuntu WSL)

```sh
cd /mnt/c/uzenet-master/client-programs/ColumnsUzenet
make                 # default/COLUNET.UZE (+ identical ColumnsNet.uze alias)
make offline         # default/columns.uze
make test            # host input and real firmware endpoint tests
python3 tools/check_network_avr.py
python3 tools/check_music_avr.py
python3 tools/check_visual.py
python3 tools/check_visual.py columns
```

Requires AVR GCC/binutils, make, Python 3 and the adjacent Uzebox checkout.
Host tests require a C compiler and OpenSSL development libraries.
The AVR test reuses SFA2's private emulator at
`demos/SFA2/build/network-stack/emulator/cuzebox` and its debug API helper;
build that fixture with SFA2's `tools/check_network_stack.py` if absent.
The network makefile accepts `UZEBOX_ROOT`, `KERNEL_DIR`, `UZEBIN_DIR` and
`UZENET_FIRMWARE` overrides. Old imported dependency files are retained but
ignored; network objects use `default/net`, offline dependencies use
`default/offline-dep`.

Visual checks use the current Linux CUzeboxEX in the adjacent
`cuzebox-dev-green-led/cuzebox-ex-main` directory; override `UZEBOX_EMULATOR`
to use another binary. The old SFA2 UART fixture has a stale screenshot path,
so its images are not used for visual verification.

## Validation and limits

The host tests exercise over 199,000 independently paced replay ticks, including
asymmetric delivery, duplicate records, wraparound, unfunded effects, all six curse
types, repeated curses, and congestion. The actual firmware endpoint test covers
PA7 entry, matchmaking/load barrier, immediate input delivery, lost UART reply retry,
missing-entry timeout and peer disconnect.
It also advances the frame clock during reply reception to reject false peer
timeouts from a stale timestamp.

The two-ROM AVR test compares owner and replica board state at matching owner ticks
under asymmetric radio stalls and a lost UART reply. An authored starting board
triggers real scoring/curse and garbage attacks. It checks local moveahead, final
results, UART overruns and stack headroom. The latest machine-readable report is
`default/network-test/results.json`.
The burst build passed 800 matching owner/replica comparisons, applied both attack
types, completed the final handshake and recovered the lost reply. UART overruns
and music underruns were zero; minimum observed stack clearance was 140 bytes.
The fixture starts the installed application directly (`ResidentBootloader=0`)
and supports `COLUMNS_EMULATOR` to select a current private emulator build.
The network build uses 55,232 flash bytes and 3,811 static SRAM bytes.
The server-root `tools/check_puzzle_input_stream_local.py` also runs two ROMs
through a real local Room TLS/UDP server. Both advance 60 updates in 120 video
fields, matching the game's 30 Hz update rate; local play continues while the
peer is paused. These tests model the radio/peer link locally. Physical consoles, real Wi-Fi,
public Room matchmaking and Internet latency still need testing.

Original game and copied kernel copyright/license notices are retained.

Immediate input streaming requires firmware/emulator support for UART v4
operations 32 and 33 (SERVICE_INFO version 4, capability bit 7). Both players
need the rebuilt ROM; the compatibility fingerprint separates older protocols.
