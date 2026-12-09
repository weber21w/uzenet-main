#!/usr/bin/env python3
"""Validate the ESP8266 NONOS SDK tree expected by the UzeNet AT overlay."""
from pathlib import Path
import argparse


def require(path: Path, needle: str, label: str) -> None:
    if not path.is_file():
        raise SystemExit(f"missing {label}: {path}")
    text = path.read_text(errors="replace")
    if needle not in text:
        raise SystemExit(f"unexpected SDK tree: {label} lacks {needle!r}")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("sdk", type=Path)
    args = ap.parse_args()
    sdk = args.sdk.resolve()

    main_c = sdk / "examples" / "at" / "user" / "user_main.c"
    at_custom = sdk / "include" / "at_custom.h"
    makefile = sdk / "Makefile"

    # These anchors are specific to the NONOS SDK v3.0 AT generation we target.
    require(main_c, "SYSTEM_PARTITION_SSL_CLIENT_CERT_PRIVKEY", "AT user_main.c")
    require(main_c, "FLASH_SIZE_16M_MAP_1024_1024", "AT 2 MiB partition map")
    require(main_c, "FLASH_SIZE_32M_MAP_1024_1024", "AT 4 MiB partition map")
    require(main_c, "at_cmd_array_regist", "AT custom command registration")
    require(at_custom, "at_fake_uart_rx", "AT custom API")
    require(makefile, "SPI_SIZE_MAP", "SDK build Makefile")

    boot = sdk / "bin" / "boot_v1.7.bin"
    if not boot.is_file():
        raise SystemExit(f"missing AT 1.7 boot binary: {boot}")

    print("PASS: ESP8266 NONOS SDK v3.0 / AT 1.7 tree verified")


if __name__ == "__main__":
    main()
