"""Exercise the shipped SFA2 ROM through CUzeboxEX and a real local Room server.

Run under WSL: python3 tools/test_room_emulator.py EMULATOR EMULATOR_SOURCE
Evidence and private test certificates remain in build/network-room/<timestamp>.
No production credentials, game memory edits or UART fixture are used.
"""
import hashlib
import json
import os
from pathlib import Path
import shutil
import socket
import struct
import subprocess
import sys
import time
from emulator_api import Api

ROOT = Path(__file__).resolve().parents[1]
EXE = Path(sys.argv[1]).resolve()
EMUSRC = Path(sys.argv[2]).resolve()
sys.path.insert(0, str(EMUSRC/"tools"))
from test_uzenet_room import port
from uzenet_local import LocalNetwork

OUT = ROOT/"build/network-room"/time.strftime("%Y%m%d-%H%M%S")
OUT.mkdir(parents=True)
FIRMWARE = Path("/mnt/c/uzenet-master")
BUILD = ROOT/"build/audio-fifo"
sym = {p[-1]: int(p[0], 16) for line in (BUILD/"SFA2-walk.sym").read_text().splitlines()
       if len(p := line.split()) in (3, 4)}
rom = (ROOT/"default/SFA2.uze").read_bytes()
flash = (BUILD/"SFA2-walk.bin").read_bytes()
assert rom[512:512+len(flash)] == flash, "ROM and symbol build do not match"
state_size = next(int(p[1],16) for line in (BUILD/"SFA2-walk.sym").read_text().splitlines()
                  if len(p := line.split()) == 4 and p[-1] == "net_state")
ranges = [struct.unpack_from("<HB", flash, sym["net_state"]+i) for i in range(0,state_size,3)]
processes, apis, logs = [], [], []
local_network = LocalNetwork(FIRMWARE, OUT/"services")
authenticated_uids = set()
seen = [{}, {}]
steps = [0, 0]
menus = [set(), set()]
matched = 0
target = 1100


def read(i, name, size=1):
    return apis[i].memory("SRAM", sym[name], size)


def controls(i, frame):
    if frame >= target:
        return 0 if i else 8 if frame in (target+1,target+5) else 32 if frame == target+3 else 0
    if i == 0 and frame == 10: return 128
    if i == 0 and frame == 20: return 8
    if i == 1 and frame in (30,40): return 32
    if i == 1 and frame == 50: return 8
    if frame < 820: return 0
    t = frame % 120
    if t < 30: return 128 if i == 0 else 64
    if t < 38: return 16|1024
    if t < 55: return 32|2048
    if t < 58: return 32
    if t < 61: return 160 if i == 0 else 96
    if t < 68: return (128 if i == 0 else 64)|1024
    return (2 if i == 0 else 1) if t < 90 else 0


def snapshot(i):
    global matched
    ram = apis[i].memory("SRAM", 0, 4096)
    canonical = bytes(ram[(addr+j)&4095] for addr,n in ranges for j in range(n))
    index = steps[i]
    seen[i][index] = canonical
    if index in seen[i^1]:
        assert seen[i].pop(index) == seen[i^1].pop(index), f"Simulation differs at step {index}"
        matched += 1
        if matched % 100 == 0:
            print("Matched updates:",matched,flush=True)
    menu = ram[sym["game_menu"]&4095]
    if menu not in menus[i]:
        apis[i].screenshot(OUT/f"player-{i+1}-menu-{menu}.png")
    menus[i].add(menu)
    steps[i] += 1


