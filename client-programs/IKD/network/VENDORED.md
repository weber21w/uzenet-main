# Uzenet UART-v4 transport

`un_minimal.c`, `un_minimal.h`, `un_cancel.h`, `un_wire.c`, `un_wire.h`,
`un_diagnostics.h`, and `uzenet_rom_identity.h` are copied from
[weber21w/uzenet-main](https://github.com/weber21w/uzenet-main)
(`custom-firmware/` and `uzenet-uzebox-client/`).
They are retained unmodified. GPL-3.0-or-later is included as `COPYING`.

`ikd_net.c` implements the Uzenet UART-v4 two-player deterministic lockstep
client for IKD:
- Binary PA7 entry strictly at 9600 bps (official Uzenet module startup baud)
- Live `UN_SET_BAUD(115200)` negotiation with 34 ms flow-paused settle window
- `PD1` idle-high TX guard before disabling USART0
- Warm `UM_CANCEL` session reuse across matches
- `UE_NOT_READY` (`code 3`) `UM_START` retry backoff for UzeNet-only / deferred saved links
- `UM_STATUS_TEXT` v2 live connecting/matchmaking and disconnect diagnostics
- `UM_DISPLAY_NAME` seat display name queries
- `UM_BARRIER` synchronized lobby entry
- `UM_EXCHANGE` two-seat 1-byte redundant lockstep with `UM_AUTO_DELAY | 4`
- Periodic compact 4-byte `UM_CHECK` state hash verification
- `UZROMID1` release identity marker (`IKDTANK1`)

Audio/UART integration uses `UART=2` (half-duplex, 28 cycles) so Mode 3 and
5-channel inline audio (`SOUND_CHANNEL_5_ENABLE=1`) remain within the 225-cycle
HSYNC budget. `tools/build_uzenet.py` generates a local `network_sound.s` with
a cycle-neutral `cbi DDRA, 7` PA7 release on every received byte without
modifying shared kernel files.
