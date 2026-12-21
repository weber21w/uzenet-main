#!/usr/bin/env python3
"""Live end-to-end test: boots compiled avr/uzenettube.uze inside cuzebox-ex against umx_server.py."""

from __future__ import annotations

import argparse
import os
import socket
import subprocess
import sys
import tempfile
import threading
import time

from umx_server import UmxTubeServer


def main() -> None:
    parser = argparse.ArgumentParser(description="Boot avr/uzenettube.uze live inside cuzebox-ex.")
    parser.add_argument(
        "--cuzebox",
        default="/home/datastream/.gemini/antigravity/scratch/cuzebox-ex/cuzebox",
        help="Path to compiled cuzebox-ex binary",
    )
    parser.add_argument(
        "--tools-dir",
        default="/home/datastream/.gemini/antigravity/scratch/cuzebox-ex/tools",
        help="Path to cuzebox-ex/tools (for cuzebox_api.py)",
    )
    parser.add_argument("--rom", default="avr/uzenettube.uze", help="Path to built .uze ROM")
    parser.add_argument(
        "--max-chunk",
        type=int,
        default=248,
        help="UMX1 chunk bytes (248 full speed, 32 compat)",
    )
    args = parser.parse_args()

    sys.path.insert(0, args.tools_dir)
    from cuzebox_api import CUzeboxEXApi

    sid = 0x555A5442
    key = bytes.fromhex("00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff")
    srv = UmxTubeServer("127.0.0.1", 8444, sid, key, max_chunk=args.max_chunk)
    t = threading.Thread(target=srv.serve_forever, daemon=True)
    t.start()
    time.sleep(0.2)

    rom_abs = os.path.abspath(args.rom)
    with tempfile.TemporaryDirectory(prefix="uzenettube-cuzebox-") as tmp:
        with open(os.path.join(tmp, "config.cfg"), "w") as f:
            f.write(
                'ResidentBootloader=0\nSerialRoute="1"\nEspEmulationModel="1"\n'
                'EspAtFirmwareProfile="2"\nBaud="115200"\nUartProfile="1"\n'
            )
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            api_port = s.getsockname()[1]

        proc = subprocess.Popen(
            [
                args.cuzebox,
                "--headless",
                "--unthrottled",
                "--no-update-check",
                "--api-port",
                str(api_port),
                rom_abs,
            ],
            cwd=tmp,
            env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
        )
        api = CUzeboxEXApi(port=api_port)
        try:
            api.wait_ready(15)
            deadline = time.monotonic() + 10.0
            while time.monotonic() < deadline:
                st = api.command("SERIAL_STATUS")
                if srv.peer.connected and "1/1" in st.get("uart_status", ""):
                    break
                time.sleep(0.1)

            st = api.command("SERIAL_STATUS")
            print("[EMU] uart_status:", st.get("uart_status"))
            print("[SRV] UMX1 connected:", srv.peer.connected, "peer:", srv.client_addr)
            assert srv.peer.connected, "UMX1 HELLO handshake did not complete"
            assert "1/1" in st.get("uart_status", ""), f"Expected UBRR 1/1, got {st.get('uart_status')}"
            print("[PASS] Live cuzebox-ex + UzenetTube ROM + UMX1 + AT+COPROC @ 1.790 Mbps verified!")
        finally:
            api.close()
            proc.terminate()
            proc.wait(timeout=10)
            srv.close()


if __name__ == "__main__":
    main()
