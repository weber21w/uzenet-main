# Espressif ESP8266 NonOS AT 1.7.5

Unmodified files from Espressif's final ESP8266 NonOS AT release,
`ESP8266_NonOS_AT_Bin_V1.7.5_1.zip` (ESP8266_NonOS_SDK V3.0.5, 2021-10-18).
`PROVENANCE.json` records the download URL, the archive SHA-256 and each file's
SHA-256. These files are Espressif's, distributed under the ESPRESSIF MIT
License of ESP8266_NonOS_SDK
(https://github.com/espressif/ESP8266_NONOS_SDK/blob/master/LICENSE), which
permits redistribution for use with Espressif chips.

UN_TOOL's **Tools > Restore Espressif FW** installs them. `tools/esp_extras.py`
bundles the boot loader, the 1024+1024 `user1` image, the init data and a byte
patch that turns that `user1` into the 512+512 one (the two differ in 66 bytes),
so both layouts fit the spare space of `UN_TOOL.UZE` without changing its size.

Vendor flash layout, which the installer uses after erasing the whole chip
(the erase stands in for `blank.bin`):

| Flash | boot_v1.7.bin | user1 | esp_init_data_default_v08.bin |
| --- | --- | --- | --- |
| 1 MiB (512+512) | 0x0 | `user1.1024.new.2.bin` at 0x1000 | 0xFC000 |
| 2/4 MiB (1024+1024) | 0x0 | `user1.2048.new.5.bin` at 0x1000 | 0x1FC000 |

The boot header is set to DIO, 40 MHz and the map's flash size, as Espressif's
download tool does. The 1024+1024 image is used on 4 MiB modules too: this
release has no 4 MiB map.
