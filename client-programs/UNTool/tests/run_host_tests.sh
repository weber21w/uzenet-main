#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
python3 ../../custom-firmware/tools/check_nothrow_alloc.py
python3 ../../custom-firmware/tests/test_nano_profile.py
python3 ../../custom-firmware/tools/check_feature_policy.py
python3 tests/build_layout_test.py
python3 tests/test_ssl_import.py
cc -std=gnu99 -Wall -Wextra -Werror -fsanitize=address,undefined -DSCREEN_TILES_V=24 -Itests/fake -I. tests/ssl_import_ui_test.c ssl_import_ui.c -o /tmp/untool-ssl-import-ui-test
/tmp/untool-ssl-import-ui-test
python3 tests/test_sd_release_builder.py
python3 tests/test_prepare_release.py
python3 tests/test_firmware_profile_parity.py
python3 tests/test_flash_confirmation.py
python3 tests/test_provisioning_contract.py
python3 tests/test_serial_dump.py
python3 tests/test_serial_dump_ring.py
python3 tests/test_hsync_as.py
python3 tests/test_serial_dump_files.py
cc -std=gnu99 -Wall -Wextra -Werror -DSCREEN_TILES_V=24 -fsanitize=address,undefined -Itests/fake -I. tests/ram_probe_test.c ram_probe.c ram_tools.c -o /tmp/untool-ram-probe-test
/tmp/untool-ram-probe-test
cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -fsanitize=address,undefined \
    -Itests/fake -I. tests/tool_update_check_test.c tool_update_check.c \
    -Wl,--gc-sections -o /tmp/untool-version-check-test
/tmp/untool-version-check-test
cc -std=gnu99 -Wall -Wextra -Werror -DSCREEN_TILES_H=86 -fsanitize=address,undefined -Itests/fake -I. tests/console_history_test.c -o /tmp/untool-history-test
/tmp/untool-history-test
cc -std=gnu99 -Wall -Wextra -Werror -fsanitize=address,undefined -Itests/fake -I. tests/ip_address_test.c ip_address.c -o /tmp/untool-ip-family-test
/tmp/untool-ip-family-test
cc -std=gnu99 -Wall -Wextra -Werror -fsanitize=address,undefined -Itests/fake -I. tests/tls_connect_test.c esp_tls_connect.c -o /tmp/untool-tls-family-test
/tmp/untool-tls-family-test
cc -std=gnu99 -Wall -Wextra -Werror -fsanitize=address,undefined -Itests/fake -I. tests/bootloader_test.c bootloader.c -o /tmp/untool-bootloader-test
/tmp/untool-bootloader-test
cc -std=gnu99 -Wall -Wextra -Werror -fsanitize=address,undefined -Itests/fake -I. tests/diagnostics_test.c diagnostics.c -o /tmp/untool-diagnostics-test
/tmp/untool-diagnostics-test
python3 tests/test_diagnostic_export_files.py
cc -std=gnu99 -Wall -Wextra -Werror -Wno-misleading-indentation -fsanitize=address,undefined -Itests/fake -I. tests/network_ota_test.c network_ota.c -o /tmp/untool-network-ota-test
/tmp/untool-network-ota-test
cc -std=gnu99 -Wall -Wextra -Werror -Wno-misleading-indentation -fsanitize=address,undefined -Itests/fake -I. tests/remote_help_test.c remote_help.c remote_help_state.c -o /tmp/untool-remote-help-test
/tmp/untool-remote-help-test
cc -std=gnu99 -Wall -Wextra -Werror -fsanitize=address,undefined -Itests/fake -I. tests/remote_help_state_test.c remote_help_state.c -o /tmp/untool-help-state-test
/tmp/untool-help-state-test
cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -fdata-sections -fsanitize=address,undefined -Itests/fake -I. tests/saved_wifi_test.c esp_at_cmd.c ip_address.c -Wl,--gc-sections -o /tmp/untool-saved-wifi-test
/tmp/untool-saved-wifi-test
python3 tests/test_startup_update.py
cc -std=gnu99 -Wall -Wextra -Werror -DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24 \
    -ffunction-sections -fdata-sections -fsanitize=address,undefined -Itests/fake -I. \
    tests/console_mode_test.c console_history.c -Wl,--gc-sections -o /tmp/untool-console-mode-test
/tmp/untool-console-mode-test
cc -std=gnu99 -Wall -Wextra -Werror -DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24 \
    -ffunction-sections -fdata-sections -fsanitize=address,undefined -Itests/fake -I. \
    tests/mode_status_ui_test.c ui_log.c -Wl,--gc-sections -o /tmp/untool-mode-status-test
