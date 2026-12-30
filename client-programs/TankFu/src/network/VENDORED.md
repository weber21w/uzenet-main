# Uzenet UART-v4 transport

`un_minimal.c`, `un_minimal.h`, `un_cancel.h`, `un_wire.c`, `un_wire.h`,
`un_diagnostics.h`, and `uzenet_rom_identity.h` are vendored unmodified from
[weber21w/uzenet-main](https://github.com/weber21w/uzenet-main)
(`custom-firmware/` and `uzenet-uzebox-client/`).
GPL-3.0-or-later is included as `COPYING`.

`tankfu_net.c` implements Tank Fu's deterministic 2-player lockstep client over
the UzeNet UART-v4 binary protocol (both online Room/TLS and SoftAP LAN via
`AT+UNROOM=<mode>,<slot>`):
- SoftAP LAN room arming (`AT+UNROOM=1|2|3,<slot>`) with 9600/115200 baud probe
- Binary PA7 entry at 9600 bps (with cold-boot retries and 115200 bps fallback)
- Live `UN_SET_BAUD(149148, max_batch=12)` with 115200 and entry-baud fallback
- `PD1` idle-high TX guard before disabling USART0
- Warm `UM_CANCEL` session reuse across online matches
- `UE_NOT_READY` (`code 3`) and LAN-host-wait retries for `UM_START`
- 1-byte/seat redundant deferred lockstep (`UM_EXCHANGE`) with `UM_AUTO_DELAY | 4`
- UzeNet player name lookup (`UM_NAME_GET`) for the Versus screen (up to 12 chars) and 3-char HUD handles
- Synchronized match entry (`UM_BARRIER`) and periodic state checksums (`UM_CHECK`)
- `UM_STATUS_TEXT` v2 status and failure text
- `UZROMID1` release identity marker (`TANKFU01`)
