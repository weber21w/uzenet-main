#!/usr/bin/env python3
"""Exercise the production startup function with deterministic ESP replies."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "UNTool.c").read_text()
start = source.index("static u16 startup_tick,stage_tick,last_tick;")
end = source.index("\n#ifdef ESP_ENROLL_STANDALONE\nint main", start)
with tempfile.TemporaryDirectory(prefix="untool-startup-test-") as directory:
    work = Path(directory)
    (work / "startup_update.inc").write_text(source[start:end])
    binary = work / "startup-test"
    subprocess.run(["cc", "-std=gnu99", "-Wall", "-Wextra", "-Werror",
        "-fsanitize=address,undefined", "-DUNTOOL_SERIAL_DUMP_TEST", "-DSCREEN_TILES_V=24", "-I"+str(work), "-I"+str(root/"tests/fake"),
        "-I"+str(root), str(root/"tests/startup_update_test.c"), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