/tmp/untool-mode-status-test

for source in \
	UNTool.c platform_uart.c platform_sd.c esp_cfg.c esp_hw.c \
	esp_flash_layout.c esp_at_cmd.c ip_address.c esp_sysflash.c esp_at_escape.c esp_rom.c \
	esp_wifi_scan.c wifi_cfg_import.c esp_validate.c esp_recovery.c ui_log.c input_text.c input_keyboard.c input_pad.c \
	esp_device.c account_tools.c uzenet_config.c uzenet_ca.c uzenet_enroll.c uzenet_cert.c uzenet_assoc.c
do
	cc -std=gnu99 -Wall -Wextra -Werror \
		-DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24 \
		-Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c -fsyntax-only "$source"
done

cc -std=gnu99 -Wall -Wextra -Werror \
	-Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
	tests/rom_protocol_host_test.c esp_rom.c \
	-o tests/rom_protocol_host_test
./tests/rom_protocol_host_test
rm -f tests/rom_protocol_host_test
cc -std=gnu99 -Wall -Wextra -Werror -DUNTOOL_ESP32C3 \
    -Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
    tests/rom_protocol_host_test.c esp_rom.c -o tests/rom_protocol_host_test
./tests/rom_protocol_host_test
rm -f tests/rom_protocol_host_test

cc -std=gnu99 -Wall -Wextra -Werror \
	-Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
	tests/firmware_dependency_host_test.c esp_validate.c \
	-o tests/firmware_dependency_host_test
./tests/firmware_dependency_host_test
rm -f tests/firmware_dependency_host_test
cc -std=gnu99 -Wall -Wextra -Werror -DUNTOOL_ESP32C3 \
    -Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
    tests/firmware_dependency_host_test.c esp_validate.c -o tests/firmware_dependency_host_test
./tests/firmware_dependency_host_test
rm -f tests/firmware_dependency_host_test

cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections \
	-DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24 \
	-Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
	tests/wifi_scan_parser_test.c esp_wifi_scan.c \
	-Wl,--gc-sections -o tests/wifi_scan_parser_test
./tests/wifi_scan_parser_test
rm -f tests/wifi_scan_parser_test

cc -std=gnu99 -Wall -Wextra -Werror -DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24 \
    -ffunction-sections -fdata-sections -Itests/fake -I. \
    tests/wifi_scan_capture_test.c -Wl,--gc-sections -o tests/wifi_scan_capture_test
./tests/wifi_scan_capture_test
rm -f tests/wifi_scan_capture_test

cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections \
	-fsanitize=address,undefined -fno-omit-frame-pointer \
	-Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
	tests/uzenet_enroll_parser_test.c uzenet_enroll.c uzenet_cert.c \
	-Wl,--gc-sections -fsanitize=address,undefined -o tests/uzenet_enroll_parser_test
./tests/uzenet_enroll_parser_test
rm -f tests/uzenet_enroll_parser_test

cc -std=gnu99 -Wall -Wextra -Werror -DESP_CONSOLE_STANDALONE \
    -Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
    tests/uzenet_enroll_parser_test.c uzenet_enroll.c uzenet_cert.c \
    -o tests/uzenet_enroll_parser_test
./tests/uzenet_enroll_parser_test
rm -f tests/uzenet_enroll_parser_test


cc -std=gnu99 -Wall -Wextra -Werror \
	-Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
	tests/uzenet_enroll_download_test.c uzenet_enroll.c \
	-o tests/uzenet_enroll_download_test
./tests/uzenet_enroll_download_test
rm -f tests/uzenet_enroll_download_test

cc -std=gnu99 -Wall -Wextra -Werror -DESP_CONSOLE_STANDALONE \
    -Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
    tests/uzenet_enroll_download_test.c uzenet_enroll.c \
    -o tests/uzenet_enroll_download_test
./tests/uzenet_enroll_download_test
rm -f tests/uzenet_enroll_download_test


cc -std=gnu99 -Wall -Wextra -Werror \
	-Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
	tests/uzenet_config_host_test.c uzenet_config.c \
	-o tests/uzenet_config_host_test
./tests/uzenet_config_host_test
rm -f tests/uzenet_config_host_test


cc -std=gnu99 -Wall -Wextra -Werror \
	-Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
	tests/esp_sysflash_host_test.c esp_sysflash.c \
	-o tests/esp_sysflash_host_test
