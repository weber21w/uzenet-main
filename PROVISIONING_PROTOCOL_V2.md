# UzeNet provisioning protocol V2

V2 targets stock Espressif ESP8266 ESP-AT 2.3.0.0. It replaces the unreleased Provisioning V1 contract; there is no on-wire V1
compatibility mode.

## Trust and connection ownership

UNTool owns Wi-Fi, PKI installation, server selection, saved SSL transport and
the persistent 9600-baud UART default. Normal games do not contain the UzeNet
hostname and do not issue `CIPSTART`, length-prefixed `CIPSEND`, or parse `+IPD`
while the saved link remains in passthrough mode.

`client_ca` is an ESP-AT PKI image containing two CA records:

- CA 0: enrollment root, used for TCP 34568 and temporary rotation port 34569;
- CA 1: long-lived Room/runtime root, used for saved TCP 34567.

Enrollment uses `CIPSSLCCONF=2,0,0`. Runtime uses mutual TLS
`CIPSSLCCONF=3,0,1`, with client certificate/key index 0 and runtime CA index 1.
`client_cert` and `client_key` each contain exactly one ESP-AT PKI record at ID 0.
UNTool addresses all three partitions by name through `AT+SYSFLASH`; V2 does
not freeze physical flash offsets.

## Enrollment wire

Request: `UZENROLL2 <forum-PM-code>\n`

Response header remains ten bytes but is identified by `UZE2`, version 2. The
credential payload is a `UZP2` wrapper containing complete ESP-AT v2.3
`client_cert` and `client_key` PKI partition images. The response remains staged
in SPI RAM bank 1 at 0xE000 with a 4608-byte maximum.

## Saved runtime link

After successful enrollment UNTool persists the runtime settings equivalent to:

```
AT+SYSSTORE=1
AT+CIPMUX=0
AT+CIPMODE=1
AT+CIPSSLCCONF=3,0,1
AT+CIPSSLCSNI="<uzenet-host>"
AT+CIPRECONNINTV=10
AT+CIPSNTPCFG=1,0
AT+UART_DEF=9600,8,1,0,0
AT+SAVETRANSLINK=1,"<uzenet-host>",34567,"SSL"
```

After reboot the ESP joins saved Wi-Fi, establishes mutual TLS and enters raw
passthrough. A ROM can send byte `0x37` (`LINK_PING`) immediately. Room returns
`0x38` (`LINK_PONG`) only after the TLS client certificate maps to an active
account with Room permission. The ROM then sends the normal certificate-only
ROM/RSVP probe on the same stream.

A program that needs AT command mode may leave passthrough using the guarded
`+++` sequence, issue AT commands, then use `AT+CIPSEND` to re-enter passthrough
without deliberately closing the existing socket.


## Self-contained recovery firmware dependency

Release media packages the approved ESP8266 ESP-AT recovery image inside
`UN_TOOL.UZE` itself. Dependency byte zero is fixed at absolute UZE offset
61,952 (512-byte header + 61,440-byte program region). The dependency is always
4,194,816 bytes: a 512-byte `UZFW2` header followed by a fixed 4 MiB firmware
slot. The active image is 4,256,768 bytes. Reserved update storage follows,
making the complete file exactly 8,514,048 bytes. Its fixed staging area
and journal allow in-place updates without resizing or changing the FAT chain.

`UZFW2` records the actual factory-image length, CRC32, SHA-256, approved ESP-AT
version and module. UNTool validates the fixed outer UZE size, geometry and
CRC before erasing the ESP, then flashes only the declared image length at ESP
flash address zero. Unused firmware-slot bytes are `0xff`. Firmware growth up to
4 MiB never changes the FAT allocation of `UN_TOOL.UZE`.

The current approved source image is Espressif's combined
`factory_WROOM-02.bin` from `ESP-WROOM-02-AT-V2.3.0.0.zip`. The UzeNet server
keeps a canonical cached copy and fixed `ESPAT23.DEP`; `uzenet-firmware sync`
downloads/rebuilds it when missing.

## Frozen V2 values

The machine-readable `uzenet-api/provisioning_contract.json` is authoritative.
Changing wire magic/version, ports, CA indices, named PKI partitions, saved-link
mode, link health bytes, UART ownership or SPI staging layout requires an
explicit provisioning V3.
