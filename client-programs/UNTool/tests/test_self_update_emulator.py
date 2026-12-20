#!/usr/bin/env python3
"""UN_TOOL network self-update, end to end, in the emulator.

The real AVR updater (Tools: (X)[3] Check for tool update, UARTCON UpdateRun)
talks through cuzebox-ex's emulated ESP AT firmware, over verified TLS with
host-name checks, to a local copy of the real update server
(tests/local_update_server.py: uzenet-api/uzenet-enroll-server.py and
public_tool_update.py with a throwaway SQLite catalog). uzenet.us is never contacted.

Trust: a throwaway CA from uzenet-api/enrollment_ca.py. Its UZCA.BIN goes on
the emulated SD card, which UN_TOOL prefers over the roots built into the
bundle, so the bundles under test are used unmodified.

Cases (installed bundle -> bundle the server publishes):

  field      previous -> candidate. A tool already in the field updates to
             the new release: download, staged CRC, commit, return to the
             new main program.
  replace    candidate -> previous, A at "Installed build is newer than
             server". The candidate's own updater downloads and commits.
  keep       candidate -> previous, B at the same prompt: nothing changes.
  current    candidate -> candidate: "Already current", nothing changes.

Every case also checks that setup survives: the ESP client_cert/client_key
partitions (seeded with marker bytes) and the AVR EEPROM are unchanged, and
the ESP flash changes only in client_ca (UN_TOOL installs its trust roots).

Needs a cuzebox-ex built with native TLS: make FLAG_OPENSSL=1. The default
build (FLAG_OPENSSL=0) opens "SSL" links as plain TCP; the server then logs
WRONG_VERSION_NUMBER and the test says so.

Needs 127.0.0.1:34568 free (the client's fixed update port). Cases run one
after another because they share that port. Startup runs unthrottled; from
(X) on, the emulator runs in real time, because the server paces downloads
in wall-clock time (PACE_MAX, 3000 B/s). Each download case takes about 24
minutes, as on hardware; all four, about 50. --server-rate overrides the
pacing to find what a given client build can take: builds 2026121801-03
drop UART bytes at 4000 and 6000 B/s ("Unexpected UART byte", "Data
offset/length mismatch"); 2026121804 takes 6000.

  python3 tests/test_self_update_emulator.py --emulator ../cuzebox-ex/cuzebox \\
      --api-tools ../cuzebox-ex/tools --bootloader <Bootloader5.hex> \\
      --candidate default/UN_TOOL.UZE --previous <published UN_TOOL.UZE> \\
      --output build/self-update-emulator
"""
import argparse, random, re, shutil, socket, struct, subprocess, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
API = ROOT.parents[1] / 'uzenet-api'
BASE = 61952
ACTIVE = 4256768
TOTAL = ACTIVE * 2 + 512
JOURNAL = ACTIVE * 2
MIB4 = 4 << 20
B, A, X = 1, 256, 512
HOST_BLOCK = 0x1001                     # uzenet_config.h UZENET_EEPROM_ID_HOST

p = argparse.ArgumentParser()
for name in ('emulator', 'api-tools', 'bootloader', 'candidate', 'previous', 'output'):
    p.add_argument('--' + name, type=Path, required=True)
p.add_argument('--only', nargs='*')
p.add_argument('--server-rate', type=int,
               help='override the server pacing, payload bytes/s (default: the server code as shipped)')
a = p.parse_args()
sys.path.insert(0, str(a.api_tools))
sys.path.insert(0, str(API))
from cuzebox_api import CUzeBoxApi  # noqa: E402

candidate = a.candidate.read_bytes()
previous = a.previous.read_bytes()
assert len(candidate) == len(previous) == TOTAL, 'bundles must be exactly 8,514,048 bytes'


sys.path.insert(0, str(Path(__file__).resolve().parent))
from local_update_server import Server, build_of, release_crc  # noqa: E402


# ---------------------------------------------------------------- ESP flash seed
def esp_seed(uze):
    """The installed bundle's UzeNet firmware, plus marker bytes standing in for
    the device's client certificate and key."""
    size = struct.unpack_from('<I', uze, BASE + 16)[0]
    f = bytearray(uze[BASE + 512:BASE + 512 + size] + b'\xff' * (MIB4 - size))
    parts = partitions(f)
    for name in ('client_cert', 'client_key'):
        at, n = parts[name]
        f[at:at + n] = random.Random(name).randbytes(n).replace(b'\xf1', b'\x00')
    return bytes(f)


