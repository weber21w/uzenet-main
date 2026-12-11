#!/usr/bin/env python3
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "UzenetRadio.c").read_text(encoding="utf-8")
readme = (ROOT / "README.md").read_text(encoding="utf-8")

assert "RADIO_BOOT_TARGET_UZESPY" in source
assert "static void boot_uzespy(void)" in source
assert "network_request_utility(RADIO_BOOT_TARGET_UZESPY);" in source
assert "NET_UTILITY_RESET" in (ROOT / "radio_network_task.h").read_text()
assert "write_esp_return_handoff" not in source, "UNTool does not consume the legacy setup return record"
# FAT 8.3 UN_TOOL.UZE is seven characters + one space + UZE.
for fragment in [
    "((uint16_t)'U' << 8) | (uint16_t)'N'",
    "((uint16_t)'_' << 8) | (uint16_t)'T'",
    "((uint16_t)'O' << 8) | (uint16_t)'O'",
    "((uint16_t)'L' << 8) | (uint16_t)' '",
]:
    assert fragment in source
assert "UNTOOL.UZE" not in source
assert "UN_TOOL.UZE" in source and "UN_TOOL.UZE" in readme

# FAT 8.3 UZESPY.UZE is six letters + two spaces + UZE.
for fragment in [
    "((uint16_t)'U' << 8) | (uint16_t)'Z'",
    "((uint16_t)'E' << 8) | (uint16_t)'S'",
    "((uint16_t)'P' << 8) | (uint16_t)'Y'",
    "((uint16_t)' ' << 8) | (uint16_t)' '",
]:
    assert fragment in source

assert "rom_update_status == UR_UPDATER_CHECK_UPDATE" in source
assert "(key == 'u' || key == 'U')" in source
assert "(hit & BTN_SR) && diagnostics_visible" in source
assert "pointer_y==RADIO_SETTINGS_UPDATE_ROW && rom_update_status==UR_UPDATER_CHECK_UPDATE" in source
assert "network_ui=3u;" in source, "failed Bootlib launch must return to the interactive SD error page"
assert "UZESPY.UZE" in readme and "official updater" in readme

print("PASS: update notice hands off to UZESPY.UZE without duplicating updater logic")
