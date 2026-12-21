# Resident online build 7

The EX candidate is `build/resident-network-pipeline/MGABMB4X.UZE`. It is one
padded UZE with the title, 29 linked overlays, page metadata and cached assets
concatenated through packrom `dependency=`. No runtime sidecar files are needed.
The original `default/` releases remain untouched.

Published as EX catalog build 7 (id 21):
https://uzenet.us/downloads/megabomber-online-20261214/MGABMB4X.UZE
The MIDI catalog release remains build 3. Publication guards retain the previous
EX release and a database backup. Public verification is recorded in
`build/publish-network-20261214/public-verification.json`.

## Runtime changes

Four-byte Ready-start records carry a human's controller and the commands for
CPU seats assigned to that human. Humans own themselves; vacant seats rotate
among humans. In a two-human match each client plans one CPU. Private planning
restores shared controller state and the simulation PRNG before simulation.
All clients execute the same authoritative four-seat command stream.

The pipeline submits the next input record after rendering and receives its
reply during scanout. A rolling FNV32 hash folds one arena row and a bounded
entity/control slice per logical frame. Each sender's first unowned record
column carries a rotating hash byte; echoed local and peer bytes are compared
on the same delayed timeline. This removes the separate checksum transaction.
The unused RX tail stores the rolling hash; a parser limit protects that tail
from oversized corrupt frames. Neither change adds persistent SRAM.

Shared setup preserves match length, teams and difficulty. The first occupied
human drives setup/map selection. Any human's Start advances results, and a
fixed logical victory interval plus entry/dismiss barriers keeps results
independent of wall-clock fades. Two neutral exchanges drain delayed menu input
before each round. Online pause, late join and CPU replacement remain disabled.

Resident handoff preserves the ESP transaction tag, disables the old overlay's
VSync callback, and reconstructs the new transport state without resetting the
ESP or kernel. Only changed pages in 2000..EFFF are programmed. The original
0000..1FFF prefix and F000..FFFF boot section remain intact. Full-routine CRC32
checks recognize the bundled FF8C boot helper and public browser's FFAA helper;
unknown helpers are rejected before any page programming.

GCC 16.1 builds the network overlays. Initialization, GUI, logic, input, render
and special-map routines keep their temporary buffers in separate call frames,
so those buffers do not remain allocated while bot planning runs. The immutable
network prefix ends at 1FF8, leaving 8 bytes; MAP2 has 286 program bytes free.
SANDMAN reserves 192 bytes for stack. Runtime guard testing supplements these
static limits; it is not an exhaustive worst-case stack proof.

## Validation

- `build/network-test/final-transport.log`: portable transport/GUI/result tests,
  retries, tag wrap, sparse seats, delayed inputs and checksum corruption.
- `build/network-test/final-ownership.log`: all 15 nonempty human seat masks,
  unique balanced CPU ownership and private input/RNG isolation.
- `build/resident-network/final-layout.log`: 29 layouts, immutable prefixes,
  SRAM bounds, 6,960 page CRCs and one-file packaging.
- `build/resident-network/dual-boot-native.log`: actual AVR helper guard, both
  supported routines plus every single-byte corruption and unknown helper;
  175 cases passed.
- `build/resident-network/final-header-native.log`: actual AVR metadata guards,
  348 real-header, boundary and corrupt cases passed.
- `build/network-pair-1797273643594171151/verification.json`: paired SANDMAN,
  15 seconds at normal speed, 59.87–59.93 updates/s, no faults or writes to the
  first 16 free SRAM bytes on either client.
- `build/network-pair-1797273642777290558/verification.json`: public-browser
  bootloader, MAP1 partial flash, 59.87–59.93 updates/s locally, three victories
  and remote Start advancing both clients after each trophy. Only victory 3
  returned both clients to setup. The fixture resumes clients 350 ms apart.
- `build/resident-network/final-map2-speed.log`: largest overlay, 15 seconds
  at normal speed, 59.54–59.67 updates/s with no network faults.
- `build/network-pair-1797273643170414018/verification.json`: all 29 online map transitions passed,
  with both complete live flash images matching and no reset/full-flash/cold
  kernel breakpoint hit. See `build/resident-network-pipeline/acceptance.json`.

The old blocking client measured 29.7 updates/s even with bots disabled. The
first pipeline measured 58.2, asynchronous checkpoints 59.1, and in-band hash
records 60.0 in an isolated local pair. The final stack-fixed build measured
approximately 59.9. Separate settled tests (two-second warmup, ten-second
measurement) measured 60.0 on MAP0 and 59.51 on MAP2; see the `steady_speed`
records in acceptance.json. These are emulator/local-network results, not hardware,
four-console or WAN qualification. Fixed two-frame input delay cannot hide
arbitrary WAN latency.

The all-map sweep uses a controlled SRAM fixture to enter setup at equal
completed exchange boundaries. It does not exercise a physical pause/QUIT UI.
Every transition checks both complete live flash images and arms breakpoints
for reset, full boot flashing and cold kernel initialization. Map-speed samples
cover only the first two seconds after loading, including transition overhead;
use the separate 15-second runs for sustained-speed conclusions. Unthrottled
network sweeps can create different emulated clocks and time out; acceptance
runs use normal emulation speed.

## Reproduce

```
ASAN_OPTIONS=detect_leaks=0 python3 -B tools/test_network_client.py
python3 tools/test_network_ownership.py
python3 resident/build.py --pipeline
python3 resident/check_layout.py --pipeline
python3 resident/check_boot_native.py
python3 resident/check_header_native.py --pipeline
python3 tools/test_network_pair.py --pipeline --realtime --first-map 1 \
  --duration 15 --results --rom build/resident-network-pipeline/MGABMB4X.UZE \
  --elf .resident-network-pipeline-map0/resident.elf
python3 tools/test_network_pair.py --pipeline --realtime --first-map 1 \
  --duration .2 --sweep --rom build/resident-network-pipeline/MGABMB4X.UZE \
  --elf .resident-network-pipeline-map0/resident.elf
```

The pair harness owns its Room, certificates and emulator processes and uses
no public accounts. Its copied emulator exposes atomic frame/memory samples,
live flash CRCs and value-filtered watchpoints for acceptance; the network
endpoint's only difference from the public browser source is diagnostic logging.
The emulator config requires an unquoted `ResidentBootloaderFile` path. An
optional `--bootloader` selects another known helper image.
