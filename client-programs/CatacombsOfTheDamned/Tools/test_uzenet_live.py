"""Two EX ROMs through normal emulator ESP networking to a deployed Room server.

Run under Linux/WSL with two existing, separately provisioned emulator profiles.
No UART fixtures, injected packets, game memory writes, or local server are used.
Profiles must use Linux paths for their TLS files. Test copies are kept private.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import socket
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / 'SFA2/tools'))
from emulator_api import Api


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emulator', type=Path, required=True)
    parser.add_argument('--config', type=Path, action='append', required=True,
                        help='Supply twice, one provisioned identity per player')
    parser.add_argument('--frames', type=int, default=300)
    args = parser.parse_args()
    if len(args.config) != 2 or args.frames < 1:
        parser.error('Exactly two profiles and a positive frame count are required')
    configs = [p.resolve() for p in args.config]
    if configs[0] == configs[1]:
        parser.error('Use two distinct provisioned profiles')
    exe = args.emulator.resolve()
    rom = ROOT / 'default/CATACMEX.UZE'
    elf = ROOT / 'default/CatacombsOfTheDamned.elf'
    symbols, sizes = {}, {}
    for line in subprocess.check_output(['avr-nm', '-S', str(elf)], text=True).splitlines():
        p = line.split()
        if len(p) in (3, 4):
            symbols[p[-1]] = int(p[0], 16)
            if len(p) == 4:
                sizes[p[-1]] = int(p[1], 16)
    out = ROOT / 'default/network-live' / time.strftime('%Y%m%d-%H%M%S')
    out.mkdir(parents=True, exist_ok=False)
    os.chmod(out, 0o700)
    subprocess.run(['avr-objcopy', '-O', 'binary', '-R', '.eeprom', str(elf),
                    str(out / 'application.bin')], check=True)
    binary = (out / 'application.bin').read_bytes()
    assert rom.read_bytes()[512:512 + len(binary)] == binary, 'ELF and EX ROM differ'
    apis, processes, logs = [], [], []
    seen, matched, ticks = [{}, {}], set(), [0, 0]
    canonical = ['Game_players', 'EnemyManager_enemies', 'Game_stats', 'Game_floor',
                 'Game_globalTickFrame', 'Map_level', 'ProjectileManager_projectiles']
    canonical = [name for name in canonical if name in sizes]
    hosts = []

    def read(i, name, size=1):
        return int.from_bytes(apis[i].memory('SRAM', symbols[name], size), 'little')

    try:
        for i, config in enumerate(configs):
            folder = out / f'player-{i+1}'
            folder.mkdir(mode=0o700)
            # Preserve originals: emulator saves changes to its own private copy.
            settings = config.read_text()
            host = re.search(r'^EspAtTranslinkHost="?([^"\r\n]+)', settings, re.M)
            assert host, 'Profile has no saved Room host'
            hosts.append(host.group(1))
            assert hosts[-1] not in ('localhost', '127.0.0.1', '::1'), 'Live test requires a deployed server'
            def absolute_tls_path(match):
                path = Path(match.group(2))
                if not path.is_absolute():
                    path = config.parent / path
                assert path.is_file(), 'Profile TLS file is unavailable; use Linux/WSL paths'
                return f'{match.group(1)}="{path.resolve()}"'
            settings = re.sub(r'^(Ssl(?:Ca|PkiCert|PkiKey)Path\d+)="([^"\r\n]+)"',
                              absolute_tls_path, settings, flags=re.M)
            profile = folder / 'config.cfg'
            profile.write_text(settings + '\nAudioMasterVolume=0\nFrameRateLimiter=1\nBaud="9600"\n')
            os.chmod(profile, 0o600)
            for name in ('CATACMEX.UZE',):
                shutil.copy2(ROOT / 'default' / name, folder / name)
            with socket.socket() as sock:
                sock.bind(('127.0.0.1', 0))
                port = sock.getsockname()[1]
            log = (folder / 'emulator.log').open('w')
            logs.append(log)
            process = subprocess.Popen([str(exe), '--headless', '--paused', '--config',
                str(profile), '--api-port', str(port), str(folder / rom.name)], cwd=folder,
                env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy'),
                stdout=log, stderr=log)
            processes.append(process)
            for _ in range(100):
                try:
                    api = Api(port, False)
                    api.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                    apis.append(api)
                    break
                except OSError:
                    assert process.poll() is None, 'Emulator exited during startup'
                    time.sleep(.1)
            else:
                raise TimeoutError('Emulator API startup')
            api.command(f'RUN_TO {symbols["Menu_Draw"]//2}')
            api.wait()
            assert read(i, 'Sounds_streamReady') == 1, 'Bundled music failed to load'
            music = (ROOT / 'default/CATACMBS.DAT').read_bytes()[512:]
            assert api.memory('SPIRAM', 0, len(music)) == music, 'SPI music differs from bundled bytes'
            for _ in range(2):
                api.command('SET_INPUT 0 32 4'); api.frames(4)
                api.command('SET_INPUT 0 0 4'); api.frames(4)
            api.screenshot(out / f'player-{i+1}-menu.png')
        assert hosts[0] == hosts[1], 'Profiles point to different servers'
        for api in apis:
            api.command('SET_INPUT 0 256 4'); api.frames(4)
            api.command('SET_INPUT 0 0 1')
            api.command(f'BREAK SET {symbols["UzeNet_Fail"]//2}')
        armed = [False, False]
        print('Evidence:', out, 'server:', hosts[0], flush=True)
        started, last_report = time.monotonic(), 0
        while len(matched) < args.frames:
            # Run both CPUs concurrently so neither peer waits for debugger work.
            for i, api in enumerate(apis):
                buttons = 0
                state = read(i, 'Game_state')
                if state in (2, 3) and not armed[i]:
                    api.command(f'BREAK SET {symbols["Game_Draw"]//2}')
                    armed[i] = True
                if state == 3:
                    buttons = (64 if (ticks[i] // 45 + i) % 2 else 128)
                    if ticks[i] % 13 == 0:
                        buttons |= 256
                # The draw breakpoint stops at every completed update. Let the
                # CPU run between updates instead of pausing every video field.
                count = 30
                api.commands([f'SET_INPUT 0 {buttons} {count}', f'RUN_FRAMES {count}'])
            for i, api in enumerate(apis):
                api.wait()
                state = read(i, 'Game_state')
                assert state != 6, ('Connection lost', i, read(i, 'Game_linkFailureReason'))
                assert state != 7, ('Game ended before sample target (death/fade-out)', i, ticks[i])
                registers = api.command('READ_REGS')
                pc = registers['pc'] & 32767
                assert pc != symbols['UzeNet_Fail'] // 2, ('Uzenet failure', i, registers['regs'][24])
                if pc == symbols['Game_Draw'] // 2:
                    if state == 3:
                        assert read(i, 'Game_runMode') == 2, 'Expected Uzenet gameplay'
                        frame = read(i, 'Game_globalTickFrame', 2)
                        ticks[i] = frame
                        ram = api.memory('SRAM', 0, 4096)
                        snapshot = bytes(ram[(symbols[n] + j) & 4095]
                                         for n in canonical for j in range(sizes[n]))
                        if frame not in matched:
                            seen[i][frame] = snapshot
                            if frame in seen[i ^ 1]:
                                assert seen[i].pop(frame) == seen[i ^ 1].pop(frame), ('Desync', frame)
                                matched.add(frame)
                    api.command('BREAK CLEAR ALL'); api.command('STEP_INTO'); api.wait()
                    api.command(f'BREAK SET {symbols["Game_Draw"]//2}')
                    api.command(f'BREAK SET {symbols["UzeNet_Fail"]//2}')
            elapsed = time.monotonic() - started
            if elapsed - last_report > 10:
                print('Matched:', len(matched), 'ticks:', ticks,
                      'states:', [read(i, 'Game_state') for i in range(2)], 'net:', [apis[i].memory('SRAM', symbols['Network_workspace']+75, 2).hex() for i in range(2)], flush=True)
                last_report = elapsed
            assert elapsed < 1200, 'Live test exceeded twenty minutes'
        for i, api in enumerate(apis):
            api.screenshot(out / f'player-{i+1}-gameplay.png')
            transport = api.command('ESP_STATUS')
            assert transport['uart_overrun'] == 0, 'UART overrun'
            assert any(link['open'] and link['host'] == hosts[i]
                       for link in transport['links']), 'Live Room connection closed'
            (out / f'player-{i+1}-transport.json').write_text(json.dumps(transport, indent=2))
        result = dict(passed=True, server=hosts[0], matched_frames=len(matched),
                      bundled_music_loaded=True, standalone_dat_present=False,
                      spi_music_bytes_verified=True,
                      canonical_fields=canonical, hardware_tested=False,
                      transport='normal emulator ESP to deployed Room; no fixtures',
                      rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),
                      emulator_sha256=hashlib.sha256(exe.read_bytes()).hexdigest())
        (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
        print(json.dumps(result, indent=2), flush=True)
    except Exception as error:
        (out / 'failure.txt').write_text(repr(error) + '\n')
        (out / 'failure-summary.json').write_text(json.dumps(dict(
            passed=False, matched_frames=len(matched), ticks=ticks, error=repr(error)), indent=2))
        for i, api in enumerate(apis):
            try:
                api.screenshot(out / f'player-{i+1}-failure.png')
                (out / f'player-{i+1}-state.json').write_text(json.dumps(dict(
                    state=read(i, 'Game_state'), failure=read(i, 'Game_linkFailureReason'),
                    ticks=ticks[i], esp=api.command('ESP_STATUS'),
                    network=api.memory('SRAM', symbols['Network_workspace'], 82).hex()), indent=2))
            except Exception:
                pass
        raise
    finally:
        for api in apis:
            try:
                api.command('QUIT'); api.close()
            except Exception:
                pass
        for process in processes:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill(); process.wait()
        for log in logs:
            log.close()


if __name__ == '__main__':
    main()


