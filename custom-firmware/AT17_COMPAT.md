# AT 1.7 command names

Programs written for the old ESP8266 NONOS AT firmware (1.x) use `_CUR` and
`_DEF` pairs for Wi-Fi and IP settings. Espressif removed them in ESP-AT 2.x,
where one command plus `AT+SYSSTORE` replaces each pair. This firmware accepts
both (ESP8266 build only; pure Xtensa LX106 assembly in
`firmware/un_at17_xtensa.S`, portable C reference in `src/un_at17.c`).

`_CUR` applies a setting without saving it and `_DEF` applies and saves it,
whatever `AT+SYSSTORE` says. `AT+SYSSTORE` itself is not changed. The plain 2.x
commands behave exactly as in stock ESP-AT 2.3.

| Command pair | Notes |
| --- | --- |
| `CWMODE`, `CWSAP`, `CWDHCPS`, `CIPSTAMAC`, `CIPAPMAC`, `CIPSTA`, `CIPAP` | Same arguments in 1.7 and 2.3 |
| `SYSMSG` | 1.7 bits 0 and 1 are unchanged; 2.3 bit 2 is accepted too |
| `CWJAP` | The query reply ends at `<pci_en>`, as in 1.7 |
| `CWDHCP` | 1.7 argument order `<mode>,<en>` and 1.7 reply bits (bit 0 SoftAP, bit 1 station) |
| `CIPDNS` | The query prints one `+CIPDNS_xxx:<ip>` line per server, as in 1.7 |
| `UART` | Already stock in 2.3 |
| `CWCOUNTRY` | `_CUR` only. The 2.3 core cannot save a country, so `_DEF` answers ERROR |

Differences that remain:

- `_DEF?` reports the running value, not the saved one. They differ only after
  a `_CUR` change.
- With IPv6 enabled, `CIPSTA`/`CIPAP` queries can add `ip6ll`/`ip6gl` lines.
- `AT+RESTORE` uses 115200 baud for one boot only; see below.

## Baud rate after AT+RESTORE

Stock 1.7 and 2.3 both restart at 115200 after `AT+RESTORE`, and programs such
as UzeboxPC's UZECONF wait for `ready` at that rate. UzeNet's factory rate is
9600. In `--deferred-link` builds, the boot that follows `AT+RESTORE` therefore
runs at 115200, while the saved rate (`AT+UART_DEF?`) is already 9600. Any later
reset or power cycle starts at 9600. A program that sends `AT+RESTORE` must
either talk at 115200 afterwards or reset the module once more.

The restore marks the restart record in RTC memory (`firmware/un_crash.inc`);
startup reads the mark and clears it. The saved UzeNet link is still kept.

## Tests and cost

`tools/check_at17.py` tests the C reference against a model of the AT core
(native `-Os` and ASan/UBSan, IPv4 and IPv6), verifies `firmware/un_at17_xtensa.S`
against the exact same suite in `qemu-system-xtensa` (IPv4 and IPv6), and tests
the restore baud across simulated restarts. It runs in every
`tools/build_firmware.py` build. `src/un_at17.c` also compiles `_Static_assert`
checks against the ESP8266 SDK headers so any ABI drift fails at build time.

Cost: 826 bytes of flash (`725 B` code/literals + `101 B` rodata, 0 bytes IRAM)
and 8 bytes of RAM — 240 bytes smaller than the C reference (`1,068 B` flash)
in both 1 MiB (`416 B` free) and 2 MiB (`1,184 B` free) full-feature builds
(`--coproc --boot6 --lan-room --unmux --uart0-fast --deferred-link
--data-liveness`).

Confirmed working on hardware with UzeboxPC.
