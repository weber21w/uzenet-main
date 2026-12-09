# UzeNet provisioning protocol V2

V2 uses the ESP-AT 2.3.0.0 provisioning interface retained by the custom Uzenet UART-v4 firmware. It replaces the unreleased Provisioning V1 contract; there is no on-wire V1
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
slot. The active image is 4,256,768 bytes. A reserved 4,256,768-byte update staging
area and a 512-byte recovery journal bring the fixed file size to 8,514,048 bytes.
The firmware, terminal and trust-root offsets are unchanged. Self-update writes
within this allocation without resizing or replacing the FAT cluster chain.

`UZFW2` records the actual factory-image length, CRC32, SHA-256, approved ESP-AT
version and module. UNTool validates the fixed outer UZE size, geometry and
CRC before erasing the ESP, then flashes only the declared image length at ESP
flash address zero. Unused bytes outside the firmware, terminal and root
reservations are `0xff`. Images must fit their reservations; the UZE length
remains fixed.

This client installs `UZENET4.DEP`, produced from the verified custom firmware
build by `tools/build_uzenet_dependency.py`. Its factory image is 2 MiB and
excludes development credentials and NVS. The header marker `UZNETFW4` at byte
104 distinguishes it from a stock ESP-AT package; bytes 112-143 record the custom
application SHA-256. Installation clears stored Wi-Fi settings and credentials.
These package metadata additions do not change the V2 enrollment wire protocol.

The optional `UZFW1M01` header extension selects a separate single-slot image
for detected 1 MiB modules. Its layout is described in `BROWSER_PAIRING.md`.
Named PKI partitions and the enrollment wire protocol remain unchanged.

## Frozen V2 values

The machine-readable `uzenet-api/provisioning_contract.json` is authoritative.
Changing wire magic/version, ports, CA indices, named PKI partitions, saved-link
mode, link health bytes, UART ownership or SPI staging layout requires an
explicit provisioning V3.

## Optional browser pairing and embedded roots

`BROWSER_PAIRING.md` defines the optional UZPAIR2 requests and UZE trust-root
extension. Ordinary UZENROLL2 enrollment, PKI layout, ports and activation are
unchanged. The release now embeds public trust roots; `/UZCA.BIN` is an optional
explicit override. The client also sets `AT+CIPSSLCCN` to the selected hostname
before enrollment/runtime TLS connections.

## Optional account extension

`UZACCOUNT2` adds in-console login and verified-email signup over the same
server-authenticated TLS socket. Existing invitation/pairing messages remain
unchanged. See [ACCOUNT_SIGNUP.md](ACCOUNT_SIGNUP.md) for request framing,
response statuses, limits, and configuration.
