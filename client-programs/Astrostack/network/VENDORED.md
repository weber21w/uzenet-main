# Uzenet UART-v4 transport

`un_minimal_avr.S`, `un_minimal.h`, `un_cancel.h`, `un_wire.h`,
and `uzenet_rom_identity.h` are copied unmodified from
`weber21w/uzenet-main` (`custom-firmware/` and `uzenet-uzebox-client/`).
GPL-3.0-or-later is included as `COPYING`.

`astro_net.c` implements the Uzenet UART-v4 two-player deterministic lockstep
client for Astrostack (supporting both the BASE MIDI ROM and EX SPI-RAM ADPCM
ROM, including cross-play between BASE and EX in the same `"ASTROSTK"` room):
- Binary PA7 entry strictly at 9600 bps (official Uzenet module startup baud)
- Live `UN_SET_BAUD` negotiation with 34 ms flow-paused settle window:
  - `BASE` (`ASTROSTACK.uze`): 115200 bps (`UBRR0=30`, 15.73 kHz RX polling)
  - `EX` (`ASTROEX.uze`): 57600 bps (`UBRR0=61`, 7.87 kHz RX polling)
- `PD1` idle-high TX guard before disabling USART0
- Warm `UM_CANCEL` session reuse across matches and cancels
- `UE_NOT_READY` (`code 3`) `UM_START` retry backoff for UzeNet-only / deferred saved links
- `UM_STATUS_TEXT` v2 live connecting/matchmaking and disconnect diagnostics (14x3 big-font wrap)
- `UM_DISPLAY_NAME` seat display name queries
- `UM_BARRIER` synchronized round entry across BASE and EX SD audio loads
- `UM_EXCHANGE` two-seat 1-byte redundant lockstep with `UM_AUTO_DELAY | 4`
- Periodic compact 4-byte `UM_CHECK` state hash verification every 64 steps
- `UZROMID1` release identity markers (`ASTROSTK` for BASE, `ASTROEX1` for EX)

Audio/UART integration uses `UART=2` on both variants:
- `BASE`: `tools/build_uzenet.py` generates a local `network_sound.s` with a
  cycle-neutral `cbi DDRA, 7` PA7 release on every received byte without
  modifying shared kernel files.
- `EX`: `customMixer/soundMixerSpiRamAdpcm.s` includes a cycle-neutral
  `cbi DDRA, 7` PA7 release inside `SPIRAM_ADPCM_UART_RX` while preserving the
  exact 224-cycle HSync / 95-cycle pre-edge schedule.
