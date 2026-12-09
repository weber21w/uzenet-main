# UzeNet Uzebox boot client

This is the small game-side half of UzeNet Provisioning V2.

## Boot contract

UNTool owns all persistent network state in stock ESP8266 ESP-AT 2.3.0.0:
Wi-Fi, the UzeNet hostname, client certificate/key, runtime CA, saved SSL link,
reconnect policy, and the persistent 9600-baud UART default.

After reset the ESP joins Wi-Fi, opens the saved mutually-authenticated SSL link
to Room TCP 34567, and enters UART passthrough. A normal game therefore does no
AT connection setup and never sees `+IPD` framing.

A game starts with:

1. `UzenetBootOpenDefault()` — AVR UART at 9600.
2. Optional `UzenetBootWaitForLink()` — raw byte `0x37`, expect raw `0x38`.
3. `UzenetBootIdentify()` — the same readiness probe followed by the normal
   14-byte ROM/RSVP identity directly on the TLS stream.
4. Continue after the `0x36` RSVP result.

There is deliberately no hostname, `CIPSTART`, device code, CA/certificate
management, or persistent-setting command in a game. If the raw link never
answers, the title should hand off to UNTool rather than duplicating repair
logic.

## Integration

Compile `uzenet_boot_client.c` and `uzenet_uzebox_platform.c`, and start the
Uzebox UART at 9600.

```c
static const uint8_t rom_id[8] = {'M','Y','G','A','M','E','0','1'};
UzenetBootReply reply;

UzenetBootOpenDefault();
if (UzenetBootIdentify(rom_id, 0, PROBE_MODE, 600, 900, &reply)
        != UZENET_BOOT_OK)
    boot_UNTool_or_show_error();
```

`UzenetBootReply.bytes` contains the normal server RSVP bytes beginning with
`0x36`.

## Runtime reconnect

ESP-AT's saved-link reconnect interval owns reconnection. A title may call
`UzenetBootRetriggerLink()` to wait/probe for that firmware-owned reconnect; the
function sends no AT reconnect command and contains no hostname.

## High-bandwidth titles

A title that wants a faster UART can leave passthrough without closing the SSL
socket, switch only the live UART, then re-enter passthrough:

```c
if (UzenetBootSetCurrentBaud(115200, 12, 90) != UZENET_BOOT_OK)
    show_network_error();
```

The helper observes ESP-AT's guarded `+++` timing, waits at least one second
before issuing AT commands, uses only `AT+UART_CUR`, then executes `AT+CIPSEND`
to return to passthrough and proves the raw link again with `0x37 -> 0x38`.
`UART_DEF` remains exclusively UNTool's job.

Before a soft Bootlib handoff without resetting the ESP, a high-baud title can
call `UzenetBootRestoreDefaultBaud()`. A normal ESP reset already returns to the
UNTool-owned 9600 default.

## Official ROM identity

Official UzeNet-capable ROMs should include `uzenet_rom_identity.h` and embed the
same eight-byte Room ID used by `UzenetBootIdentify()`. The `UZROMID1` marker
contract is unchanged by Provisioning V2.

## Bootloader-owned updates

BL6 no longer exposes the game-callable network handoff or its fixed-address
capability check. `UzenetBootloaderCanInstall()` and `UzenetBootloaderInstall()`
and their bootlib adapter have been removed. Ordinary `Bootld_Request()` still
loads a selected SD file through the original BL5 interface.

The requested replacement is a background page-status check in the loader,
marking known older titles with `(UPDATE AVAILABLE)`. Its AVR implementation
is currently a measurement candidate because it exceeds the 4 KB limit; see
BootloaderUzenet/README.txt and uzenet-room/README.md. It does not automatically
install games. No game code is required for these browser hints.

`uzenet_update.c` retains the existing asynchronous tunnel-5 check/queue codec
for legacy tools. Those messages provide neither a firmware capability check
nor a game-to-bootloader transfer of control. A queued job waits for the loader
to be entered normally. All runtime assets remain concatenated into one padded
`.uze`, including files which need complete-file SD installation.
