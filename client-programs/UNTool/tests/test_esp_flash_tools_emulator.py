#!/usr/bin/env python3
"""ESP flash writers and readers in the emulator, through the flasher stub.

Each case runs one Tools item against cuzebox-ex's ESP ROM/stub model and
checks the emulated ESP flash (and SD files) byte for byte afterwards:

  install        Install UzeNet FW from random flash: flash == bundle image,
                 stub MD5 verify passes, runtime firmware verified.
  install-baddigest  The same with a wrong UZXTRA02 install MD5: E13.
  install-rom    The stub corrupted in the bundle: ROM fallback at 115200.
  update         Update UzeNet FW with OTA slot 2 selected: app lands at
                 0x110000, nothing else changes, and the rebooted firmware
                 reports the bundled build ID (cuzebox-ex AT+UNDIAG?).
  stock          Restore Espressif FW: boot/user1/init at the vendor layout.
  restore        Restore ESP flash/SD from a backup onto random flash.
  save           Save ESP flash to SD: file == flash; erased 64 KiB blocks
                 counted as skipped.
  save-capture   The same with SD Serial Dump on: Save stops the capture
                 first (it cannot keep up at 223460 baud and shares the SPI
                 bus with the CMD25 stream), then saves; file == flash.

No physical SD, ESP, ISP or network is used. About 5 emulated minutes in
all; cases run in parallel, one emulator each.

  python3 tests/test_esp_flash_tools_emulator.py --emulator ../cuzebox-ex/cuzebox \\
      --api-tools ../cuzebox-ex/tools --bootloader <Bootloader5.hex> \\
      --bundle default/UN_TOOL.UZE --output build/esp-flash-tools-emulator
"""
import argparse, random, re, shutil, socket, struct, subprocess, sys, threading, time, zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
STOCK = ROOT / 'third_party/espressif-nonos-at'
BASE = 61952                                   # UN_TOOL.UZE offset of the firmware slot
EXTRAS = BASE + 512 + 3145728 + 589824
MIB4 = 4 << 20
TOOLS = {'install': 11, 'update': 19, 'save': 28, 'restore': 29, 'stock': 30}
RESULT = re.compile(r'FAILED|verified|SUCCESS|Written|written|Restored|failed|not boot|E\d\d ')

p = argparse.ArgumentParser()
for name in ('emulator', 'api-tools', 'bootloader', 'bundle', 'output'):
    p.add_argument('--' + name, type=Path, required=True)
p.add_argument('--only', nargs='*', help='run only these cases')
a = p.parse_args()
sys.path.insert(0, str(a.api_tools))
from cuzebox_api import CUzeBoxApi  # noqa: E402

bundle = a.bundle.read_bytes()
image_size = struct.unpack_from('<I', bundle, BASE + 16)[0]
image = bundle[BASE + 512:BASE + 512 + image_size]
app_at, app_size = struct.unpack_from('<II', bundle, EXTRAS + 16)
app = bundle[app_at:app_at + app_size]


def flash_file(data):
    return b'CUEROM01' + struct.pack('<I', len(data)) + bytes(4) + data


def installed():
    return image + b'\xff' * (MIB4 - len(image))


def noise(seed, n):
    return random.Random(seed).randbytes(n)


def ota_slot2():
    """Installed flash whose otadata selects the second app slot."""
    f = bytearray(installed())
    seq = struct.pack('<I', 2)
    f[0x9000:0x9020] = seq + b'\xff' * 24 + struct.pack('<I', zlib.crc32(seq, 0xffffffff))
    return bytes(f)


def save_seed():
    """Installed image plus data in a few upper blocks; the rest erased."""
    f = bytearray(installed())
    for block in (0x300000, 0x3f0000):
        f[block:block + 0x10000] = noise(block, 0x10000)
    f[0x210000:0x211000] = noise(7, 0x1000)     # one sector inside a block
    return bytes(f)


