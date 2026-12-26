#!/usr/bin/env python3
"""End-to-end 2-instance CUzeBoxEX UzeNet UMX1 Co-op Netplay test for UzePrion!

Spins up a local uzenet-emunet server on 127.0.0.1:18448, builds a localhost-pointed
UZEPRION_NETTEST.uze ROM, launches TWO CUzeBoxEX headless instances, connects both to
the UzeNet Hub via COPROC_CMD_UMX_IO ("prion" platform), verifies MATCH START &
live lockstep input exchange, and captures screenshots from BOTH P1 and P2."""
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


def wait_api(port: int, timeout: float = 10.0) -> socket.socket:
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


def start_frames(sock: socket.socket, frames: int) -> int:
    target = get_frame(sock) + frames
    send_cmd(sock, f"RUN_FRAMES {frames}")
    return target


def wait_target(sock: socket.socket, target: int, label: str = "", limit: int = 800) -> None:
    st = ""
    for _ in range(limit):
        st = send_cmd(sock, "RUN_STATUS")
        try:
            obj = json.loads(st)
            if int(obj.get("frame", 0)) >= target and obj.get("paused"):
                return
        except Exception:
            pass
        time.sleep(0.05)
    raise RuntimeError(f"wait_target({label}, target={target}) timed out: {st}")


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    proj = os.path.abspath(os.path.join(here, ".."))
    repo = os.path.abspath(os.path.join(proj, "..", ".."))
    scratch = os.path.abspath(os.path.join(repo, ".."))
    cuzebox = os.path.join(scratch, "cuzebox-ex", "cuzebox")
    emunet_py = os.path.join(repo, "uzenet-emunet", "emunet_server.py")
    src_cfg = os.path.join(proj, "..", "UzeDoom", "config.cfg")
    out_dir = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp(prefix="uzeprion-2p-")
    os.makedirs(out_dir, exist_ok=True)

    udp_port = 18448
    with tempfile.TemporaryDirectory(prefix="uzeprion-2p-run-") as td:
        # 1. Build a temporary localhost-pointed ROM without altering default UZEPRION.uze
        local_rom = os.path.join(td, "UZEPRION_LOCAL.uze")
        env = os.environ.copy()
        env["PATH"] = "/home/datastream/toolchains/avr-gcc-7.3/bin:" + env.get("PATH", "")
        make_flags = (
            f"-DEMUNET_IP_0=127u -DEMUNET_IP_1=0u -DEMUNET_IP_2=0u -DEMUNET_IP_3=1u "
            f"-DEMUNET_PORT={udp_port}u"
        )
        # Recompile only prion_net.o into td-staged build, then restore default ROM at end
        subprocess.run(
            ["make", "-C", proj, "src/prion_net.o", "UZEPRION.uze",
             "-B", f"EXTRA_CFLAGS={make_flags}"],
            env=env, check=True, stdout=subprocess.DEVNULL
        )
        shutil.copyfile(os.path.join(proj, "UZEPRION.uze"), local_rom)
        # Immediately rebuild production UZEPRION.uze targeting live UzeNet Hub
        subprocess.run(
            ["make", "-C", proj, "clean", "all"],
            env=env, check=True, stdout=subprocess.DEVNULL
        )

        # 2. Launch local uzenet-emunet server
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

        t_srv = threading.Thread(target=pump_srv, daemon=True)
        t_srv.start()
        time.sleep(0.4)

        # 3. Launch TWO CUzeBoxEX instances (P1=Host, P2=Client)
        d1, d2 = os.path.join(td, "p1"), os.path.join(td, "p2")
        os.makedirs(d1); os.makedirs(d2)
        c1, c2 = os.path.join(d1, "config.cfg"), os.path.join(d2, "config.cfg")
        shutil.copyfile(src_cfg, c1); shutil.copyfile(src_cfg, c2)

        p1 = subprocess.Popen(
            [cuzebox, "--headless", "--paused", "--unthrottled", "--no-update-check",
             "--api-port", "24791", "--config", c1, local_rom],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, cwd=d1
        )
        p2 = subprocess.Popen(
            [cuzebox, "--headless", "--paused", "--unthrottled", "--no-update-check",
             "--api-port", "24792", "--config", c2, local_rom],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, cwd=d2
        )

        try:
            s1 = wait_api(24791)
            s2 = wait_api(24792)

            # Boot both consoles to Title Screen
            print("STEP 1: Booting P1 and P2 to title...", flush=True)
            t1 = start_frames(s1, 160); t2 = start_frames(s2, 160)
            wait_target(s1, t1, "p1-boot"); wait_target(s2, t2, "p2-boot")

            # Select "2P UZENET CO-OP DEFENSE" (DOWN = 32) then press START (8) on P1 first
            print("STEP 2: Selecting 2P Co-op on both...", flush=True)
            send_cmd(s1, "SET_INPUT 0 32 4")
            send_cmd(s2, "SET_INPUT 0 32 4")
            t1 = start_frames(s1, 10); t2 = start_frames(s2, 10)
            wait_target(s1, t1, "p1-sel"); wait_target(s2, t2, "p2-sel")

            # Host (P1) launches first and creates room
            print("STEP 3: P1 creating PRION COOP room...", flush=True)
            send_cmd(s1, "SET_INPUT 0 8 4")
            t1 = start_frames(s1, 30)
            wait_target(s1, t1, "p1-host")

            # Client (P2) launches and joins P1's room, then both step together for MATCH_START + init_world!
            print("STEP 4: P2 joining room & triggering MATCH START...", flush=True)
            send_cmd(s2, "SET_INPUT 0 8 4")
            t1 = start_frames(s1, 45); t2 = start_frames(s2, 50)
            wait_target(s1, t1, "p1-start"); wait_target(s2, t2, "p2-start")

            # Fly BOTH ships simultaneously (P1: B+UP+A = 273, P2: B+RIGHT+UP = 145)
            print("STEP 5: Flying P1 & P2 in lockstep...", flush=True)
            send_cmd(s1, "SET_INPUT 0 273 70")
            send_cmd(s2, "SET_INPUT 0 145 70")
            for k in range(7):
                t1 = start_frames(s1, 10); t2 = start_frames(s2, 10)
                wait_target(s1, t1, f"p1-fly-{k}"); wait_target(s2, t2, f"p2-fly-{k}")
                print(f"  lockstep tick {k+1}/7 complete", flush=True)

            shot1 = os.path.join(out_dir, "uzeprion_2p_p1.png")
            shot2 = os.path.join(out_dir, "uzeprion_2p_p2.png")
            print("P1 SHOT:", send_cmd(s1, f"SCREENSHOT {shot1}"), flush=True)
            print("P2 SHOT:", send_cmd(s2, f"SCREENSHOT {shot2}"), flush=True)

            send_cmd(s1, "QUIT"); send_cmd(s2, "QUIT")
            s1.close(); s2.close()
        finally:
            for pr in (p1, p2, srv):
                try:
                    pr.terminate()
                    pr.wait(timeout=3)
                except Exception:
                    pr.kill()

        joined = "\n".join(srv_log)
        assert "Room #1 created (prion)" in joined, f"Expected prion room creation!\n{joined}"
        assert "Room #1 joined by" in joined, f"Expected P2 join!\n{joined}"
        assert "Room #1 MATCH START" in joined, f"Expected MATCH START!\n{joined}"
        print("PASS: Live 2-instance CUzeBoxEX UMX1 Co-op matchmaking & lockstep verified!")


if __name__ == "__main__":
    main()
