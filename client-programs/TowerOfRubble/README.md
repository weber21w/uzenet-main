# Tower of Rubble (UzeNet v4)

Port of *Tower of Rubble* for Uzebox (`TOWRUB.uze` MIDI base build and `TOWRUBEX.uze` SPI-RAM ADPCM + UzeNet v4 build).

## UzeNet v4 Networking (`TOWRUBEX.uze`)

- **Binary PA7 Transport**: Uses `custom-firmware/client/un_minimal_avr.S`, `un_minimal.h`, and `un_cancel.h` (no legacy AT commands or EEPROM host/password parsing).
- **Cycle-Exact Full-Duplex HSYNC UART**: `customMixer/soundMixerCustom.s` services kernel `uart_rx_buf` (24 cycles exact on every scanline including pre-eq/eq/post-eq) and `uart_tx_buf` (62 cycles exact on every HSYNC/EQ line) with `UART_RX_BUFFER_SIZE=64` and `UART_TX_BUFFER_SIZE=8`, preserving video sync timing and `r0`/`r1`.
- **9600 → 149148 Baud Negotiation + Fallback**: Enters binary PA7 mode at 9600 bps (with `PD1` idle-high guard and up to 5 cold-boot `UM_LOW_ACK` retries), upgrades via `UN_SET_BAUD(149148, max_batch=12)`, and falls back automatically to 5-byte `115200` bps if rejected or timed out.
- **Warm Session Reuse**: Clean disconnects run `UM_CANCEL_KERNEL` and preserve the negotiated baud for instant `um_reconnect` on re-entry without resetting the ESP8266; failures fall back to `PD3` hardware reset.
- **2–4 Player Ready-Start Lobby & Deterministic Lockstep**:
  - Uses Profile 10 (`UR_PROFILE_READYSTART`, `UM_START` game ID `"TOWRUB01"`, 32-bit generated `TOR_NET_COMPAT` fingerprint, 1-byte pad width, `UM_DEFER`, fixed 2-frame delay, 0 rollback).
  - Live lobby displays connected seats (`P1`–`P4`), fetched `UM_DISPLAY_NAME` names, `RDY` status, and firmware-formatted `UM_STATUS_TEXT` v2 messages.
  - Shared host-driven Rules screen (`SCORING`, `MATCH`, `GHOSTS`, `START MATCH`) and 60 Hz gameplay run in deterministic lockstep via `UM_EXCHANGE`, synchronized by `UM_BARRIER` around SD/SPI audio loads and round boundaries, with periodic 4-byte `UM_CHECK` desync detection every 64 frames and seamless in-room rematches.
- **Asynchronous UzeNet High Scores (`UM_SCORES`, opcode 42)**:
  - Title menu includes a `SCORES` leaderboard screen that connects standalone (without opening a multiplayer room), binds `"TOWRUB01"` via 3-part atomic `USCORE_OPEN_PART`, queries the top 8 entries (`USCORE_TOP` + `USCORE_READ`), renders rank/name/score using zero extra persistent SRAM, and preserves the warm session via `UM_CANCEL_KERNEL`.
  - Automatically submits positive human scores to board `0` via compact `USCORE_SUBMIT24` + `USCORE_STATUS` confirmation at the end of every online round (over the active match connection) and best-effort after local solo human runs.
- **Local LAN & Offline SoftAP Multiplayer**:
  - Works out of the box with zero extra ROM code via UzeNet custom firmware's same-router STA LAN discovery and routerless SoftAP LAN Room (enable **LAN ROOM** → `AUTO` / `HOST` / `JOIN` in Bootloader 6, then choose `UZENET`). See [custom-firmware/LAN_ROOM.md](../../custom-firmware/LAN_ROOM.md).

## Building & Testing

From `default/`:

```sh
make ex          # Build TOWRUBEX.uze + TOWERUBL.DAT
make host-test   # Run host UzeNet v4 endpoint regression suite
make validate    # Validate PCM assets, title map, and .uze-safe architecture
```

Path overrides (if `uzebox-master` is not at `../../../../uzebox-master` or `~/dev/uzebox-master`):

```sh
make ex UZEBOX_ROOT=/path/to/uzebox-master
```
