# Legacy EEPROM device-code compatibility helper

`UzenetCredentials.c/.h` is retained only for older UzeNet applications that
still consume the historical Uzebox EEPROM device-code block `0x1002`.
**Current UzeSpy does not link or read this helper for login.**

New applications should use the ESP-owned certificate/bootstrap model:

```text
ESP persistent/default UART = 9600
UNTool owns Wi-Fi + preferred host + TLS client certificate
auto-opened SSL connection
ROM sends certificate-only 14-byte Room identify/probe
optional UART_CUR increase after successful login
```

The legacy helper remains source-compatible for an older game that has not yet
been migrated:

```c
#include "UzenetCredentials.h"

u8 device_code[UZENET_DEVICE_CODE_LEN];
if(!UzenetCredentials_ReadDeviceCode(device_code)){
    /* legacy client has no configured credential */
}
```

That compatibility source should not be used for new UzeNet clients and should
not cause a game to issue `UART_DEF`, choose a UzeNet hostname, or configure its
own TLS connection.

The compact Room matchmaking protocol itself is independent of authentication.
A migrated game may still compile with:

```make
CFLAGS += -DUN_PROBE_MODE=PROBE_MODE_JOIN_ANY_DEFAULT
```

and use `Uzenet_MatchReady()`, `Uzenet_MatchStarted()`, slot count/local slot,
and seed/rules data exactly as before after certificate-only authentication.
