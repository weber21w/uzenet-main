#!/usr/bin/env python3
"""Run the built UzeSpy cartridge against private real Room/Identity services.

Usage: python3 tests/test_local_room.py EMULATOR EMULATOR_SOURCE
"""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import time

root = Path(__file__).resolve().parents[1]
server = root.parents[1]
exe, emusrc = map(lambda p: Path(p).resolve(), sys.argv[1:3])
sys.path.insert(0, str(emusrc / "tools"))
from cuzebox_api import CUzeBoxApi
from uzenet_local import LocalNetwork
from test_uzenet_room import port

out = server / "build" / "uzespy-room" / time.strftime("%Y%m%d-%H%M%S")
out.mkdir(parents=True)
subprocess.run(["avr-objcopy", "-O", "binary", "-R", ".eeprom",
                str(root / "default/UzeSpy.elf"), str(out / "flash.bin")], check=True)
flash = (out / "flash.bin").read_bytes()
assert (root / "default/UzeSpy.uze").read_bytes()[512:] == flash, "ROM/ELF mismatch"
symbols = {}
for line in subprocess.check_output(["avr-nm", str(root / "default/UzeSpy.elf")], text=True).splitlines():
    fields = line.split()
    if len(fields) == 3:
        symbols[fields[2]] = int(fields[0], 16)
network = LocalNetwork(server, out / "services", 1, 9600)
api = None
history = []
try:
    network.start()
    config = network.identities[0]["config"]
    work = config.parent
    rom = work / "UzeSpy.uze"
    shutil.copy2(root / "default/UzeSpy.uze", rom)
    api_port = port()
    network.launch([exe, "--headless", "--paused", "--config", config,
                    "--api-port", str(api_port), rom], cwd=work, name="emulator")
    api = CUzeBoxApi(port=api_port)
    api.wait_ready(20)
    api.command("SERIAL_TRACE ON")
    ready_frames = 0
    for frame in range(0, 1800, 30):
        api.command("RUN_FRAMES 30")
        api.wait_run_complete(30)
        state = {}
        for name, size in (("uzenet_step", 1), ("uzenet_error", 1), ("uzenet_state", 2)):
            values = api.command(f"READ_MEM SRAM {symbols[name] & 4095} {size}")["values"]
            state[name] = int.from_bytes(bytes(values), "little")
        history.append(dict(frame=frame + 30, **state))
        if frame == 330:
            api.command("SERIAL_TRACE EXPORT RAW")
            (out / "spi-registers.json").write_text(json.dumps(api.command("READ_MEM IO 76 3")))
            debug = {name: api.command(f"READ_MEM SRAM {symbols[name] & 4095} {size}")
                     for name, size in (("at_len",2),("at_sent",2),("uart_tx_head",1),
                                        ("uart_tx_tail",1),("uart_tx_buf",32),
                                        ("step_timer",2),("vsync_counter",2))}
            debug["usart"] = api.command("READ_MEM IO 192 7")
            debug["tx_spi"] = api.command("READ_MEM SPIRAM 0 16")
            (out / "debug.json").write_text(json.dumps(debug, indent=2))
        if state["uzenet_error"]:
            break
        if len(history) == 1 or any(history[-2][name] != state[name] for name in state):
            print(history[-1], flush=True)
        if state["uzenet_step"] == 6 and state["uzenet_error"] == 0:
            ready_frames += 30
            if ready_frames >= 300:
                break
        else:
            ready_frames = 0
    status = json.loads((network.work / "room-status.json").read_text())
    (out / "room-status.json").write_text(json.dumps(status, indent=2))
    esp = api.command("ESP_STATUS")
    (out / "esp-status.json").write_text(json.dumps(esp, indent=2))
    api.command("SERIAL_TRACE EXPORT RAW")
    (out / "spi-registers.json").write_text(json.dumps(api.command("READ_MEM IO 76 3")))
    assert ready_frames >= 300, "UzeSpy did not stay network-ready for five seconds"
    assert esp["baud_rate"] == 115200 and esp["cip_mode"] == 1 and esp["links"][0]["open"]
    assert esp["uart_overrun"] == 0 and esp["uart_rx_error_flags"] == 0
    assert any(c["uid"] == 1001 and c["certificate"] and c["rom_id"] == "UZESPY00"
               for c in status["clients"]), "Room did not identify UzeSpy as account 1001"
    capture = api.command("SCREENSHOT_CAPTURE")
    pixels = bytearray()
    while len(pixels) < capture["size"]:
        pixels.extend(api.command(f"SCREENSHOT_READ {len(pixels)} 4096")["values"])
    (out / "connected.png").write_bytes(pixels)
    api.command("SCREENSHOT_CLEAR")
    result = dict(passed=True, ready_frames=ready_frames, account=1001,
                  rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),
                  transport="real Room/Identity and mutual TLS", platform="Linux/WSL")
    (out / "result.json").write_text(json.dumps(result, indent=2))
    print(result, flush=True)
except Exception as error:
    (out / "failure.txt").write_text(repr(error))
    raise
finally:
    (out / "history.json").write_text(json.dumps(history, indent=2))
    if api:
        api.close()
    network.stop()
    print("Evidence:", out, flush=True)
