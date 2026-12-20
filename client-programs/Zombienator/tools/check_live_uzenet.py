# Legacy whole-world rollback fixture for builds through 8; current tests use check_authority_network.py.
"""Exercise the actual ROM through authenticated public Room/UDP endpoints.

Requires two existing provisioned emulator profiles. Key contents are never read
by this runner; their paths are passed to the emulator's TLS implementation.
"""
import argparse, hashlib, json, os, re, shutil, socket, struct, subprocess, time
from pathlib import Path
from emulator_api import Api

R = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--config', type=Path, nargs=2, required=True)
parser.add_argument('--emulator', type=Path, required=True)
parser.add_argument('--timeout', type=int, default=600)
args = parser.parse_args()
D = R / 'build/live-test' / time.strftime('%Y%m%d-%H%M%S')
D.mkdir(parents=True)
rom = R / 'default/ZOMBNET.UZE'
symbols = subprocess.check_output(['avr-nm', str(R / 'build/ZOMBNET.elf')], text=True)
sym = {p[-1]: int(p[0], 16) for line in symbols.splitlines() if len(p := line.split()) == 3}
apis, processes, logs = [], [], []
seen, fetched, matched = [{}, {}], [0, 0], set()

def net(a):
    return dict(zip(('frame', 'replay_end', 'rollbacks', 'replayed', 'phase', 'error', 'seat', 'op'),
                    struct.unpack('<IIHHBBBB', a.memory('SRAM', sym['znet'], 16))))

def press(a, mask):
    a.command(f'SET_INPUT 0 {mask} 2'); a.frames(2)
    a.command('SET_INPUT 0 0 20'); a.frames(20)

try:
    for i, source in enumerate(args.config):
        settings = {}
        for line in source.read_text().splitlines():
            m = re.match(r'([A-Za-z0-9_]+)=(.*)', line)
            if m and m[1].startswith(('Serial', 'Esp', 'Ssl', 'Wifi', 'Uart', 'Baud')):
                settings[m[1]] = m[2].strip().strip('"')
        assert settings.get('EspAtTranslinkHost') == 'uzenet.us'
        assert settings.get('SslAuthMode0') == '3'
        for key, value in settings.items():
            if key.startswith(('SslPkiCertPath', 'SslPkiKeyPath', 'SslCaPath')) and value:
                assert Path(value).is_absolute() and Path(value).is_file(), 'Missing credential path: ' + key
        settings.update(Baud='115200', SerialRoute='1', EspEmulationModel='1',
                        EspAtFirmwareProfile='2', FrameRateLimiter='1',
                        ResidentBootloader='0', AudioMasterVolume='0', RenderPath='3', SpiRamPagesMode='3')
        folder = D / str(i); folder.mkdir()
        isolated = folder / rom.name; shutil.copy2(rom, isolated)
        cfg = folder / 'player.cfg'
        # Core numeric settings use an unquoted parser; ESP settings also
        # support quoted strings (including paths and Wi-Fi names).
        cfg.write_text(''.join(f'{k}="{v}"\n' if k.startswith(('Serial', 'Esp', 'Ssl', 'Wifi', 'Uart', 'Baud'))
                               else f'{k}={v}\n' for k, v in settings.items()))
        with socket.socket() as sock:
            sock.bind(('127.0.0.1', 0)); port = sock.getsockname()[1]
        log = (folder / 'emulator.log').open('w'); logs.append(log)
        p = subprocess.Popen([str(args.emulator), '--headless', '--paused', '--config', str(cfg),
                              '--api-port', str(port), str(isolated)], cwd=folder,
                             stdout=log, stderr=log)
        processes.append(p)
        for _ in range(100):
            try:
                a = Api(port); a.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1); break
            except OSError:
                assert p.poll() is None, 'Emulator exited'; time.sleep(.1)
        else:
            raise RuntimeError('API startup timed out')
        apis.append(a)
        a.command(f'RUN_TO {sym["introscreen"] // 2}'); a.wait()
        a.frames(25); press(a, 16)  # UP wraps from ONE PLAYER to UZENET.
    for a in apis:
        a.command('SET_INPUT 0 8 2')
    start = time.monotonic()
    for field in range(36000):
        for i, a in enumerate(apis):
            if field >= 2:
                keys = 2048 | (64 if (field // 80 + i) % 2 else 128)
                a.command(f'SET_INPUT 0 {keys} 1')
            a.command('RUN_FRAMES 1')
        for a in apis: a.wait()
        states = [net(a) for a in apis]
        for i, (a, state) in enumerate(zip(apis, states)):
            assert state['phase'] != 6, (i, state, a.memory('SRAM', sym['un_uart'], 42).hex(), a.command('ESP_STATUS'))
            # Four-frame prediction is the maximum. Older states cannot still
            # be speculative; compare only snapshots outside that window.
            if state['phase'] != 4: continue
            safe = state['frame'] - 4
            for frame in range(fetched[i] + 1, safe + 1):
                raw = a.memory('SPIRAM', (frame & 7) * 1024, 531)
                assert raw[:2] == b'RZ' and int.from_bytes(raw[2:6], 'little') == frame, ('snapshot expired', i, frame)
                seen[i][frame] = raw[8:]; fetched[i] = frame
                if frame in seen[i ^ 1]:
                    assert raw[8:] == seen[i ^ 1][frame], ('DESYNC', frame)
                    matched.add(frame)
        if field % 120 == 0:
            print('field', field, 'states', states, 'matched', len(matched), flush=True)
        if len(matched) >= 600: break
        if time.monotonic() - start > args.timeout: raise TimeoutError('Live match timed out')
    assert len(matched) >= 600
    assert sorted(s['seat'] for s in states) == [0, 1]
    for i, a in enumerate(apis): a.screenshot(D / f'online-{i}.png')
    report = dict(passed=True, server='uzenet.us', transport='mutual TLS Room and authenticated UDP',
                  matched_frames=len(matched), states=states, hardware_tested=False,
                  rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),
                  emulator_sha256=hashlib.sha256(args.emulator.read_bytes()).hexdigest())
    (D / 'results.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report), flush=True)
except Exception as error:
    (D / 'failure.json').write_text(json.dumps(dict(passed=False, error=str(error)), indent=2) + '\n')
    raise
finally:
    print('Evidence:', D, flush=True)
    for a in apis: a.close()
    for p in processes:
        p.terminate()
        try: p.wait(timeout=5)
        except subprocess.TimeoutExpired: p.kill(); p.wait()
    for log in logs: log.close()
