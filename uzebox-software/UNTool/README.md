# UNTool — UzeNet ESP8266 provisioning/recovery

UNTool is the Uzebox-side setup utility for stock Espressif **ESP8266 ESP-AT
2.3.0.0** and UzeNet Provisioning V2.

A normal first-time setup is:

1. configure/select Wi-Fi;
2. enter the one-use UzeNet invitation code received by forum PM;
3. UNTool installs the UzeNet trust roots and unique client credential;
4. it saves the mutual-TLS `SAVETRANSLINK` Room connection and persistent
   9600-baud UART default;
5. after reset it verifies the raw saved-TLS stream with `0x37 -> 0x38` and the
   normal certificate-only Room probe.

ACCOUNT invitations display the account recovery code. DEVICE and
REPLACE/RECOVER invitations use the same provisioning flow without replacing
that account recovery code.

## Build

Place this directory at `demos/UNTool` in a normal Uzebox checkout:

```sh
cd demos/UNTool/default
make clean && make
```

The linked AVR image still needs its real avr-gcc flash/SRAM report and physical
hardware validation.

## Self-contained firmware dependency

The release `UN_TOOL.UZE` contains its own ESP-AT recovery firmware. packrom's
full 60 KiB program region ends at absolute UZE offset **61,952**. A fixed
**4,194,816-byte** dependency follows:

```text
512-byte UZFW2 header
4,194,304-byte (4 MiB) firmware slot
```

The complete release `UN_TOOL.UZE` is therefore always **4,256,768 bytes**.
`UZFW2` stores the actual factory-image length, CRC32, SHA-256, ESP-AT version,
and module. Unused slot bytes are `0xff`. Firmware growth anywhere up to 4 MiB
does not change the UZE file length or FAT allocation.

The current approved image is Espressif's combined `factory_WROOM-02.bin` from
`ESP-WROOM-02-AT-V2.3.0.0.zip`. The UzeNet server keeps the canonical copy and
fixed dependency:

```sh
sudo uzenet-firmware status
sudo uzenet-firmware sync
```

To create release media after building the AVR ROM:

```sh
make sd-release \
  UZCA=/etc/uzenet/enrollment/UZCA.BIN \
  ESPAT23_DEP=/path/to/ESPAT23.DEP
```

The default `ESPAT23_DEP` path is the server cache path
`/var/lib/uzenet/firmware/esp8266/esp-at-2.3.0.0/ESPAT23.DEP`. For an offline
factory image, `make firmware-dependency
ESPAT23_FACTORY=/path/to/factory_WROOM-02.bin` builds the same fixed container.

Release media needs only:

```text
/UN_TOOL.UZE
/UZCA.BIN
/SHA256SUMS.txt
```

`UZCA.BIN` remains separate because it is server-specific public trust material,
not ESP firmware.

## Firmware recovery

**Validate Embedded FW** verifies:

- exact 4,256,768-byte UZE size;
- `UZFW2` format/geometry;
- declared image length within the 4 MiB slot and detected ESP flash;
- CRC32 of the actual embedded image.

Only after validation does **Flash Firmware** / **Full Recovery** enter the
ESP8266 ROM loader. UNTool opens its own `UN_TOOL.UZE`, seeks to the embedded
factory image, and streams only the declared image length to flash address zero
in 1 KiB ROM-loader blocks. The 4 MiB padding is never transmitted.

## Invitation enrollment

V2 enrollment uses named ESP-AT PKI partitions rather than hardcoded flash
addresses:

- `client_ca`: enrollment CA ID 0 + long-lived Room/runtime CA ID 1;
- `client_cert`: device certificate ID 0;
- `client_key`: device private key ID 0.

UNTool writes these with `AT+SYSFLASH`. Normal credential provisioning does
not require ESP ROM flash mode.

After enrollment runtime settings are equivalent to:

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

Normal games therefore start on an already-connected raw mutual-TLS stream.
They can send `0x37` and require `0x38`; failure should hand control to
UNTool. A program that needs AT mode may use the guarded `+++` escape, issue
commands, then `AT+CIPSEND` to return to the same passthrough socket.

## Validation status

Host regressions cover the fixed embedded dependency, exact UZE packaging,
firmware CRC validation, ESP8266 ROM protocol, named `SYSFLASH` PKI writes,
V2 enrollment, saved mutual-TLS configuration, raw link readiness probing, and
the frozen server/ESP contract.

Physical ESP-12F/SD/Bootloader testing and the final AVR link/size report remain
required.

See `PROVISIONING_PROTOCOL_V2.md` and `provisioning_contract.json` for the frozen
V2 network/provisioning values.