./tests/esp_sysflash_host_test
rm -f tests/esp_sysflash_host_test

cc -std=gnu99 -Wall -Wextra -Werror \
	-Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
	tests/uzenet_ca_host_test.c uzenet_ca.c \
	-o tests/uzenet_ca_host_test
./tests/uzenet_ca_host_test
rm -f tests/uzenet_ca_host_test

cc -std=gnu99 -Wall -Wextra -Werror \
	-Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
	tests/uzenet_cert_host_test.c uzenet_cert.c \
	-o tests/uzenet_cert_host_test
./tests/uzenet_cert_host_test
rm -f tests/uzenet_cert_host_test

cc -std=gnu99 -Wall -Wextra -Werror \
	-Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
	tests/uzenet_assoc_host_test.c uzenet_assoc.c \
	-o tests/uzenet_assoc_host_test
./tests/uzenet_assoc_host_test
rm -f tests/uzenet_assoc_host_test

cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
 tests/firmware_identity_test.c esp_at_cmd.c esp_coproc_ctl.c ip_address.c uzenet_config.c -Wl,--gc-sections -o tests/firmware_identity_test
./tests/firmware_identity_test
rm -f tests/firmware_identity_test

cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
 tests/recovery_gate_test.c esp_recovery.c esp_flash_layout.c -Wl,--gc-sections -o tests/recovery_gate_test
./tests/recovery_gate_test
rm -f tests/recovery_gate_test

cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -Itests/fake -I. -ffunction-sections -Wl,--gc-sections input_pad.c \
 tests/wifi_connect_test.c esp_at_cmd.c ip_address.c esp_at_escape.c -Wl,--gc-sections -o tests/wifi_connect_test
./tests/wifi_connect_test
rm -f tests/wifi_connect_test

cc -std=gnu99 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -DSCREEN_TILES_V=24 -Itests/fake -I. tests/input_keyboard_test.c input_pad.c -o tests/input_keyboard_test
./tests/input_keyboard_test
rm -f tests/input_keyboard_test

cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -Itests/fake -I. \
    tests/uart_diagnostics_test.c platform_uart.c -Wl,--gc-sections -o tests/uart_diagnostics_test
./tests/uart_diagnostics_test
rm -f tests/uart_diagnostics_test

cc -std=gnu99 -Wall -Wextra -Werror -Itests/fake -I. tests/esp_hw_test.c esp_hw.c -o tests/esp_hw_test
./tests/esp_hw_test
rm -f tests/esp_hw_test

cc -std=gnu99 -Wall -Wextra -Werror -Itests/fake -I. tests/sd_wait_test.c platform_sd.c -o tests/sd_wait_test
./tests/sd_wait_test
rm -f tests/sd_wait_test

cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -fsanitize=address,undefined \
    -DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24 -Itests/fake -I. \
    tests/progress_ui_test.c ui_log.c -Wl,--gc-sections -o tests/progress_ui_test
./tests/progress_ui_test
rm -f tests/progress_ui_test

for dump in 0 1; do
 cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -DUNTOOL_SERIAL_DUMP=$dump -Itests/fake -I. tests/tool_handoff_test.c esp_tools.c -Wl,--gc-sections -o /tmp/untool-tool-handoff-test
 /tmp/untool-tool-handoff-test
done

cc -std=gnu99 -Wall -Wextra -Werror -Wno-unused-function \
    -DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24 \
    -ffunction-sections -fdata-sections -Itests/fake -I. \
    tests/account_ui_test.c -Wl,--gc-sections -o tests/account_ui_test
./tests/account_ui_test
rm -f tests/account_ui_test

cc -std=gnu99 -Wall -Wextra -Werror -Wno-unused-function \
    -DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24 \
    -ffunction-sections -fdata-sections -Itests/fake -I. \
    tests/agreement_ui_test.c -Wl,--gc-sections -o /tmp/untool-agreement-ui-test
/tmp/untool-agreement-ui-test

cc -std=gnu99 -Wall -Wextra -Werror -DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24 \
    -Itests/fake -I. tests/esp_device_test.c -o tests/esp_device_test
./tests/esp_device_test
rm -f tests/esp_device_test

cc -std=gnu99 -Wall -Wextra -Werror -DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24 \
    -ffunction-sections -fdata-sections -Itests/fake -I. \
    tests/account_tools_test.c -Wl,--gc-sections -o tests/account_tools_test
./tests/account_tools_test
rm -f tests/account_tools_test