def stock_expected():
    f = bytearray(b'\xff' * MIB4)
    boot = bytearray((STOCK / 'boot_v1.7.bin').read_bytes())
    boot[2], boot[3] = 2, 0x50
    user1 = (STOCK / 'user1.2048.new.5.bin').read_bytes()
    init = (STOCK / 'esp_init_data_default_v08.bin').read_bytes()
    f[0:len(boot)] = boot
    f[0x1000:0x1000 + len(user1)] = user1
    f[0x1fc000:0x1fc000 + len(init)] = init
    return f


def bad_digest():
    b = bytearray(bundle)
    b[EXTRAS + 512 + 8] ^= 1
    struct.pack_into('<I', b, EXTRAS + 512 + 508, zlib.crc32(bytes(b[EXTRAS + 512:EXTRAS + 512 + 508])))
    return bytes(b)


def no_stub():
    b = bytearray(bundle)
    text_at = struct.unpack_from('<I', b, EXTRAS + 152)[0]
    b[text_at + 64] ^= 0xff                      # stub text CRC now fails
    return bytes(b)


def run_case(name, tool, uze, flash, sd, out, capture=False):
    """Runs one Tools item; returns (screen text at the end, flash, out dir)."""
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True)
    (out / 'UN_TOOL.UZE').write_bytes(uze)
    (out / 'config.cfg.esp-flash.bin').write_bytes(flash_file(flash))
    for file, data in sd.items():
        (out / file).write_bytes(data)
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

    def ram():
        return b''.join(bytes(command(f'READ_MEM SRAM {n} 256')['values']) for n in range(0, 4096, 256))

    def text():
        return ' | '.join(x.decode() for x in re.findall(rb'[ -~]{5,}', ram()))

    try:
        client.wait_ready(15)
        command('EMU_SET resident_bootloader 1')
        command('EMU_SET resident_bootloader_file ' + str(a.bootloader.resolve()))
        command('EMU_SET frame_limiter 0')
        command('EMU_SET fast_flash 1')
        command('EMU_SET sd_allow_new_files 1')
        command('SERIAL_SET ROUTE 1')
        command('SERIAL_SET ESP_MODEL 1')
        command('SERIAL_SET AT_FIRMWARE 0')
        command('SERIAL_SET UART_PROFILE 1')
        command('LOAD_ROM WAIT ' + str((out / 'UN_TOOL.UZE').resolve()))
        run(900)
        for _ in range(100):
            r = ram()
            if b'Install UzeNet firmware' in r or b'Setup 3/5' in r or b'MAIN' in r:
                break
            run(60)
        if capture:                             # Select: SD Serial Dump on
            press(4)
            for _ in range(800):                # clearing the new capture file takes ~200 s
                run(30)
                if b'SD Serial Dump: ON' in ram():
                    break
                if b'(A)[1]' in ram():
                    press(256)
            else:
                command('SCREENSHOT ' + str((out / 'capture-fail.png').resolve()))
                raise AssertionError(name + ': SD Serial Dump did not start: ' + text()[-900:])
        for _ in range(20):
            press(1)
            if b'Draft:' in ram():
                break
            run(120)
        else:
            raise AssertionError(name + ': no Tools menu')
        for _ in range(tool):
            press(32)
        press(256)
        for _ in range(300):
            run(30)
            if b'(A)[1]' in ram():
                break
        else:
            raise AssertionError(name + ': no confirmation screen')
        press(256)
        start = time.monotonic()
        for _ in range(6000):
            run(30)
            t = text()
            if RESULT.search(t) and ('(A)' in t or '(B)' in t or 'Next' in t or 'UzeNet:' in t):
                break
        else:
            raise AssertionError(name + ': no result screen')
        run(120)
        screen = text()
        command('SCREENSHOT ' + str((out / 'result.png').resolve()))
    finally:
        try:
            command('QUIT')
        except Exception:
            pass
        process.wait(timeout=10)
        log.close()
    flash_now = (out / 'config.cfg.esp-flash.bin').read_bytes()[16:]
    return screen, flash_now, out


