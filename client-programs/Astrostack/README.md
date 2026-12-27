# Astrostack & Astrostack EX (Uzebox / UzeNet)

Fast-paced falling-block puzzle game for Uzebox with two compatible editions that
cross-play seamlessly over **UzeNet UART-v4** in the shared `"ASTROSTK"` room:

- **Astrostack (BASE — `default/ASTROSTACK.uze` / `ASTROSTK.UZE`)**: Stock Uzebox
  MIDI + patch-SFX build (`58,962 / 61,440 B` Flash, `2,953 / 4,096 B` SRAM, no SPI RAM required).
- **Astrostack EX (`default/ASTROEX.uze` + `default/ASTROEX.DAT`)**: 128 KiB SPI-RAM
  edition with TOR intro and dual-voice scanline 2-bit ADPCM sampled music & SFX
  (`61,354 / 61,440 B` Flash, `2,891 / 4,096 B` SRAM). `ASTROEX.uze` bundles
  `ASTROEX.DAT` as a `UZFILES1` trailer (`428,572 B`) for single-file web emulator loading.

## UzeNet v4 Online Multiplayer

- **Shared matchmaking & cross-play**: Both BASE (`UZROMID1`: `ASTROSTK`) and EX
  (`UZROMID1`: `ASTROEX1`) join matchmaking game ID `"ASTROSTK"` with an identical
  32-bit compatibility fingerprint (`tools/build_uzenet.py`), allowing stock Uzebox
  and SPI-RAM EX consoles to play each other online.
- **Transport & baud negotiation**: PA7 binary entry strictly at `9600 bps` with
  `PD1` idle-high TX guard and clean cold-entry retries, followed by live
  `UN_SET_BAUD` upgrade (`115,200 bps` / `UBRR0=30` on BASE; `57,600 bps` /
  `UBRR0=61` on EX) with 34 ms flow-paused settle.
- **Cycle-exact audio + UART**:
  - BASE uses a generated cycle-neutral `cbi _SFR_IO_ADDR(DDRA),7` hook in
    `default/network_sound.s` (`UART=2`, without modifying shared Uzebox kernel files).
  - EX runs a 21-cycle `SPIRAM_ADPCM_UART_RX` hook with PA7 flow control across
    active scanlines and VSync EQ/serration in `customMixer/soundMixerSpiRamAdpcm.s`
    (0 UART drops, 0 ADPCM underruns), pausing PA7 during SD -> SPI-RAM round
    track reloads (`play0.raw` / `play1.raw`).
- **Match lifecycle**: Warm `UM_CANCEL` session reuse (`UM_CANCEL_KERNEL`),
  `UE_NOT_READY` retry backoff, `UM_STATUS_TEXT` v2 wrapped status/error screens,
  `UM_DISPLAY_NAME` opponent badges, `YOU` seat indicator, deterministic per-round
  seed, `UM_BARRIER` multi-round transitions, `UM_EXCHANGE` lockstep with
  `UM_AUTO_DELAY`, periodic 4-byte `UM_CHECK` state hash checks, and `SELECT+START`
  clean match exit.

## Building & Verification

```bash
cd default
make validate   # Run all 9 static validators
make            # Build ASTROSTACK.uze (BASE) and ASTROEX.uze + ASTROEX.DAT (EX)
```

Live 2-AVR E2E verification against private TLS Identity + Room + UDP servers:

```bash
python3 tools/verify_pair_rom.py \
  --emulator-root ~/dev/cuzebox-ex \
  --server-root ~/dev/uzenet-main \
  --work /tmp/astrostack-e2e \
  --mode cross --round-check
```

Supports `--mode base`, `--mode ex`, and `--mode cross` (`--cancel-check`, `--round-check`).

## Controls

- **D-Pad (Arrows)**: Move cursor / shift falling pair / soft drop (Down)
- **B / A (A / S)**: Rotate / flip block pair
- **Start (Enter)**: Confirm menu selection / pause local game
- **Select (Tab)**: Back / cancel matchmaking
- **Select + Start**: Cleanly exit an active UzeNet online match

## Online Play & Downloads

- Play EX in browser: https://uzenet.us/try/?rom=ASTROEX1
- Play BASE in browser: https://uzenet.us/try/?rom=ASTROSTK
- Release bundle: https://uzenet.us/downloads/astrostack-build2026122701/
