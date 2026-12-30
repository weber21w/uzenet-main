#!/usr/bin/env python3
"""Run build/FROGSTEP.UZE in a headless cuzebox-ex and save its result screens.

usage: run_emulator.py CUZEBOX_DIR OUT_DIR [SECONDS]
This proves that both versions agree through the real protocol. It does NOT
measure the ESP: the emulator charges a fixed estimate per instruction.
"""
import os
import socket
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
CUZEBOX, OUT = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
SECONDS = int(sys.argv[3]) if len(sys.argv) > 3 else 45
sys.path.insert(0, str(CUZEBOX / "tools"))
from cuzebox_api import CUzeboxEXApi  # noqa: E402

OUT.mkdir(parents=True, exist_ok=True)
(OUT / "config.cfg").write_text('ApiServer=0\nScreenshotBypassFilters=1\nScreenshotIncludeGui=0\nSerialRoute="1"\n'
                                'EspEmulationModel="1"\nWifiName="uzebox"\nWifiMode="1"\n')
with socket.socket() as s:
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
with open(OUT / "log", "w") as log:
    emulator = subprocess.Popen([str(CUZEBOX / "cuzebox"), "--headless", "--no-update-check", "--api-port", str(port),
                                 str(HERE / "build/FROGSTEP.UZE")], cwd=OUT, stdout=log, stderr=log)
try:
    api = CUzeboxEXApi(port=port)
    api.wait_ready(20)
    api.command("SCREENSHOT_SETTINGS PRESET WIDTH256")
    end, n = time.time() + SECONDS, 0
    while time.time() < end:
        time.sleep(2.5)
        api.command("SCREENSHOT %s/%02d.png" % (OUT, n))
        n += 1
    print(n, "screens, frame", api.command("GET_STATE")["frame"])
finally:
    emulator.terminate()
    emulator.wait(10)
