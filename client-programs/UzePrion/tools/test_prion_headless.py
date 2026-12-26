#!/usr/bin/env python3
"""Headless CUzeBoxEX verification for UzePrion:
Boots UZEPRION.uze with ESP8266 UzeNet Coprocessor + 128 KiB SPI RAM,
captures title screen, presses START to launch 1P 3D mission, thrusts
airborne, and captures live 3D gameplay screenshot."""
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
            # Consume initial hello banner line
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
    rom = os.path.join(proj, "UZEPRION.uze")
    src_cfg = os.path.join(proj, "..", "UzeDoom", "config.cfg")
    out_dir = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp(prefix="uzeprion-shot-")
    os.makedirs(out_dir, exist_ok=True)

    port = 24781
    with tempfile.TemporaryDirectory(prefix="uzeprion-cu-") as td:
        cfg_path = os.path.join(td, "config.cfg")
        shutil.copyfile(src_cfg, cfg_path)
        proc = subprocess.Popen(
            [cuzebox, "--headless", "--paused", "--unthrottled", "--no-update-check",
             "--api-port", str(port), "--config", cfg_path, rom],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, cwd=td
        )
        try:
            sock = wait_api(port)
            # Let boot + ESP8266 AT+COPROC + VM upload complete (~160 frames)
            run_and_wait(sock, 160)
            title_png = os.path.join(out_dir, "uzeprion_title.png")
            print("TITLE SHOT:", send_cmd(sock, f"SCREENSHOT {title_png}"))

            # Press START (mask 0x0008) for 4 frames to launch 1P Solo Mission!
            print("PRESS START:", send_cmd(sock, "SET_INPUT 0 8 4"))
            run_and_wait(sock, 45)
            pad_png = os.path.join(out_dir, "uzeprion_launchpad.png")
            print("PAD SHOT:", send_cmd(sock, f"SCREENSHOT {pad_png}"))

            # Hold THRUST (B=1) + UP (16) + FIRE (A=256) = 273 for 90 frames (triggers 60Hz FPS update!)
            print("FLY:", send_cmd(sock, "SET_INPUT 0 273 90"))
            run_and_wait(sock, 90)
            fly_png = os.path.join(out_dir, "uzeprion_flight.png")
            print("FLIGHT SHOT:", send_cmd(sock, f"SCREENSHOT {fly_png}"))

            print("QUIT:", send_cmd(sock, "QUIT"))
            sock.close()
        finally:
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()


if __name__ == "__main__":
    main()
