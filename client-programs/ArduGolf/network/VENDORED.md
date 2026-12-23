# Uzenet UART-v4 transport

`un_minimal.c`, `un_minimal.h`, `un_cancel.h`, `un_wire.c`, `un_wire.h`,
`un_diagnostics.h`, and `uzenet_rom_identity.h` are copied from
[weber21w/uzenet-main](https://github.com/weber21w/uzenet-main)
(`custom-firmware/` and `uzenet-uzebox-client/`).
They are retained unmodified. GPL-3.0-or-later is included as `COPYING`.

`ArduGolfNet.c` implements the current Uzenet UART-v4 reliable OOB carrier:
- Binary PA7 entry at 9600 bps (with cold-boot retries and 115200 fallback)
- Live `UN_SET_BAUD(149148, max_batch=12)` with automatic 5-byte 115200 fallback
- `PD1` idle-high TX guard before disabling USART0
- Warm `UM_CANCEL` session reuse across matches
- `UE_NOT_READY` (`code 3`) `UM_START` retry for UzeNet-only / deferred saved links
- `UM_STATUS_TEXT` v2 live status and failure text
- `UZROMID1` release identity marker (`ARDUGLF1`)

It uses the shared Uzebox kernel's `UART=3` receive fault tracking and
mixer-level PA7 pause (`UART3_PA7_FLOW=1`). The game owns match state, turn
validation, settlement, scorecards and persistence; the carrier owns framed
UART requests and reliable message delivery. `compat.h` is generated during the
build.
