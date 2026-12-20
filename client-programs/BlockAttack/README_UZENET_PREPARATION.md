# Block Attack UzeNet and delayed-lockstep preparation

> Historical raw-serial prototype notes. The active UART-v4 Room port is
> documented in [README.md](README.md); build it with `make` from the project root.

Networking remains optional. The ordinary local player-versus-AI build does
not link the UART protocol or netplay objects.

## Build profiles

Normal offline build:

```sh
cd default
make
```

UART/framing transport only, while retaining normal local play:

```sh
make UZENET=1
```

Host netplay build:

```sh
make NETPLAY=1 NETPLAY_ROLE=1 NETPLAY_INPUT_DELAY=3
```

Guest netplay build:

```sh
make NETPLAY=1 NETPLAY_ROLE=2 NETPLAY_INPUT_DELAY=3
```

`NETPLAY=1` automatically enables `UZENET=1`. Both peers must use the same
input delay, from one through eight frames; the host transmits the authoritative
value in MATCH_START.

The network profile uses:

- UART0 at 38400 baud, asynchronous 8N1
- kernel HSYNC-serviced RX ring: 128 bytes
- kernel HSYNC-serviced TX ring: 64 bytes
- inline sound mixer with channel 5 disabled

Ring sizes and baud can still be overridden:

```sh
make NETPLAY=1 NETPLAY_ROLE=1 UZENET_BAUD=38400 \
  UZENET_RX_BUFFER_SIZE=128 UZENET_TX_BUFFER_SIZE=64
```

## Layering

`ba_uzenet.c` provides the nonblocking kernel UART transport and version-4 framed packet
protocol. `ba_netplay.c` provides game-session negotiation, delayed input
buffers, stalling/timeout behavior, role mapping, and state-hash comparison.

The lockstep algorithm pre-fills the first input-delay frames with neutral
input. Each display frame then captures the local controller for
`simulation_frame + input_delay`. The simulation advances only when local and
remote inputs for `simulation_frame` are both present.

A state hash is generated every 60 simulation frames and piggybacked on the
next input packet. This keeps the steady packet rate at one input packet per
simulation frame instead of adding separate hash traffic.

## Important transport limitation

This project currently assumes that the UzeNet hardware/module has already
created a reliable bidirectional byte stream between the two consoles. It does
**not** yet send module-specific initialization, Wi-Fi, DNS, server, or socket
commands. Until that command state machine is implemented, `NETPLAY=1` is for
UART loopback, emulator injection, or an externally opened connection.

## Failure behavior

- Missing current-frame input freezes game simulation but not video/UART polling.
- Five seconds of continuous input starvation enters TIMED_OUT.
- Conflicting duplicate inputs or mismatched equal-frame hashes enter DESYNC.
- Recovery/reconnect and a visible network-status screen are not implemented yet.
