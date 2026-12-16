# UzeNet Radio migration to ESP-AT V2 saved TLS

Radio should use the shared `uzenet-uzebox-client` bootstrap exactly like other
UzeNet ROMs.

## Remove from Radio

Radio no longer needs a hostname, device code, `CIPSTART`, length-prefixed
`CIPSEND`, `+IPD` parser, TLS configuration, or an AVR-owned reconnect command.
The eight-byte `UZENET_RADIO_ROM_ID` remains because it identifies the service,
not the user.

## Startup

```text
AVR UART 9600
    -> raw 0x37 / expect 0x38
    -> raw certificate-only ROM/RSVP probe
    -> authenticated UID / RSVP
    -> optional guarded +++ / UART_CUR=115200 / CIPSEND
    -> raw Radio tunnel traffic
```

The ESP owns Wi-Fi and `AT+SAVETRANSLINK` SSL reconnection. If the raw readiness
probe fails through Radio's normal reconnect budget, offer ESPSETUP.

## Bootlib handoff

If Radio raised the live UART, call `UzenetBootRestoreDefaultBaud()` before a
soft handoff to another ROM. Do not write `UART_DEF` from Radio.

This migration changes only bootstrap/transport ownership. Adaptive ADPCM,
SPI-RAM buffering, station UI, preferences and Radio tunnel framing are
otherwise unchanged.
