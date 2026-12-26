#!/usr/bin/env python3
"""Headless CUzeBoxEX verification for Alchemist's Folly (ALCHEMST.UZE):
Boots ALCHEMST.uze with ESP8266 UzeNet Coprocessor + 128 KiB SPI RAM,
captures Title Screen, Town Sanctuary, Inventory/Alchemy Bench Overlay,
and Outlaw Borderland live combat with Naphtha Firebomb!"""
import json
import os
import shutil
import socket
import subprocess
import sys
import tempfile
import time


def send_cmd(sock: socket.socket, cmd: str) -> str:
    sock.sendall((cmd + "\n").encode("ascii"))
    buf = b""
    while b"\n" not in buf:
        chunk = sock.recv(4096)
        if not chunk:
            break
        buf += chunk
    return buf.decode("utf-8", errors="replace").strip()


def wait_api(port: int, timeout: float = 8.0) -> socket.socket:
    deadline = time.time() + timeout
    while time.time() < deadline:
        try:
            s = socket.create_connection(("127.0.0.1", port), timeout=1.0)
            s.settimeout(5.0)
            buf = b""
            while b"\n" not in buf:
                chunk = s.recv(4096)
                if not chunk:
                    break
                buf += chunk
            return s
        except OSError:
            time.sleep(0.05)
    raise RuntimeError(f"CUzeBoxEX API port {port} did not open")


def run_and_wait(sock: socket.socket, frames: int) -> None:
    target = int(json.loads(send_cmd(sock, "RUN_STATUS")).get("frame", 0)) + frames
    send_cmd(sock, f"RUN_FRAMES {frames}")
    for _ in range(max(40, frames * 4)):
        st = send_cmd(sock, "RUN_STATUS")
        try:
            obj = json.loads(st)
            if int(obj.get("frame", 0)) >= target and obj.get("paused"):
                return
        except Exception:
            pass
        time.sleep(0.05)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    proj = os.path.abspath(os.path.join(here, ".."))
    scratch = os.path.abspath(os.path.join(proj, "..", "..", ".."))
    cuzebox = os.path.join(scratch, "cuzebox-ex", "cuzebox")
    rom = os.path.join(proj, "ALCHEMST.uze")
    src_cfg = os.path.join(proj, "..", "UzeDoom", "config.cfg")
    out_dir = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp(prefix="alchem-shot-")
    os.makedirs(out_dir, exist_ok=True)

    port = 24791
    with tempfile.TemporaryDirectory(prefix="alchem-cu-") as td:
        cfg_path = os.path.join(td, "config.cfg")
        with open(cfg_path, "w") as f:
            f.write(
                'ResidentBootloader=0\n'
                'SerialRoute="1"\n'
                'EspEmulationModel="1"\n'
                'EspAtFirmwareProfile="2"\n'
                'Baud="9600"\n'
                'UartProfile="1"\n'
                'SpiRamPagesMode=0\n'
            )
        proc = subprocess.Popen(
            [cuzebox, "--headless", "--paused", "--unthrottled", "--no-update-check",
             "--api-port", str(port), "--config", cfg_path, rom],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, cwd=td,
            env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        )
        try:
            sock = wait_api(port)
            # Boot + ESP8266 binary PING + asset/UZM1 upload + render title
            run_and_wait(sock, 90)
            p_title = os.path.join(out_dir, "01_title_alchemist.png")
            print("TITLE:", send_cmd(sock, f"SCREENSHOT {p_title}"))

            # Press START (0x0008) to enter 1P Solo Campaign (Ironhearth Camp)
            send_cmd(sock, "SET_INPUT 0 8 4")
            run_and_wait(sock, 30)
            p_town = os.path.join(out_dir, "02_town_camp.png")
            print("TOWN:", send_cmd(sock, f"SCREENSHOT {p_town}"))

            # Press SELECT (0x0004) three times -> Automap -> Inventory -> Character & Skill Tree!
            send_cmd(sock, "SET_INPUT 0 4 3")
            run_and_wait(sock, 12)
            send_cmd(sock, "SET_INPUT 0 4 3")
            run_and_wait(sock, 12)
            p_inv = os.path.join(out_dir, "03_inventory_alchemy.png")
            print("INV:", send_cmd(sock, f"SCREENSHOT {p_inv}"))

            send_cmd(sock, "SET_INPUT 0 4 3")
            run_and_wait(sock, 12)
            p_char = os.path.join(out_dir, "03b_stats_skill_tree.png")
            print("CHAR:", send_cmd(sock, f"SCREENSHOT {p_char}"))

            # Close overlay (START = 8)
            send_cmd(sock, "SET_INPUT 0 8 3")
            run_and_wait(sock, 10)

            # Walk East (RIGHT = 128) right onto the Town Eastern Waystone Gate -> auto-enters Outlaw Borderland!
            send_cmd(sock, "SET_INPUT 0 128 190")
            run_and_wait(sock, 195)

            # Walk SE (RIGHT=128 | DOWN=32 = 160) toward Brigands & Savages and throw Naphtha Firebomb (B=1)
            send_cmd(sock, "SET_INPUT 0 160 60")
            run_and_wait(sock, 60)
            send_cmd(sock, "SET_INPUT 0 1 8")
            run_and_wait(sock, 16)
            p_combat = os.path.join(out_dir, "04_borderland_combat.png")
            print("COMBAT:", send_cmd(sock, f"SCREENSHOT {p_combat}"))

            print("OUT_DIR:", out_dir)
            print("QUIT:", send_cmd(sock, "QUIT"))
            sock.close()
        finally:
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()


if __name__ == "__main__":
    main()
