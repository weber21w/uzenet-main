#!/usr/bin/env python3
"""Check the portable Uzebox directory layout and critical build settings."""
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parent.parent
MAKEFILE = ROOT / "default" / "Makefile"


def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit(f"FAIL: {message}")


def main() -> None:
    require(MAKEFILE.is_file(), "default/Makefile is missing")
    require(not (ROOT / "Makefile").exists(), "obsolete root Makefile is still present")
    require((ROOT / "gameinfo.properties").is_file(), "gameinfo.properties is missing")
    require((ROOT / "icon.raw").stat().st_size == 768, "icon.raw is not 16x16 RGB")

    makefile = MAKEFILE.read_text(encoding="utf-8")
    required_text = (
        "KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel",
        "UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin",
        "-DVIDEO_MODE=80",
        "-DSCREEN_TILES_H=86",
        "-DSCREEN_TILES_V=24",
        "-DUART=3",
        "-DUART_RX_BUFFER_SIZE=256",
        "esp_wifi_scan.o",
        "PFF_DIR = ../third_party/petitfatfs",
        "pff.o",
        "diskio.o",
        "uzeboxVideoEngineCore.o",
        "uzeboxCore.o",
        "uzeboxVideoEngine.o",
        "spiram.o",
        "uzenet_ca.o",
        "uzenet_enroll.o",
        "uzenet_cert.o",
        "uzenet_assoc.o",
        "esp_sysflash.o",
        "$(PROJECT).eep",
        "$(PROJECT).lss",
        "$(PROJECT).UZE",
        "$(PACKROM) $< $@ $(INFO)",
    )
    for text in required_text:
        require(text in makefile, f"default/Makefile lacks {text!r}")

    for name in ("pff.c", "pff.h", "pffconf.h", "diskio.c", "diskio.h", "UPSTREAM.txt"):
        require((ROOT / "third_party/petitfatfs" / name).is_file(), f"third_party/petitfatfs/{name} is missing")
    require("$(KERNEL_DIR)/petitfatfs" not in makefile, "build must use UN_TOOL's own Petit FatFs copy")

    uart_source = (ROOT / "platform_uart.c").read_text(encoding="utf-8")
    require(
        "RXCIE0" not in uart_source,
        "Mode 80 UART must not enable the unowned AVR RX interrupt",
    )

    hardware_source = (ROOT / "esp_hw.c").read_text(encoding="utf-8")
    for register in ("PORTB", "PORTC", "DDRB", "DDRC"):
        require(
            register not in hardware_source,
            f"esp_hw.c unexpectedly drives AVR register {register}",
        )

    scan_source = (ROOT / "esp_wifi_scan.c").read_text(encoding="utf-8")
    for spi_call in (
        "SerialDumpRamInit",
        "SpiRamSeqWriteStart",
        "SpiRamSeqWriteU8",
        "SpiRamReadInto",
    ):
        require(spi_call in scan_source, f"WiFi scanner lacks {spi_call}")

    kernel_api = (
        "WaitVsync",
        "InitUartRxBuffer",
        "InitUartTxBuffer",
        "IsUartRxBufferEmpty",
        "IsUartTxBufferFull",
        "UartSendChar",
        "UartReadChar",
        "ClearVram",
        "ReadJoypad",
    )
    for source in ROOT.glob("*.c"):
        contents = source.read_text(encoding="utf-8")
        for function in kernel_api:
            require(
                re.search(
                    rf"^\s*extern[^\n]*\b{re.escape(function)}\s*\(",
                    contents,
                    flags=re.MULTILINE,
                )
                is None,
                f"{source.name} redeclares Uzebox kernel APIs",
            )

    combined = "\n".join(
        source.read_text(encoding="utf-8") for source in ROOT.glob("*.c")
    )
    for source in ROOT.glob("*.c"):
        contents = source.read_text(encoding="utf-8")
        if source.name != "ui_log.c":
            require(
                re.search(r"\b(?:Print|ClearVram)\s*\(", contents) is None,
                f"{source.name} bypasses Mode 80 direct-VRAM UI helpers",
            )
    forbidden_ram_text = (
        r"\bPrint\s*\([^;]*\"",
        r"\bUiLog(?:Add|Clear)\s*\(\s*\"",
        r"\bsprintf\s*\([^;]*\"",
        r"\bstrcpy\s*\([^;]*\"",
        r"\bEspAtRun\s*\(\s*\"",
    )
    for pattern in forbidden_ram_text:
        require(
            re.search(pattern, combined) is None,
            f"ordinary AVR SRAM string use matches {pattern!r}",
        )
    require("PSTR(" in combined, "flash-resident strings are not used")
    require("PROGMEM" in combined, "flash-resident lookup tables are not used")

    enroll_source = (ROOT / "uzenet_enroll.c").read_text(encoding="utf-8")
    setup_source = (ROOT / "UNTool.c").read_text(encoding="utf-8")
    config_source = (ROOT / "uzenet_config.c").read_text(encoding="utf-8")
    for required in (
        "AT+CIPSSLCCONF=2,0,0",
        "UZENROLL2 ",
        "SpiRamWriteU8",
        "UZENET_ENROLL_STAGE_BANK",
        "UZENET_ENROLL_ROTATION_PORT",
    ):
        require(required in enroll_source, f"invite enrollment lacks {required}")
    require("AT+CIPSSLCCONF=3,0,1" not in enroll_source, "repair enrollment must not require the possibly corrupt runtime client certificate")
    for forbidden in ("UzenetConfigCode", "UzenetAssocAndVerify", "UZENET_DEVICE_CODE_LEN", "InputDeviceCode"):
        require(forbidden not in combined, f"obsolete device-code enrollment remains: {forbidden}")
    assoc_source = (ROOT / "uzenet_assoc.c").read_text(encoding="utf-8")
    require("AT+UART_DEF=9600,8,1,0,0" in assoc_source, "UNTool lost persistent 9600 UzeNet default")
    require("EspCoprocLinkSave(" in assoc_source, "UNTool lost binary saved SSL passthrough")
    require("AT+UN" not in assoc_source, "legacy AT+UN* command remains in uzenet_assoc.c")
    require("UzenetCertInstallSpi" in setup_source, "enrollment credential is not installed from SPI RAM")
    require("UzenetCaInstall" in setup_source, "enrollment CA image is not installed through ESP-AT")
    require("UZENET_EEPROM_ID_DEVICE_CODE" not in config_source, "legacy device-code EEPROM block remains")

    print("build_layout_test: OK")


if __name__ == "__main__":
    main()