try:
    local_network.start()
    server_port = local_network.room_port
    for i in range(2):
        folder = OUT/f"player-{i+1}"; folder.mkdir()
        (folder/"SFA2.uze").write_bytes(rom)
        config_path = local_network.identities[i]["config"]
        with config_path.open("a") as config:
            config.write("AudioMasterVolume=0\n")
        api_port = port()
        log = (folder/"emulator.log").open("w"); logs.append(log)
        processes.append(subprocess.Popen([str(EXE),"--headless","--paused","--config",str(config_path),"--api-port",
            str(api_port),str(folder/"SFA2.uze")], cwd=folder, stdout=log, stderr=log,
            env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")))
        for attempt in range(150):
            try:
                a = Api(api_port,False); a.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1); break
            except OSError: time.sleep(.1)
        else: raise RuntimeError("Emulator did not start")
        apis.append(a)
    print("Evidence:", OUT, "Room port:", server_port, flush=True)
    for i,a in enumerate(apis):
        # Skip the opening movie using the game's normal controller input.
        for _ in range(300):
            a.frames(10)
            if read(i,"walk_ready")[0]: break
        else: raise AssertionError(("Opening movie did not start",i))
        a.command("SET_INPUT 0 8 60"); a.frames(60)
        a.command("SET_INPUT 0 0 10")
        for _ in range(300):
            a.frames(10)
            if read(i,"game_menu")[0] == 2 and read(i,"walk_ready")[0]: break
        else: raise AssertionError(("Title boot failed",i,read(i,"walk_error").hex()))
        a.screenshot(OUT/f"player-{i+1}-title.png")
        for _ in range(2):
            a.command("SET_INPUT 0 32 8"); a.frames(8)
            a.command("SET_INPUT 0 0 8"); a.frames(8)
        assert read(i,"game_title_choice")[0] == 2
        a.command(f'BREAK SET {sym["network_names_ready"]//2}')
        a.command(f'BREAK SET {sym["network_step_done"]//2}')
        a.command("SET_INPUT 0 8 8"); a.frames(8)
        a.command("SET_INPUT 0 0 8")
    names = [False,False]
    closed = [False,False]
    started = time.monotonic()
    for field in range(12000):
        # Advance both machines together; a paused debugger is not a network clock.
        for i,a in enumerate(apis):
            a.commands([f"SET_INPUT 0 {controls(i,steps[i])} 10", "RUN_FRAMES 1"])
        for i,a in enumerate(apis):
            a.wait()
            pc = a.command("READ_REGS")["pc"]
            if pc == sym["network_names_ready"]//2:
                room_status = json.loads((local_network.work/"room-status.json").read_text())
                authenticated_uids.update(c["uid"] for c in room_status["clients"] if c["certificate"])
                names[i] = True; a.screenshot(OUT/f"player-{i+1}-names.png")
                a.command(f'BREAK CLEAR {pc}'); a.command("STEP_INTO"); a.wait()
            if pc == sym["network_step_done"]//2:
                snapshot(i)
                a.command(f"BREAK CLEAR {pc}"); a.command("STEP_INTO"); a.wait()
                a.command(f"BREAK SET {pc}")
            state = read(i,"network",3)
            if matched >= target and state[0] == 0 and read(i,"game_menu")[0] == 2:
                closed[i] = True
            if state[0] == 6:
                raise AssertionError(("Network fault",i,state.hex(),read(i,"un_uart",42).hex(),
                                      a.command("ESP_STATUS")))
        if all(closed): break
        if field % 100 == 0:
            print("Fields",field,"steps",steps,"names",names,
                  "network",[read(i,"network",3).hex() for i in range(2)],flush=True)
        if time.monotonic()-started > 1200:
            raise AssertionError("Game test exceeded twenty minutes")
    assert matched >= target and all(names) and all(closed), (matched,names,closed)
    assert authenticated_uids == {1001,1002}, authenticated_uids
    assert all({0,1,3} <= states for states in menus), menus
    for i,a in enumerate(apis):
        a.command("BREAK CLEAR ALL"); a.command("SET_INPUT 0 0 120"); a.frames(120)
        assert read(i,"network")[0] == 0
        assert read(i,"audio_music_underruns")[0] == 0
        assert read(i,"audio_sfx_underruns",2) == b"\0\0"
        a.screenshot(OUT/f"player-{i+1}-quit.png")
    report = dict(passed=True, authenticated_uids=sorted(authenticated_uids), identity_service="real", matched_steps=matched, steps=steps, names=names,
                  menus=[sorted(s) for s in menus], agreed_quit=closed,
                  rom_sha256=hashlib.sha256(rom).hexdigest(),
                  emulator_sha256=hashlib.sha256(EXE.read_bytes()).hexdigest(),
                  transport="real Room mutual TLS and authenticated UDP",
                  hardware_tested=False, platform="Linux/WSL")
    (OUT/"result.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2),flush=True)
except Exception as error:
    (OUT/"failure.txt").write_text(repr(error)+"\n")
    for i,a in enumerate(apis):
        try:
            a.screenshot(OUT/f"player-{i+1}-failure.png")
            (OUT/f"player-{i+1}-status.json").write_text(json.dumps(
                dict(esp=a.command("ESP_STATUS"),cpu=a.command("GET_STATE"),
                     network=read(i,"network",3).hex()),indent=2))
        except Exception: pass
    raise
finally:
    for a in apis:
        try: a.command("QUIT"); a.close()
        except Exception: pass
    for p in processes:
        if p.poll() is None:
            p.terminate(); p.wait(timeout=10)
    for log in logs: log.close()
    local_network.stop()