def check(name):
    out = a.output / name
    if name == 'install':
        screen, f, _ = run_case(name, TOOLS['install'], bundle, noise(1, MIB4), {}, out)
        assert 'SUCCESS: runtime UzeNet firmware verified' in screen, screen[-600:]
        assert f[:len(image)] == image
    elif name == 'install-baddigest':
        screen, f, _ = run_case(name, TOOLS['install'], bad_digest(), noise(1, MIB4), {}, out)
        assert 'E13 Flash checksum differs from bundle' in screen, screen[-600:]
        assert f[:len(image)] == image              # written right; the bundle MD5 was wrong
    elif name == 'install-rom':
        screen, f, _ = run_case(name, TOOLS['install'], no_stub(), noise(1, MIB4), {}, out)
        assert 'SUCCESS: runtime UzeNet firmware verified' in screen, screen[-600:]
        assert f[:len(image)] == image
    elif name == 'update':
        seed = ota_slot2()
        screen, f, _ = run_case(name, TOOLS['update'], bundle, seed, {}, out)
        assert 'App written; setup kept' in screen, screen[-600:]
        assert 'New firmware build verified' in screen, 'emulator AT+UNDIAG? missing or build differs'
        assert f[0x110000:0x110000 + app_size] == app
        end = 0x110000 + (app_size + 4095 & ~4095)
        assert f[:0x110000] == seed[:0x110000] and f[end:] == seed[end:], 'update wrote outside the app slot'
    elif name == 'stock':
        screen, f, _ = run_case(name, TOOLS['stock'], bundle, noise(2, MIB4), {}, out)
        assert 'FAILED' not in screen and RESULT.search(screen), screen[-600:]
        assert f == stock_expected(), 'Espressif layout differs'
    elif name == 'restore':
        backup = save_seed()
        screen, f, _ = run_case(name, TOOLS['restore'], bundle, noise(3, MIB4), {'ESPBK001.BIN': backup}, out)
        assert 'Restored 4096 KiB; ESP checksum verified' in screen, screen[-600:]
        assert f == backup
    elif name == 'save':
        seed = save_seed()
        screen, f, out = run_case(name, TOOLS['save'], bundle, seed, {}, out)
        assert 'Saved 4096 KiB; checksums verified' in screen, screen[-600:]
        erased = sum(seed[i:i + 0x10000] == b'\xff' * 0x10000 for i in range(0, MIB4, 0x10000))
        assert f'Erased (skipped): {erased} of 64 64 KiB blocks' in screen, screen[-600:]
        saved = [x for x in out.iterdir() if x.name.lower() == 'espbk001.bin']
        assert saved and saved[0].read_bytes() == seed, 'saved file differs from flash'
    elif name == 'save-capture':
        seed = save_seed()
        screen, f, out = run_case(name, TOOLS['save'], bundle, seed, {}, out, capture=True)
        assert 'Saved 4096 KiB; checksums verified' in screen, screen[-600:]
        assert 'SD writes: multi-block (CMD25)' in screen, screen[-600:]
        saved = [x for x in out.iterdir() if x.name.lower() == 'espbk001.bin']
        assert saved and saved[0].read_bytes() == seed, 'saved file differs from flash'
        assert [x for x in out.iterdir() if x.name.lower().startswith('uns')], 'no capture file'
    print('PASS:', name, flush=True)


cases = a.only or ['install', 'install-baddigest', 'install-rom', 'update', 'stock', 'restore', 'save', 'save-capture']
failures = []


def worker(name):
    try:
        check(name)
    except Exception as e:                          # report every case, then fail
        failures.append(name)
        print(f'FAIL: {name}: {e!r}'[:2000], flush=True)


threads = [threading.Thread(target=worker, args=(n,)) for n in cases]
for t in threads:
    t.start()
for t in threads:
    t.join()
if failures:
    sys.exit('FAILED: ' + ', '.join(failures))
print('PASS: ESP flash tools through the flasher stub (install, MD5 mismatch, ROM fallback, '
      'OTA slot 2 update, Espressif restore, SD restore, SD save with skipped blocks, save during capture)')