def partitions(f):
    found = {}
    for table in (0xe0000, 0xf0000):
        for pos in range(table, table + 3072, 32):
            if f[pos:pos + 2] != b'\xaa\x50':
                break
            found[f[pos + 12:pos + 28].split(b'\0')[0].decode()] = struct.unpack_from('<II', f, pos + 4)
    for i, name in enumerate(('client_cert', 'client_key', 'client_ca')):
        found.setdefault(name, (0xf8000 + i * 8192, 8192))  # emulator's built-in layout
    return found


# ---------------------------------------------------------------- one case
def run_case(name, installed, served, answer, server):
    out = a.output / name
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True)
    (out / 'UN_TOOL.UZE').write_bytes(installed)
    (out / 'UZCA.BIN').write_bytes(server.uzca)
    seed = esp_seed(installed)
    (out / 'config.cfg.esp-flash.bin').write_bytes(b'CUEROM01' + struct.pack('<I', MIB4) + bytes(4) + seed)
    server.publish(served)
    with socket.socket() as probe:
        probe.bind(('127.0.0.1', 0))
        port = probe.getsockname()[1]
    log = (out / 'emulator.log').open('w')
    process = subprocess.Popen([str(a.emulator.resolve()), '--headless', '--unthrottled', '--paused',
                                '--api-port', str(port)], cwd=out, stdout=log, stderr=log)
    client = CUzeBoxApi(port=port, timeout=30)

    def command(text):
        result = client.command(text)
        assert result.get('ok'), (name, text, result)
        return result

    def run(frames):
        command(f'RUN_FRAMES {frames}')
        deadline = time.monotonic() + 300
        while command('GET_STATE')['run_frames_remaining']:
            assert time.monotonic() < deadline, name + ': emulator stalled'
            time.sleep(.05)

    def press(mask):
        command(f'SET_INPUT 0 {mask} 4')
        run(10)

    def read(region, size):
        return b''.join(bytes(command(f'READ_MEM {region} {n} 256')['values']) for n in range(0, size, 256))

    def text():
        return ' | '.join(x.decode() for x in re.findall(rb'[ -~]{5,}', read('SRAM', 4096)))

    def shot(label):
        command('SCREENSHOT ' + str((out / (label + '.png')).resolve()))
        if label != 'start' and label != 'prompt' and label != 'result':
            # Emulator diagnostics (AVR UART overruns, SPI collisions) and the
            # serial link state, for diagnosing the failure.
            import json
            (out / 'diagnostics.json').write_text(json.dumps(
                {'diagnostics': client.command('DIAGNOSTICS READ'),
                 'serial': client.command('SERIAL_STATUS')}, indent=1))

    def wait(pattern, frames, every=30, on=None):
        for _ in range(frames // every):
            run(every)
            t = text()
            if on:
                on(t)
            if re.search(pattern, t):
                return t
        shot('timeout')
        raise AssertionError(f'{name}: no /{pattern}/ on screen: ' + text()[-900:])

    result = {}
    try:
        client.wait_ready(15)
        for setting in ('resident_bootloader 1', 'resident_bootloader_file ' + str(a.bootloader.resolve()),
                        'frame_limiter 0', 'fast_flash 1', 'sd_allow_new_files 1'):
            command('EMU_SET ' + setting)
        for setting in ('ROUTE 1', 'ESP_MODEL 1', 'AT_FIRMWARE 2', 'UART_PROFILE 1'):  # 2: UzeNet AT
            command('SERIAL_SET ' + setting)
        command('LOAD_ROM WAIT ' + str((out / 'UN_TOOL.UZE').resolve()))
        client.command('DIAGNOSTICS ENABLE')
        # Point UN_TOOL at localhost, as Tools > UzeNet host would.
        eeprom = bytearray(read('EEPROM', 2048))
        ids = [eeprom[i] | eeprom[i + 1] << 8 for i in range(0, 2048, 32)]
        slot = ids.index(HOST_BLOCK) if HOST_BLOCK in ids else ids.index(0xffff, 1)
        block = struct.pack('<H', HOST_BLOCK) + b'localhost'.ljust(30, b'\0')
        command(f'WRITE_MEM EEPROM {slot * 32} ' + ' '.join(map(str, block)))
        eeprom[slot * 32:slot * 32 + 32] = block

        def later(t):                       # "UzeNet firmware update available": not this test
            if '(A)[1] Update now' in t:
                press(B)
        wait(r'WiFi checked \d+s ago', 30000, 60, later)
        assert '(X)[3] Check for tool update' in text(), name + ': no update shortcut on the start screen'
        assert 'Connect WiFi first' not in text(), name + ': emulated WiFi is down'
        shot('start')
        started = time.monotonic()
        command('EMU_SET frame_limiter 1')    # real time: the server paces in wall-clock time
        press(X)
        t = wait(r'download/install|replace with server copy|Already current|Update failed|Update cancelled',
                 60000)
        result['prompt'] = t
        if 'Already current' not in t and 'failed' not in t:
            shot('prompt')
            press(answer)
            if answer == A:
                # Success relaunches the main program from the new file: the
                # served build's UZROMID1 identity appears in AVR flash.
                want, at = build_of(served)
                for _ in range(8000):
                    run(60)
                    identity = bytes(command(f'READ_MEM FLASH {at} 20')['values'])
                    if identity[:8] == b'UZROMID1' and struct.unpack_from('<I', identity, 16)[0] == want:
                        break
                    t = text()
                    if re.search(r'Update failed|could not boot|Install interrupted', t):
                        shot('failed')
                        raise AssertionError(f'{name}: ' + t[-900:])
                else:
                    shot('timeout')
                    raise AssertionError(f'{name}: new build never started: ' + text()[-900:])
                result['flash_identity'] = want
                run(600)
                t = text()
            else:
                t = wait(r'Update cancelled|Update failed', 6000)
        result['screen'] = t
        result['seconds'] = time.monotonic() - started
        shot('result')
        result['eeprom_same'] = read('EEPROM', 2048) == bytes(eeprom)
    finally:
        try:
            command('QUIT')
        except Exception:
            pass
        process.wait(timeout=10)
        log.close()
    result['file'] = (out / 'UN_TOOL.UZE').read_bytes()
    after = (out / 'config.cfg.esp-flash.bin').read_bytes()[16:]
    parts = partitions(seed)
    ca_at, ca_n = parts['client_ca']
    for key in ('client_cert', 'client_key'):
        at, n = parts[key]
        assert after[at:at + n] == seed[at:at + n], f'{name}: ESP {key} changed'
    assert after[:ca_at] == seed[:ca_at] and after[ca_at + ca_n:] == seed[ca_at + ca_n:], \
        f'{name}: ESP flash changed outside client_ca'
    assert result['eeprom_same'], f'{name}: AVR EEPROM changed'
    result['windows'] = server.windows
    return result


def updated(r, release, label):
    f = r['file']
    assert f[:ACTIVE] == release[:ACTIVE], label + ': active bundle differs from the release'
    assert f[JOURNAL:] == b'\xff' * 512, label + ': update journal left active'
    assert release_crc(f) == release_crc(release)
    assert r['flash_identity'] == build_of(release)[0], label + ': new main program is not running'


def check(name, server):
    cb, pb = build_of(candidate)[0], build_of(previous)[0]
    if name == 'field':
        r = run_case(name, previous, candidate, A, server)
        assert 'download/install' in r['prompt'], r['prompt'][-600:]
        assert f'Server build: {cb}' in r['prompt']
        updated(r, candidate, name)
    elif name == 'replace':
        r = run_case(name, candidate, previous, A, server)
        assert 'Installed build is newer than server' in r['prompt'], r['prompt'][-600:]
        updated(r, previous, name)
    elif name == 'keep':
        r = run_case(name, candidate, previous, B, server)
        assert 'Installed build is newer than server' in r['prompt'], r['prompt'][-600:]
        assert 'Update cancelled' in r['screen'], r['screen'][-600:]
        assert r['file'] == candidate and r['windows'] == 0, name + ': installed file changed'
    elif name == 'current':
        r = run_case(name, candidate, candidate, A, server)
        assert 'Already current' in r['prompt'], r['prompt'][-600:]
        assert r['file'] == candidate and r['windows'] == 0, name + ': installed file changed'
    else:
        raise SystemExit('unknown case ' + name)
    return r


CASES = ('field', 'replace', 'keep', 'current')
a.output.mkdir(parents=True, exist_ok=True)
shutil.rmtree(a.output / 'server', ignore_errors=True)
server = Server(a.output / 'server', rate=a.server_rate)
server.publish(candidate)
assert server.manifest() == server.expected_manifest(candidate), 'local update server manifest is wrong'
failed = 0
report = [f'candidate {build_of(candidate)[0]}  previous {build_of(previous)[0]}  server {server.rate} B/s']
for case in a.only or CASES:
    try:
        r = check(case, server)
        line = f'PASS {case}: {r["seconds"]:.0f} s, {r["windows"]} download windows'
    except Exception as error:                  # noqa: BLE001 - report every case
        failed += 1
        line = f'FAIL {case}: {error}'
        if server.plaintext:
            line += ('\n  The emulated ESP sent plain text on an SSL link: this cuzebox-ex was built'
                     ' without native TLS. Rebuild it with make FLAG_OPENSSL=1.')
    print(line, flush=True)
    report.append(line)
server.close()
(a.output / 'RESULT.txt').write_text('\n'.join(report) + '\n')
sys.exit(1 if failed else 0)
