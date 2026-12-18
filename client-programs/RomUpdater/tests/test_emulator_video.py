#!/usr/bin/env python3
"""Optional Windows CUzeBox check; keeps all generated state under evidence/."""
import json
from pathlib import Path
import shutil
import socket
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
emu_root = Path("C:/cuzebox-dev-green-led")
sys.path.insert(0, str(emu_root / "tools"))
from cuzebox_api import CUzeBoxApi

for variant in (sys.argv[1:] or ["standard", "default"]):
    out = root / "tests/evidence" / variant
    out.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(root / variant / "RomUpdater.uze", out / "RomUpdater.uze")
    (out / "config.cfg").write_text("ResidentBootloader=0\nFlashPersistence=0\n")
    nm = subprocess.check_output(["wsl", "-d", "Ubuntu-22.04", "--", "avr-nm",
        f"/mnt/c/uzenet-master/client-programs/RomUpdater/{variant}/RomUpdater.elf"], text=True)
    symbols = {p[2]: int(p[0], 16) & 65535 for line in nm.splitlines() if len(p := line.split()) == 3}
    sock = socket.socket();sock.bind(("127.0.0.1", 0));port = sock.getsockname()[1];sock.close()
    with (out / "emulator.log").open("w") as log:
        process = subprocess.Popen([str(emu_root / "cuzebox-timer1.exe"), "--headless", "--paused",
            "--api-port", str(port), "--unthrottled", str(out / "RomUpdater.uze")], cwd=out,
            stdout=log, stderr=log, creationflags=subprocess.CREATE_NO_WINDOW)
        api = CUzeBoxApi(port=port)
        try:
            api.wait_ready();api.command("SD_PRESET FAST")
            api.command("RUN_FRAMES 120");api.wait_run_complete(20)
            regs = api.command("READ_REGS")
            mem = api.command(f'READ_MEM SRAM {symbols["vram"]} 320')
            print(variant, regs, bytes(mem["values"])[240:320], flush=True)
            api.command("SCANLINE_PROFILE ENABLE")
            api.command("MEM_TRACE ENABLE");api.command("MEM_TRACE CLEAR")
            api.command("LOGIC_TRACE ENABLE");api.command("LOGIC_TRACE MASK ALL");api.command("LOGIC_TRACE CLEAR")
            api.command("RUN_FRAMES 1");api.wait_run_complete(20)
            for kind in ("LOGIC_TRACE", "MEM_TRACE"):
                status = api.command(kind + " STATUS");events = []
                if status.get("count"):
                    cursor = status["first_seq"]
                    while len(events) < status["count"]:
                        result = api.command(f"{kind} READ {cursor} 256")
                        if not result.get("events"):break
                        events.extend(result["events"]);cursor = result["next_seq"]
                (out / (kind.lower() + ".json")).write_text(json.dumps(dict(status=status, events=events)))
                print(variant, kind, status, events[:1], flush=True)
            (out / "profile.json").write_text(json.dumps(api.command("SCANLINE_PROFILE ROWS 0 300")))
            if variant == "default":
                print("VRAM row3:", bytes(api.command(f'READ_MEM SRAM {symbols["vram"]+240} 80')["values"]),flush=True)
                polls=[]
                api.command("LOGIC_TRACE DISABLE")
                # Stop every four scanlines so the 4096-event memory trace never
                # loses the UART status reads. Paused API time adds no AVR cycles.
                for row in list(range(1,271,4))+[1]:
                    api.command("MEM_TRACE CLEAR")
                    api.command(f"RASTER_BREAK SET {row} 300")
                    api.wait_run_complete(20)
                    status=api.command("MEM_TRACE STATUS")
                    assert status["count"] < status["capacity"], "capture window lost trace events"
                    cursor=status["first_seq"];got=0
                    while got<status["count"]:
                        part=api.command(f"MEM_TRACE READ {cursor} 256")
                        if not part.get("events"):break
                        got+=len(part["events"]);cursor=part["next_seq"]
                        polls.extend(e for e in part["events"] if e["region"]=="IO" and e["addr"]==192 and e["pc"]==symbols["ru_uart_poll"]//2+2)
                api.command("RASTER_BREAK CLEAR")
                gaps=[b["abs_cycle"]-a["abs_cycle"] for a,b in zip(polls,polls[1:])]
                (out/"polls.json").write_text(json.dumps(polls))
                summary=dict(polls=len(polls),max_gap_cycles=max(gaps),max_gap_us=max(gaps)/28.63636,
                    baud=224000,character_cycles=28636360*10/224000)
                (out/"timing-summary.json").write_text(json.dumps(summary,indent=2))
                print("POLL GAPS",summary,flush=True)
                assert max(gaps)<1242, "service gap exceeds a 230400-baud 8N1 character"
            capture = api.command("SCREENSHOT_CAPTURE");data = bytearray()
            while len(data) < capture["size"]:
                data.extend(api.command(f"SCREENSHOT_READ {len(data)} 4096")["values"])
            (out / "screen.bmp").write_bytes(data)
        finally:
            try:api.command("QUIT")
            except Exception:pass
            api.close()
            try:process.wait(timeout=5)
            except subprocess.TimeoutExpired:process.terminate();process.wait()
