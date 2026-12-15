#!/usr/bin/env python3
"""Build/run the UART-v4 adapter against a simulated ESP endpoint."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix="boneshakers-net-") as directory:
    binary = Path(directory) / "bone_net_test"
    subprocess.run([
        "cc", "-std=gnu99", "-Wall", "-Wextra", "-Werror", "-O2",
        "-I", str(root / "vendor/uzenet"), "-I", str(root),
        str(root / "tests/bone_net_test.c"),
        str(root / "vendor/uzenet/un_minimal.c"),
        str(root / "vendor/uzenet/un_wire.c"), "-o", str(binary)
    ], check=True)
    subprocess.run([str(binary)], check=True)
