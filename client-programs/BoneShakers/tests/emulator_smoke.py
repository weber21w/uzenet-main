#!/usr/bin/env python3
"""Optional AVR boot/menu smoke using a CUzeBoxEX native source checkout.

No GUI, network service, ROM mutation, or emulator installation is required.
--pair additionally joins two CPUs with inherited pipes as a raw UART cable.
This is separate from normal tests and does not test a live UzeNet Room.
"""
import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SDL_STUB = '''#ifndef SDL_H_STUB
#define SDL_H_STUB
#include <stdint.h>
typedef uint32_t Uint32; typedef uint16_t Uint16; typedef uint8_t Uint8;
typedef int32_t Sint32; typedef int32_t SDL_JoystickID;
static inline Uint32 SDL_GetMouseState(int*x,int*y){if(x)*x=0;if(y)*y=0;return 0;}
typedef union SDL_Event{Uint32 type;unsigned char pad[64];}SDL_Event;
#define SDL_QUIT 0x100u
static inline int SDL_PushEvent(SDL_Event*e){(void)e;return 1;}
#endif
'''


def build(emulator, work, elf, online=False, target=None):
    symbols, sizes = {}, {}
    for line in subprocess.check_output(['avr-nm', '-S', str(elf)], text=True).splitlines():
        parts = line.split()
        if len(parts) >= 3:
            symbols[parts[-1]] = int(parts[0], 16)
        if len(parts) == 4:
            sizes[parts[-1]] = int(parts[1], 16)
    names = {'STATE': 'gameState', 'TITLE': 'titleSelection', 'MULTI': 'multiplayerSelection',
             'LINK': 'linkMode', 'ONLINE': 'onlineMode', 'FRAME': 'linkFrame', 'RACE': 'raceTimer',
             'PLAYERS': 'players', 'STATS': 'raceStats'}
    world = {'POSITIONS':'playerPositions', 'SHOTS':'boneShots', 'MINES':'skullMines',
             'PICKUPS':'weaponPickupRespawn', 'BALLOONS':'battleBalloons', 'POPS':'battlePopTimer'}
    names.update(world)
    defines = [f'-DBONE_{key}_ADDR={symbols[name] - 0x800000}' for key, name in names.items()]
    defines += [f'-DBONE_PLAYERS_SIZE={sizes["players"]}', f'-DBONE_STATS_SIZE={sizes["raceStats"]}',
                f'-DBONE_TICK_PC={symbols["BoneShakersTick"] // 2}',
                f'-DBONE_DISPLAY_PC={symbols["Display"] // 2}']
    defines += [f'-DBONE_{key}_SIZE={sizes[name]}' for key,name in world.items()]
    # Enable only an instruction observer in the temporary emulator copy. The
    # original core calls this hook only in debugger builds; no opcodes change.
    core = (emulator / 'cu_avr.c').read_text()
    old = '#else\n  cu_avr_exec();'
    new = '#else\n  if(execution_hook) execution_hook(cpu_state.pc & 0x7FFFU);\n  cu_avr_exec();'
    if core.count(old) != 1:
        raise RuntimeError('Unsupported emulator instruction-loop layout')
    (work / 'cu_avr.c').write_text(core.replace(old, new))
    (work / 'include/SDL2').mkdir(parents=True)
    (work / 'include/SDL2/SDL.h').write_text(SDL_STUB)
    sources = ['cu_avrc.c', 'cu_avrfg.c', 'cu_ctr.c', 'cu_multitap.c', 'cu_vdev.c', 'cu_uart.c']
    exe = work / 'smoke'
    command = [os.environ.get('CC', 'gcc'), '-std=gnu17', '-O2', '-ffunction-sections', '-fdata-sections',
               '-DHEADLESS=1', '-DFLAG_NOCONSOLE=1', '-DFLAG_SELFCONT=1', '-DENABLE_ESP=1', f'-DBONE_TARGET_FRAME={target or (200 if online else 1000)}',
               '-I' + str(work / 'include'), '-I' + str(emulator)]
    command += defines + [str(ROOT / ('tests/online_smoke.c' if online else 'tests/emulator_smoke.c')), str(work / 'cu_avr.c')]
    command += [str(emulator / name) for name in sources]
    if online:
        vendor = emulator / 'third_party/uzenet'
        command += [f'-DBONE_RESTORED_PC={symbols["BoneNet_StateRestored"] // 2}', '-DENABLE_UZENET=1', '-DENABLE_OPENSSL=1',
                    '-I'+str(vendor/'include')]
        command += [str(p) for p in sorted((vendor/'src').glob('*.c'))]
        command += ['-lssl', '-lcrypto']
    subprocess.run(command + ['-Wl,--gc-sections', '-o', str(exe)], check=True)
    return exe


def pair(exe, rom, work):
    server_rx, client_tx = os.pipe()
    client_rx, server_tx = os.pipe()
    procs = []
    files = []
    try:
        for name, rx, tx in [('server', server_rx, server_tx), ('client', client_rx, client_tx)]:
            log = open(work / (name + '.log'), 'w+')
            files.append(log)
            env = dict(os.environ, BONE_CABLE_RX=str(rx), BONE_CABLE_TX=str(tx))
            procs.append(subprocess.Popen([str(exe), str(rom), name, '0'], stdout=log,
                                          stderr=subprocess.STDOUT, pass_fds=(rx, tx), env=env))
        for fd in (server_rx, client_tx, client_rx, server_tx):
            os.close(fd)
        codes = [proc.wait(timeout=40) for proc in procs]
    finally:
        for proc in procs:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
    hashes = []
    for log in files:
        log.seek(0)
        text = log.read()
        print(text, end='')
        hashes.append(re.findall(r'target tick=1000 world_hash=([0-9a-f]+)', text))
        log.close()
    if any(codes) or not hashes[0] or hashes[0] != hashes[1]:
        raise RuntimeError('Cable pair did not complete matching 1000-tick states')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emulator-root', type=Path, required=True)
    parser.add_argument('--elf', type=Path, default=ROOT / 'default/BoneShakers.elf')
    parser.add_argument('--rom', type=Path, default=ROOT / 'default/BoneShakers.hex')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--pair', action='store_true')
    mode.add_argument('--profile', action='store_true', help='measure 200 offline racing ticks')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix='boneshakers-emulator-') as folder:
        work = Path(folder)
        exe = build(args.emulator_root.resolve(), work, args.elf.resolve(), target=200 if args.profile else None)
        subprocess.run([str(exe), str(args.rom.resolve()), 'profile' if args.profile else 'single'], check=True, timeout=30)
        if args.pair:
            pair(exe, args.rom.resolve(), work)


if __name__ == '__main__':
    main()
