"""Two actual AVR ROMs through emulated ESP/UART and private real Room/Identity.

Uses temporary local accounts with TLS and UDP enabled. No UART-ring, GPIO,
canonical or terminal state injection. This is not a physical or production
Uzenet test. Only controller inputs and read-only debugger operations are used.
"""
import argparse
import hashlib
import json
import os
import sys
import time
from pathlib import Path

from marble_test_console_v1 import Console, symbols

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / os.environ.get('MM_ONLINE_PROJECT', 'build/marble-dual140-v1-candidate5/rebuild/MarbleMadness')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out', required=True)
    p.add_argument('--fields', type=int, default=2000)
    a = p.parse_args()
    out = ROOT / a.out
    assert not out.exists()
    out.mkdir(parents=True)
    sys.path.insert(0, '/home/datastream/dev/cuzebox-ex/tools')
    import uzenet_local
    LocalNetwork = uzenet_local.LocalNetwork
    original_run = uzenet_local.run
    def logged_build(*arguments):
        # Only the private server copy changes: log failures to the test log
        # as well as syslog. Authentication and protocol code stay intact.
        for arg in arguments:
            path = Path(str(arg))
            if path.name == 'room-server-local.c':
                text = path.read_text()
                before = 'openlog("uzenet-room", LOG_PID | LOG_NDELAY, LOG_DAEMON);'
                assert text.count(before) == 1
                text=text.replace(before,before.replace('LOG_NDELAY','LOG_NDELAY | LOG_PERROR'))
                import re
                pattern=r'(\twhile\(first == UH_COMMAND[^\n]+\{\n)'
                text,count=re.subn(pattern,lambda m:m[1]+'        syslog(LOG_INFO,"MM control opcode=%u uid=%u",first,(unsigned)uid);\n',text)
                assert count==1
                path.write_text(text)
        return original_run(*arguments)
    uzenet_local.run = logged_build
    game = json.loads((ROOT / os.environ.get('MM_ONLINE_GAME', 'build/marble-dual140-v1-candidate5/results.json')).read_text())
    emulator = ROOT / os.environ.get('MM_NETWORK_EMULATOR', 'build/marble-emulation-v1/cuzebox-network')
    if not emulator.exists():
        source = Path('/home/datastream/dev/cuzebox-ex/cuzebox')
        data = source.read_bytes()
        assert source.read_bytes() == data
        emulator.write_bytes(data)
        emulator.chmod(0o755)
    network = LocalNetwork('/home/datastream/dev/uzenet-main', out / 'network')
    consoles, rows, states = [], [], [{}, {}]
    error = None
    stage, menus, matched, rejoined = 'connect', set(), False, False
    def enter(c):
        c.cmd('SET_INPUT 0 32 100000')
        for _ in range(3):c.run('ReadJoypad');c.run('mm_direct_menu_wait')
        c.cmd('SET_INPUT 0 0 100000')
        for _ in range(2):c.run('ReadJoypad');c.run('mm_direct_menu_wait')
        c.cmd('SET_INPUT 0 8 100000');c.run('mm_manager_ready');assert c.number('direct_online')
        c.sym['request']=0xf030;c.run('request');c.sym=symbols(PROJECT,'course-0')
        c.cmd('SET_INPUT 0 0 100000');c.run('main');c.run('mm_direct_boot_end');c.run('mm_direct_field_begin')
    def menu(c):
        c.cmd('SET_INPUT 0 0 100000');c.sym['request']=0xf030;c.run('request');c.sym=symbols(PROJECT,'manager')
        c.run('main');c.run('mm_direct_menu_wait');assert not c.number('direct_online')
    started = time.monotonic()
    try:
        network.start()
        for i, identity in enumerate(network.identities):
            folder = out / f'console-{i}'
            folder.mkdir()
            config = identity['config'].read_text()
            config = '\n'.join(line for line in config.splitlines()
                               if not line.startswith(('ResidentBootloader=', 'RenderPath=', 'SpiRamPagesMode='))) + '\n'
            c = Console(folder, game, configuration=config, emulator=emulator)
            consoles.append(c)
            c.cmd('SERIAL_TRACE ON')
            c.run('mm_manager_begin')
            c.cmd('SET_INPUT 0 0 100000')
            c.run('mm_direct_menu_wait')
            for _ in range(120):
                c.frames(1)
                time.sleep(1 / 60)
            (folder / 'menu-esp-status.json').write_text(json.dumps(c.cmd('ESP_STATUS'), indent=2) + '\n')
            c.cmd('SET_INPUT 0 32 100000')
            for _ in range(3):
                c.run('ReadJoypad')
                c.run('mm_direct_menu_wait')
            c.cmd('SET_INPUT 0 0 100000')
            for _ in range(2):
                c.run('ReadJoypad')
                c.run('mm_direct_menu_wait')
            c.cmd('SET_INPUT 0 8 100000')
            c.run('mm_manager_ready')
            assert c.number('direct_online')
            c.sym['request'] = 0xf030
            c.run('request')
            c.sym = symbols(PROJECT, 'course-0')
            c.cmd('SET_INPUT 0 0 100000')
            c.run('main')
            c.run('mm_direct_boot_end')
            c.run('mm_direct_field_begin')
        for field in range(a.fields):
            for i, c in enumerate(consoles):
                if stage == 'cancel' and c.number('net_phase') == 0:
                    menu(c);menus.add(i);continue
                if i in menus:continue
                if field == 7:
                    c.cmd('SERIAL_TRACE CLEAR')
                    c.cmd('SERIAL_TRACE ON')
                pad = ((128 if i == 0 else 64) if field % 120 < 40 else
                       32 if field % 120 < 80 else 256)
                if stage == 'cancel':pad=12
                c.cmd(f'SET_INPUT 0 {pad} 100000')
                c.run('mm_direct_field_end')
                phase = c.number('net_phase')
                assert stage == 'cancel' or phase != 10, ('network error', i, c.number('net_error'), field)
                assert not any(c.number(n, 2 if n == 'direct_missed' else 1) for n in
                    ('direct_missed', 'direct_overflow', 'direct_scene_error', 'mm_terrain_status'))
                mem = c.memory(0, 4096)
                canonical = mem[c.sym['game']:c.sym['game'] + 131] + c.read(
                    'SPIRAM', 0xc9c0 + 224 * mem[c.sym['mm_world_live']], 221)
                frame = int.from_bytes(canonical[26:28], 'little')
                states[i][frame] = hashlib.sha256(canonical).hexdigest()
                rows.append(dict(field=field, stage=stage, seat=i, frame=frame, phase=phase,
                                 serial_phase=mem[c.sym['net_serial'] + 34]))
                c.run('mm_direct_field_begin')
            common = states[0].keys() & states[1].keys()
            assert stage == 'cancel' or all(states[0][f] == states[1][f] for f in common), ('peer state mismatch', field)
            if field % 60 == 0:
                print('ROOM', field, rows[-2:], flush=True)
            if stage == 'connect' and min(max(s) for s in states) >= 256:
                matched=True;stage='cancel'
                print('ROOM first match passed; cancelling through actual UART',flush=True)
            elif stage == 'cancel' and len(menus)==2:
                for c in consoles:enter(c)
                states=[{},{}];menus.clear();stage='rejoin'
                print('ROOM returned to menus; rejoining through fresh GPIO/UART entry',flush=True)
            elif stage == 'rejoin' and all(states) and min(max(s) for s in states)>=128:
                rejoined=True;break
        assert matched and rejoined, 'Actual peripheral match/cancel/rejoin did not finish'
        for i, c in enumerate(consoles):
            c.cmd('SCREENSHOT ' + str(out / f'connected-{i}.bmp'))
            assert sorted(p.name for p in c.card.iterdir()) == ['MarbleMadness.uze']
    except BaseException as e:
        error = repr(e)
        for i, c in enumerate(consoles):
            (out / f'failed-{i}-sram.bin').write_bytes(c.memory(0, 4096))
            c.cmd('SCREENSHOT ' + str(out / f'failed-{i}.bmp'))
        raise
    finally:
        report = dict(passed=error is None, error=error, scope=__doc__,
            rom_sha256=game['sha256'], emulator_sha256=hashlib.sha256(emulator.read_bytes()).hexdigest(),
            state_injected=False, uart_injected=False, gpio_injected=False,
            physical_network_tested=False, production_service_tested=False,
            real_room_identity=True, tls_enabled=True, authenticated_udp=True,
            first_match_passed=matched, actual_cancel_and_menu=len(menus)==2 or rejoined, rejoined=rejoined,
            temporary_accounts=True, single_uze=True, elapsed_seconds=time.monotonic() - started,
            rows=rows)
        (out / 'results.json').write_text(json.dumps(report, indent=2) + '\n')
        for c in consoles:
            c.cmd('SERIAL_TRACE EXPORT COOKED')
            (c.out / 'esp-status.json').write_text(json.dumps(c.cmd('ESP_STATUS'), indent=2) + '\n')
            (c.out / 'serial-status.json').write_text(json.dumps(c.cmd('SERIAL_STATUS'), indent=2) + '\n')
            c.close()
        network.stop()


if __name__ == '__main__':
    main()
