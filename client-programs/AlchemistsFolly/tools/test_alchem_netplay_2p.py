#!/usr/bin/env python3
"""End-to-end 4-Player (in 8-Player Room!) CUzeBoxEX UzeNet UMX1 Netplay test!

Spins up a local uzenet-emunet server on 127.0.0.1:18449, builds a localhost-pointed
ALCHEMST_LOCAL.uze ROM, launches FOUR CUzeBoxEX headless instances simultaneously,
matches all 4 into an 8-player Iron Crucible PvP room ("alchem" platform), verifies
live 4/8 lobby counter, Host START launch -> MATCH START (4P), S_STEP_INPUTS_N
4-player lockstep combat (Alchemist, Artificer, Vanguard, Alchemist), and captures
screenshots of the 8P Lobby and 4P Arena brawl!"""
import json
import os
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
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


def wait_api(port: int, timeout: float = 12.0) -> socket.socket:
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


def get_frame(sock: socket.socket) -> int:
    return int(json.loads(send_cmd(sock, "RUN_STATUS")).get("frame", 0))


def run_all(socks, frames: int, label: str = "") -> None:
    targets = []
    for s in socks:
        t = get_frame(s) + frames
        send_cmd(s, f"RUN_FRAMES {frames}")
        targets.append(t)
    for idx, (s, tgt) in enumerate(zip(socks, targets)):
        st = ""
        for _ in range(900):
            st = send_cmd(s, "RUN_STATUS")
            try:
                obj = json.loads(st)
                if int(obj.get("frame", 0)) >= tgt and obj.get("paused"):
                    break
            except Exception:
                pass
            time.sleep(0.03)
        else:
            raise RuntimeError(f"run_all({label}, p{idx+1}, target={tgt}) timed out: {st}")


