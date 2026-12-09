#!/usr/bin/env python3
from pathlib import Path
import binascii
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]

for flash_map, user_name, flash_name in (
    (5, "user1.2048.new.5.bin", "FLASH=2M"),
    (6, "user1.4096.new.6.bin", "FLASH=4M"),
):
    with tempfile.TemporaryDirectory() as td:
        td = Path(td)
        sdk = td / "sdk"
        out = td / "AT17"
        (sdk / "bin" / "upgrade").mkdir(parents=True)
        blobs = {
            sdk / "bin" / "boot_v1.7.bin": b"BOOT" * 23,
            sdk / "bin" / "upgrade" / user_name: (f"USER{flash_map}+UZENET".encode()) * 41,
            sdk / "bin" / "esp_init_data_default_v08.bin": b"INIT" * 17,
            sdk / "bin" / "blank.bin": bytes([0xFF]) * 64,
        }
        for p, data in blobs.items():
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(data)

        subprocess.check_call([
            "python3", str(ROOT / "stage_sd.py"), str(sdk),
            "--map", str(flash_map), "--output", str(out),
        ])
        assert (out / "BOOT.BIN").read_bytes() == blobs[sdk / "bin" / "boot_v1.7.bin"]
        assert (out / "USER1.BIN").read_bytes() == blobs[sdk / "bin" / "upgrade" / user_name]
        assert flash_name in (out / "INFO.TXT").read_text()
        lines = [x for x in (out / "MAP.TXT").read_text().splitlines() if x and not x.startswith("#")]
        assert len(lines) == 4
        for line in lines:
            addr, name, crc_text, size_text = line.split()
            data = (out / name).read_bytes()
            assert int(crc_text, 16) == (binascii.crc32(data) & 0xFFFFFFFF)
            assert int(size_text) == len(data)
            assert addr in {"00000", "01000", "INIT", "BLANK"}


# A stock build without the custom command marker must not be staged.
with tempfile.TemporaryDirectory() as td:
    td = Path(td)
    sdk = td / "sdk"
    (sdk / "bin" / "upgrade").mkdir(parents=True)
    (sdk / "bin" / "boot_v1.7.bin").write_bytes(b"boot")
    (sdk / "bin" / "upgrade" / "user1.2048.new.5.bin").write_bytes(b"stock-at")
    (sdk / "bin" / "esp_init_data_default.bin").write_bytes(b"init")
    (sdk / "bin" / "blank.bin").write_bytes(b"blank")
    r = subprocess.run([
        "python3", str(ROOT / "stage_sd.py"), str(sdk),
        "--map", "5", "--output", str(td / "AT17"),
    ], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    assert r.returncode != 0
    assert "does not contain the UzeNet AT extension" in (r.stdout + r.stderr)

print("PASS: map-5/map-6 AT 1.7 SD staging uses generic 8.3 files with CRC/size")
