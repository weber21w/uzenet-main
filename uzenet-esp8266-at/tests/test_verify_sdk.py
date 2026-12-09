#!/usr/bin/env python3
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as td:
    sdk = Path(td) / "sdk"
    user = sdk / "examples" / "at" / "user"
    inc = sdk / "include"
    binp = sdk / "bin"
    user.mkdir(parents=True)
    inc.mkdir(parents=True)
    binp.mkdir(parents=True)
    (user / "user_main.c").write_text("""
SYSTEM_PARTITION_SSL_CLIENT_CERT_PRIVKEY
FLASH_SIZE_16M_MAP_1024_1024
FLASH_SIZE_32M_MAP_1024_1024
at_cmd_array_regist
""")
    (inc / "at_custom.h").write_text("at_fake_uart_rx\n")
    (sdk / "Makefile").write_text("SPI_SIZE_MAP\n")
    (binp / "boot_v1.7.bin").write_bytes(b"boot")
    subprocess.check_call(["python3", str(ROOT / "verify_sdk_v3.py"), str(sdk)])
print("PASS: AT 1.7 SDK verifier accepts required v3.0 anchors")