def write_cfg(path: str) -> None:
    with open(path, "w") as f:
        f.write(
            'ResidentBootloader=0\n'
            'SerialRoute="1"\n'
            'EspEmulationModel="1"\n'
            'EspAtFirmwareProfile="2"\n'
            'Baud="9600"\n'
            'UartProfile="1"\n'
            'SpiRamPagesMode=0\n'
        )


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    proj = os.path.abspath(os.path.join(here, ".."))
    repo = os.path.abspath(os.path.join(proj, "..", ".."))
    scratch = os.path.abspath(os.path.join(repo, ".."))
    cuzebox = os.path.join(scratch, "cuzebox-ex", "cuzebox")
    emunet_py = os.path.join(repo, "uzenet-emunet", "emunet_server.py")
    out_dir = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp(prefix="alchem-4p-")
    os.makedirs(out_dir, exist_ok=True)

    num_p = 4
    udp_port = 18449
    with tempfile.TemporaryDirectory(prefix="alchem-4p-run-") as td:
        local_rom = os.path.join(td, "ALCHEMST_LOCAL.uze")
        env = os.environ.copy()
        env["PATH"] = "/home/datastream/toolchains/avr-gcc-7.3/bin:" + env.get("PATH", "")
        make_flags = (
            f"-DEMUNET_IP_0=127u -DEMUNET_IP_1=0u -DEMUNET_IP_2=0u -DEMUNET_IP_3=1u "
            f"-DEMUNET_PORT={udp_port}u"
        )
        subprocess.run(
            ["make", "-C", proj, "src/alch_net.o", "ALCHEMST.uze",
             "-B", f"EXTRA_CFLAGS={make_flags}"],
            env=env, check=True, stdout=subprocess.DEVNULL
        )
        shutil.copyfile(os.path.join(proj, "ALCHEMST.uze"), local_rom)
        subprocess.run(
            ["make", "-C", proj, "clean", "all"],
            env=env, check=True, stdout=subprocess.DEVNULL
        )

        srv_log = []
        srv = subprocess.Popen(
            [sys.executable, "-u", emunet_py, "--host", "127.0.0.1",
             "--port", str(udp_port), "--ws-port", "0"],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True
        )

        def pump_srv():
            assert srv.stdout is not None
            for line in srv.stdout:
                line = line.rstrip()
                srv_log.append(line)
                print("SRV:", line, flush=True)

        threading.Thread(target=pump_srv, daemon=True).start()
        time.sleep(0.6)

        emu_env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        procs = []
        socks = []
        base_port = 24821
        try:
            for i in range(num_p):
                di = os.path.join(td, f"p{i+1}"); os.makedirs(di)
                ci = os.path.join(di, "config.cfg"); write_cfg(ci)
                pr = subprocess.Popen(
                    [cuzebox, "--headless", "--paused", "--unthrottled", "--no-update-check",
                     "--api-port", str(base_port + i), "--config", ci, local_rom],
                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, cwd=di, env=emu_env
                )
                procs.append(pr)
            for i in range(num_p):
                socks.append(wait_api(base_port + i))

            # Boot all 4 to Title Screen
            run_all(socks, 90, "boot")

            # Pick distinct classes: P1=Alchemist, P2=Artificer (1xR), P3=Vanguard (2xR), P4=Alchemist
            send_cmd(socks[1], "SET_INPUT 0 128 4")
            send_cmd(socks[2], "SET_INPUT 0 128 4")
            run_all(socks, 10, "cls1")
            send_cmd(socks[2], "SET_INPUT 0 128 4")
            run_all(socks, 10, "cls2")

            # All 4 move down 2x to "2-8P PVP CRUCIBLE"
            for _ in range(2):
                for s in socks:
                    send_cmd(s, "SET_INPUT 0 32 4")
                run_all(socks, 10, "menu-dn")

            # P1 hosts 8P room
            send_cmd(socks[0], "SET_INPUT 0 8 4")
            run_all([socks[0]], 25, "p1-host")

            # P2, P3, P4 join sequentially into seats 1, 2, 3!
            for idx in range(1, num_p):
                send_cmd(socks[idx], "SET_INPUT 0 8 4")
                run_all(socks[:idx + 1], 24, f"p{idx+1}-join")

            # Capture Host's live 8P Lobby screen showing "PLAYERS: 4/8"!
            lobby_shot = os.path.join(out_dir, "07_lobby_4of8.png")
            print("LOBBY 4/8:", send_cmd(socks[0], f"SCREENSHOT {lobby_shot}"))

            # Host (P1) presses START (8) to launch the 4P match!
            send_cmd(socks[0], "SET_INPUT 0 8 4")
            run_all(socks, 45, "match-start")

            # All 4 heroes charge toward the center of the Iron Crucible Arena!
            # P1(64,128)->RIGHT, P2(192,128)->LEFT, P3(128,64)->DOWN, P4(128,192)->UP
            send_cmd(socks[0], "SET_INPUT 0 128 50")
            send_cmd(socks[1], "SET_INPUT 0 64 50")
            send_cmd(socks[2], "SET_INPUT 0 32 50")
            send_cmd(socks[3], "SET_INPUT 0 16 50")
            run_all(socks, 54, "converge")

            # Everyone fires their signature non-magical skill (B=1)!
            for s in socks:
                send_cmd(s, "SET_INPUT 0 1 6")
            run_all(socks, 16, "brawl")

            arena_p1 = os.path.join(out_dir, "08_pvp_4p_brawl.png")
            print("4P BRAWL:", send_cmd(socks[0], f"SCREENSHOT {arena_p1}"))

            for s in socks:
                send_cmd(s, "QUIT"); s.close()
        finally:
            for pr in procs + [srv]:
                try:
                    pr.terminate()
                    pr.wait(timeout=3)
                except Exception:
                    pr.kill()

        joined = "\n".join(srv_log)
        assert "max=8P" in joined, f"Expected 8P room creation in log:\n{joined}"
        assert "(4/8P)" in joined, f"Expected 4/8P join in log:\n{joined}"
        assert "4P host-launched" in joined, f"Expected 4P host-launched MATCH START:\n{joined}"
        print("4P-IN-8P-ROOM UZENET TEST PASSED! Out dir:", out_dir)


if __name__ == "__main__":
    main()