cc -std=gnu99 -Wall -Wextra -Werror -Wno-misleading-indentation -DSCREEN_TILES_H=86 -Itests/fake -I. tests/console_test.c esp_console.c console_history.c -o tests/console_test
./tests/console_test
rm -f tests/console_test

cc -std=gnu99 -Wall -Wextra -Werror -Itests/fake -I. tests/config_draft_test.c esp_cfg.c -o tests/config_draft_test
./tests/config_draft_test
rm -f tests/config_draft_test

cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -Itests/fake -I. tests/console_baud_test.c esp_at_cmd.c ip_address.c input_pad.c -Wl,--gc-sections -o tests/console_baud_test
./tests/console_baud_test
rm -f tests/console_baud_test

cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -Itests/fake -I. tests/saved_link_test.c uzenet_assoc.c esp_at_cmd.c ip_address.c -Wl,--gc-sections -o tests/saved_link_test
./tests/saved_link_test
rm -f tests/saved_link_test

protocol_flags=
if test -f ../../uzenet-roms/uzenet-roms-protocol.h; then
    protocol_flags="-DSERVER_PROTOCOL_CHECK -I../../uzenet-roms"
fi
cc -std=gnu99 -Wall -Wextra -Werror -Wno-misleading-indentation $protocol_flags \
    -ffunction-sections -fdata-sections -fsanitize=address,undefined \
    -Itests/fake -I. tests/update_test.c -Wl,--gc-sections -o tests/update_test
./tests/update_test
rm -f tests/update_test

cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -fsanitize=address,undefined \
    -Itests/fake -I. tests/sparse_flash_test.c esp_validate.c esp_recovery.c esp_flash_layout.c \
    -Wl,--gc-sections -o tests/sparse_flash_test
./tests/sparse_flash_test
rm -f tests/sparse_flash_test

cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -Itests/fake -I. \
    tests/app_update_test.c esp_app_update.c esp_stub.c esp_validate.c -Wl,--gc-sections -o /tmp/untool-app-update-test
python3 tests/test_app_update.py /tmp/untool-app-update-test

cc -std=gnu99 -Wall -Wextra -Werror -fsanitize=address,undefined -DUNTOOL_LAN_DEBUG_TEST -DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24 -Itests/fake -I. tests/lan_debug_test.c lan_debug.c -o /tmp/untool-lan-debug-test
/tmp/untool-lan-debug-test

python3 tests/test_lan_build_modes.py

cc -std=gnu99 -Wall -Wextra -Werror -fsanitize=address,undefined -Itests/fake -I. tests/wifi_cfg_import_test.c wifi_cfg_import.c -o /tmp/untool-wifi-cfg-import-test
/tmp/untool-wifi-cfg-import-test
python3 tests/test_wifi_setup_flow.py
cc -std=gnu99 -Wall -Wextra -Werror -Itests/fake -I. tests/ui_settings_test.c ui_settings.c -o /tmp/untool-ui-settings
/tmp/untool-ui-settings
cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -fdata-sections -DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24 -Itests/fake -I. tests/maintenance_test.c maintenance.c -Wl,--gc-sections -o /tmp/untool-maintenance
/tmp/untool-maintenance

cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -fdata-sections -fsanitize=address,undefined -DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24 -Itests/fake -I. tests/timezone_ui_test.c timezone_ui.c -Wl,--gc-sections -o /tmp/untool-timezone-ui
/tmp/untool-timezone-ui

cc -std=gnu99 -Wall -Wextra -Werror -DUNTOOL_RUNTIME_LAYOUT -DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24 -ffunction-sections -fdata-sections -fsanitize=address,undefined -Itests/fake -I. tests/mode_status_ui_test.c ui_log.c -Wl,--gc-sections -o /tmp/untool-runtime-layout
/tmp/untool-runtime-layout

/tmp/untool-ui-settings valid
/tmp/untool-ui-settings bad
/tmp/untool-ui-settings corrupt

# Needs the packed bundle (make -C default); it checks the real embedded images.
if test -f default/UN_TOOL.UZE; then
    python3 tests/test_stock_install.py default/UN_TOOL.UZE
    python3 -c "import sys;sys.path.insert(0,'tools');import esp_extras;d=open('default/UN_TOOL.UZE','rb').read()[61952:61952+512+4194304];esp_extras.validate(d,len(d)-8192);print('PASS: packed UN_TOOL.UZE extras block validates')"
else
    echo "SKIP: default/UN_TOOL.UZE not built; stock install bundle test skipped"
fi
