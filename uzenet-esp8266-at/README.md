# UzeNet ESP8266 NONOS AT 1.7 auto-link extension

This overlay targets Espressif `ESP8266_NONOS_SDK` **v3.0**, whose bundled AT
firmware is AT **1.7.0.0**. It keeps Espressif's normal AT/TLS implementation and
adds one command:

```text
AT+UZENET="preferred.host.name"   save/enable boot SSL host
AT+UZENET?                        show saved host/state
AT+UZENET                         attempt the saved connection now
AT+UZENET=0                       disable boot SSL connection
```

At boot the extension waits until the saved Wi-Fi station reaches
`STATION_GOT_IP`, then internally injects these ordinary AT commands through
Espressif's `at_fake_uart_rx()` API:

```text
AT+CIPSSLCCONF=1
AT+CIPMUX=0
AT+CIPMODE=0
AT+CIPSTART="SSL","<saved-host>",34567
```

The normal AT firmware therefore performs TLS, loads the normal client
certificate/private-key partition, and writes its normal `CONNECT` indication to
UART. New Uzebox clients can start at the fixed 9600-baud default, wait for
`CONNECT`, and immediately send `UN_CMD_ROM_IDENTIFY`.

The preferred host is stored in a dedicated 4 KiB customer sector at `0xF8000`.
The overlay adds that sector to the v3.0 AT partition table as
`SYSTEM_PARTITION_CUSTOMER_BEGIN`. It does not overlap the AT 1.7 SSL client CA
(`0xFB000`), client cert/key (`0xFC000`), or AT parameter (`0xFD000`) areas.

## Reproducible build and SD staging

Use Espressif `ESP8266_NONOS_SDK` v3.0 and the Xtensa toolchain required by that
SDK. One command verifies the tree, applies the overlay, builds AT, and stages
the result directly in UNTool's SD layout:

```sh
# 2 MiB ESP-12-style module, 1024+1024 map
./build_uzenet_at.sh /path/to/ESP8266_NONOS_SDK 5

# 4 MiB module, 1024+1024 map
./build_uzenet_at.sh /path/to/ESP8266_NONOS_SDK 6
```

An optional third argument chooses another `ESP8266/AT17` output directory. The
build uses `BOOT=new APP=1 SPI_SPEED=40 SPI_MODE=DIO` and the selected
`SPI_SIZE_MAP`. `verify_sdk_v3.py` rejects a mismatched SDK before modifying it.

`stage_sd.py` deliberately renames the SDK output to FAT-friendly generic names:

```text
BOOT.BIN
USER1.BIN
INIT.BIN
BLANK.BIN
MAP.TXT
INFO.TXT
```

`MAP.TXT` records a CRC32 and exact byte count for every image, so UNTool can
reject incomplete or stale SD copies before entering ROM flash mode. The same
UNTool code therefore handles map 5 and map 6 without embedding SDK output
filenames such as `user1.2048.new.5.bin`.

For manual development the lower-level steps remain available:

```sh
python3 verify_sdk_v3.py /path/to/ESP8266_NONOS_SDK
python3 apply_overlay.py /path/to/ESP8266_NONOS_SDK
python3 stage_sd.py /path/to/ESP8266_NONOS_SDK --map 5 --output /path/to/ESP8266/AT17
```

## UART contract

UNTool always saves `AT+UART_DEF=9600,8,1,0,0`. Programs may use
`AT+UART_CUR=...` after startup when they require more throughput, but must never
change `UART_DEF`. A program that voluntarily hands control to another ROM should
restore the current rate to 9600 first; an ESP reset/power cycle also returns to
the persistent 9600 default.

## Status

The extension is source-complete but not hardware-verified here. The first real
ESP test should verify the generated AT image, RSA-2048 client credential loading,
and the automatic `CONNECT` indication after power-up.
