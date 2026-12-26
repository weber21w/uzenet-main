#!/usr/bin/env python3
"""Headless verification of UzeMario16 in cuzebox-ex (ESP8266 29KiB cap + 128KiB SPI RAM)."""
import math
import os
import socket
import subprocess
import sys
import tempfile

sys.path.insert(0, "/home/datastream/.gemini/antigravity/scratch/cuzebox-ex/tools")
from cuzebox_api import CUzeboxEXApi

DIR = os.path.dirname(os.path.abspath(__file__))
ROM = os.path.join(DIR, "uzemario16.uze")
CUZEBOX = "/home/datastream/.gemini/antigravity/scratch/cuzebox-ex/cuzebox"
OUT = os.path.join(DIR, "out")
os.makedirs(OUT, exist_ok=True)


def run_frames(api, n):
    api.command(f"RUN_FRAMES {n}")
    api.wait_run_complete(timeout=30.0)


def main():
    with tempfile.TemporaryDirectory(prefix="uzemario16-") as tmp:
        cfg = os.path.join(tmp, "config.cfg")
        with open(cfg, "w") as f:
            f.write(
                'ResidentBootloader=0\n'
                'SerialRoute="1"\n'
                'EspEmulationModel="1"\n'
                'EspAtFirmwareProfile="2"\n'
                'Baud="9600"\n'
                'UartProfile="1"\n'
                'SpiRamPagesMode=0\n'
            )
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            port = s.getsockname()[1]

        proc = subprocess.Popen(
            [
                CUZEBOX, "--headless", "--paused", "--unthrottled",
                "--no-update-check", "--config", cfg,
                "--api-port", str(port), ROM,
            ],
            cwd=tmp,
            env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
        )
        api = CUzeboxEXApi(port=port, timeout=15.0)
        try:
            api.wait_ready(15.0)
            api.command("DIAGNOSTICS ENABLE")

            # Boot + upload assets + first ~1.5s of gameplay
            run_frames(api, 120)
            print("[SERIAL]", api.command("SERIAL_STATUS"))
            print("[ESP]", api.command("ESP_STATUS"))
            print("[DIAG]", api.command("DIAGNOSTICS READ"))

            p1 = os.path.join(OUT, "shot_f120.png")
            print("[SHOT1]", api.command(f"SCREENSHOT {p1}"))

            # Capture 60 frames of live audio PWM (1 second of UZMOD chiptune + SFX!)
            samples = api.capture_audio(60, kind="SOURCE", timeout=30.0)
            if samples:
                mean = sum(samples) / len(samples)
                rms = math.sqrt(sum((x - mean) ** 2 for x in samples) / len(samples))
                mn, mx = min(samples), max(samples)
                uniq = len(set(samples))
                print(f"[AUDIO] {len(samples)} samples: min={mn} max={mx} mean={mean:.1f} rms={rms:.2f} unique={uniq}")
            else:
                print("[AUDIO] No samples captured")

            p2 = os.path.join(OUT, "shot_f180.png")
            print("[SHOT2]", api.command(f"SCREENSHOT {p2}"))

            run_frames(api, 120)
            p3 = os.path.join(OUT, "shot_f300.png")
            print("[SHOT3]", api.command(f"SCREENSHOT {p3}"))

            run_frames(api, 300)
            p4 = os.path.join(OUT, "shot_f600.png")
            print("[SHOT4]", api.command(f"SCREENSHOT {p4}"))
            print("[ESP_END]", api.command("ESP_STATUS")["baud_rate"], "overrun:", api.command("ESP_STATUS")["uart_overrun"])
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except Exception:
                proc.kill()


if __name__ == "__main__":
    main()
