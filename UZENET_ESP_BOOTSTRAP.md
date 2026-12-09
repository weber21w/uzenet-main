# UzeNet ESP8266 bootstrap contract — Provisioning V2

Provisioning V2 targets stock Espressif ESP8266 **ESP-AT 2.3.0.0**. There is no
custom UzeNet ESP firmware or custom AT command.

## Persistent state owned by UNTool

UNTool provisions:

- saved Wi-Fi settings;
- persistent UART default of 9600 baud;
- ESP-AT `client_ca`, `client_cert`, and `client_key` named PKI partitions;
- the preferred UzeNet hostname/SNI;
- mutual-TLS runtime policy;
- reconnect interval;
- saved SSL passthrough link to Room TCP 34567.

The runtime `client_ca` image contains two independent roots: CA ID 0 is the
enrollment root and CA ID 1 is the long-lived Room/runtime root. Enrollment-root
rotation therefore does not invalidate deployed saved Room links.

UNTool persists the runtime equivalent of:

```text
AT+SYSSTORE=1
AT+CIPMUX=0
AT+CIPMODE=1
AT+CIPSSLCCONF=3,0,1
AT+CIPSSLCSNI="<host>"
AT+CIPRECONNINTV=10
AT+CIPSNTPCFG=1,0
AT+UART_DEF=9600,8,1,0,0
AT+SAVETRANSLINK=1,"<host>",34567,"SSL"
```

After reset, ESP-AT joins Wi-Fi, establishes the saved mutually authenticated
TLS connection and enters UART passthrough. Reconnection is firmware-owned.

## Normal game startup

A game does not issue any AT connection command. It starts at 9600 and sends one
raw byte:

```text
game -> 0x37 LINK_PING
Room -> 0x38 LINK_PONG
```

Room sends `0x38` only after the TLS client certificate maps to an active UzeNet
identity with Room permission. A missing/invalid reply means the title should
run UNTool. After readiness, the normal 14-byte ROM/RSVP probe is sent directly
on the same raw TLS stream.

Consecutive readiness probes are intentionally harmless: once the certificate
is authorized, Room answers each `0x37` until the first real Room command.

## Temporary AT command access

Programs that need AT mode may leave passthrough with ESP-AT's guarded `+++`
sequence. The shared boot client waits more than 20 ms around the escape and at
least one second before sending an AT command. `AT+CIPSEND` re-enters passthrough
without deliberately closing the saved SSL socket.

This is used for a live `UART_CUR` speed increase by high-bandwidth programs.
Persistent networking and `UART_DEF` remain UNTool-owned.

## Firmware recovery

Recovery firmware is self-contained in `UN_TOOL.UZE`. Its UZE dependency begins
at byte 61,952 and is always 4,194,816 bytes: one 512-byte `UZFW2` header followed
by a fixed 4 MiB firmware slot. The active image is 4,256,768 bytes; internal staging and a journal bring
the complete fixed-size UZE to 8,514,048 bytes. The header carries the actual approved factory-image length and hashes, so
UNTool flashes only the meaningful image bytes and ignores the `0xff` reserve.

The UzeNet server keeps the pinned approved ESP-AT factory image in its firmware
cache. If the cache is missing or corrupt, `uzenet-firmware sync` obtains the
pinned official archive and atomically reconstructs the canonical dependency. A
newer upstream release is not selected automatically; changing the approved
version is an explicit release decision.

See `PROVISIONING_PROTOCOL_V2.md` and the matching machine-readable contract for
values that are frozen for V2.
