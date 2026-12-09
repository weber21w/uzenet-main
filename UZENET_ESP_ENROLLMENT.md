# UzeNet UNTool invitation enrollment — Provisioning V2

Provisioning V2 targets stock Espressif ESP8266 **ESP-AT 2.3.0.0**. A new user
can complete the entire UzeNet signup from UNTool after receiving a one-use
forum PM invitation code. No web signup, reusable device code, or manual
certificate file is required.

## Invitation types

- **ACCOUNT** — create a new account and first device; returns the account's
  one-time recovery code.
- **DEVICE** — add another device to an existing account; recovery code is
  unchanged.
- **REPLACE/RECOVER** — replace/renew one existing device. The old credential
  remains valid until the new key proves possession, then the swap is committed
  transactionally.

Invitation state remains `NEW -> ENROLLING -> ACTIVE`. During `ENROLLING`, the
same PM code returns the exact same pending credential after interruption.

## Trust roots and named ESP-AT PKI partitions

`/UZCA.BIN` is a modern ESP-AT `client_ca` image with two public CA records:

- CA ID 0 — enrollment root for TCP 34568 and temporary rotation bridge 34569;
- CA ID 1 — long-lived Room/runtime root for saved TCP 34567.

UNTool installs it into named partition `client_ca` with `AT+SYSFLASH`. The
enrollment response contains a `UZP2` credential wrapper holding complete
`client_cert` and `client_key` PKI images, both at ID 0. Those images are also
installed by partition name with `AT+SYSFLASH`; V2 does not freeze physical ESP
flash addresses.

The server stores only non-secret certificate metadata and the SPKI SHA-256
identity. The generated private key exists in a mode-0600 temporary enrollment
bundle only until activation/terminal invitation state.

## Enrollment wire and transport

Request:

```text
UZENROLL2 <forum-PM-code>\n
```

Response magic/version are `UZE2` / 2. The ten-byte response header and maximum
4096-byte credential field are frozen by Provisioning V2. The full response is
staged in 128 KiB SPI RAM bank 1 at `0xE000`, maximum 4608 bytes.

Before sending the PM code, UNTool ensures AT command mode. If the ESP booted
into its saved passthrough link, UNTool uses the guarded `+++` escape, waits at
least one second, then closes the runtime connection. It configures temporary
server-authenticated TLS using CA ID 0 and opens `<host>:34568`. During an
enrollment-root rollover, a release containing the new CA may fall back to
`<host>:34569`.

The PM code is sent only after TLS server authentication succeeds.

## Successful provisioning

After installing `client_cert` and `client_key`, UNTool persists the runtime
configuration equivalent to:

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

It resets the ESP and reopens the AVR UART at 9600. ESP-AT joins saved Wi-Fi,
establishes the saved mutual-TLS Room connection, and enters passthrough.
UNTool verifies the raw stream with `0x37 -> 0x38`, then sends the normal
14-byte certificate-only Room probe. That first successful Room proof activates
the pending ACCOUNT/DEVICE/REPLACE invitation.

Normal games thereafter contain no hostname/TLS connection logic: they perform
the same raw readiness ping and Room identity directly on the saved TLS stream.

## Root and certificate lifecycle

The enrollment root and runtime root are deliberately separate. Rotating CA ID 0
therefore does not invalidate deployed saved Room connections using CA ID 1.
Routine Room leaf renewal is signed by the stable runtime root and requires no
UNTool update.

A corrupt/lost client credential or replacement ESP is repaired with a
REPLACE/RECOVER invitation. Enrollment itself uses server-only authentication and
does not require the old client credential to be readable.

## Firmware recovery

UNTool separately retains bare-ROM firmware recovery, but release media no
longer needs a second ESP firmware file. `UN_TOOL.UZE` is padded through the
normal 60 KiB Uzebox program area and carries one fixed-size UZE dependency:

- dependency offset: 61,952 bytes from the start of the UZE;
- 512-byte `UZFW2` metadata header;
- 4 MiB firmware slot;
- total dependency size: 4,194,816 bytes;
- fixed `UN_TOOL.UZE` size: 8,514,048 bytes, including internal update storage.

The metadata records the actual approved factory-image length, CRC32 and SHA-256.
UNTool validates the outer file geometry and image CRC before destructive ROM
flashing and sends only the declared image bytes; unused slot bytes stay `0xff`.
The server maintains the pinned UzeNet-approved Espressif factory image and can
rebuild this dependency if its local cache is absent or invalid.

Firmware recovery is distinct from normal certificate provisioning: PKI updates
use named `SYSFLASH` partitions while ESP-AT is running; entering ROM boot mode is
needed only for full firmware recovery.

## UART ownership

UNTool is the only component that writes persistent `UART_DEF=9600`. A title
may temporarily raise the live rate using `UART_CUR`. The shared boot helper
escapes passthrough with guarded `+++`, switches the live UART, then executes
`AT+CIPSEND` to re-enter the same saved TLS connection.

## Frozen contract

`uzenet-api/PROVISIONING_PROTOCOL_V2.md` and
`uzenet-api/provisioning_contract.json` define the release contract. Changing
wire magic/version, ports, CA indices, named partitions, saved-link mode, raw
health bytes, UART ownership, or SPI staging layout requires Provisioning V3.
