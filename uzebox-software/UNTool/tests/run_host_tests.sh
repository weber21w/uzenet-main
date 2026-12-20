#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
python3 tests/build_layout_test.py
python3 tests/test_sd_release_builder.py
python3 tests/test_provisioning_contract.py

for source in \
	UNTool.c platform_uart.c platform_sd.c esp_cfg.c esp_hw.c \
	esp_flash_layout.c esp_at_cmd.c esp_sysflash.c esp_at_escape.c esp_rom.c \
	esp_wifi_scan.c esp_validate.c esp_recovery.c ui_log.c input_text.c \
	uzenet_config.c uzenet_ca.c uzenet_enroll.c uzenet_cert.c uzenet_assoc.c
do
	cc -std=gnu99 -Wall -Wextra -Werror \
		-DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24 \
		-Itests/fake -I. -fsyntax-only "$source"
done

cc -std=gnu99 -Wall -Wextra -Werror \
	-Itests/fake -I. \
	tests/rom_protocol_host_test.c esp_rom.c \
	-o tests/rom_protocol_host_test
./tests/rom_protocol_host_test
rm -f tests/rom_protocol_host_test

cc -std=gnu99 -Wall -Wextra -Werror \
	-Itests/fake -I. \
	tests/firmware_dependency_host_test.c esp_validate.c \
	-o tests/firmware_dependency_host_test
./tests/firmware_dependency_host_test
rm -f tests/firmware_dependency_host_test

cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections \
	-DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24 \
	-Itests/fake -I. \
	tests/wifi_scan_parser_test.c esp_wifi_scan.c \
	-Wl,--gc-sections -o tests/wifi_scan_parser_test
./tests/wifi_scan_parser_test
rm -f tests/wifi_scan_parser_test

cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections \
	-fsanitize=address,undefined -fno-omit-frame-pointer \
	-Itests/fake -I. \
	tests/uzenet_enroll_parser_test.c uzenet_enroll.c \
	-Wl,--gc-sections -fsanitize=address,undefined -o tests/uzenet_enroll_parser_test
./tests/uzenet_enroll_parser_test
rm -f tests/uzenet_enroll_parser_test

cc -std=gnu99 -Wall -Wextra -Werror \
	-Itests/fake -I. \
	tests/uzenet_enroll_download_test.c uzenet_enroll.c \
	-o tests/uzenet_enroll_download_test
./tests/uzenet_enroll_download_test
rm -f tests/uzenet_enroll_download_test

cc -std=gnu99 -Wall -Wextra -Werror \
	-Itests/fake -I. \
	tests/uzenet_config_host_test.c uzenet_config.c \
	-o tests/uzenet_config_host_test
./tests/uzenet_config_host_test
rm -f tests/uzenet_config_host_test


cc -std=gnu99 -Wall -Wextra -Werror \
	-Itests/fake -I. \
	tests/esp_sysflash_host_test.c esp_sysflash.c \
	-o tests/esp_sysflash_host_test
./tests/esp_sysflash_host_test
rm -f tests/esp_sysflash_host_test

cc -std=gnu99 -Wall -Wextra -Werror \
	-Itests/fake -I. \
	tests/uzenet_ca_host_test.c uzenet_ca.c \
	-o tests/uzenet_ca_host_test
./tests/uzenet_ca_host_test
rm -f tests/uzenet_ca_host_test

cc -std=gnu99 -Wall -Wextra -Werror \
	-Itests/fake -I. \
	tests/uzenet_cert_host_test.c uzenet_cert.c \
	-o tests/uzenet_cert_host_test
./tests/uzenet_cert_host_test
rm -f tests/uzenet_cert_host_test

cc -std=gnu99 -Wall -Wextra -Werror \
	-Itests/fake -I. \
	tests/uzenet_assoc_host_test.c uzenet_assoc.c \
	-o tests/uzenet_assoc_host_test
./tests/uzenet_assoc_host_test
rm -f tests/uzenet_assoc_host_test
