#!/usr/bin/env python3
"""Emulator regression for the V5/V6 installer (CUzeboxEX API, no hardware).

1. Bootloader 5 resident: install V6, then compare all 4096 boot bytes.
2. Bootloader 6 resident: install V5, then compare all 4096 boot bytes.
3. Bootloader 5 resident with UN_TOOL's tool marker in SPI RAM: B on the
   source screen loads UN_TOOL.UZE from the SD root.

The emulator's SPM model checks page order and helper addresses, not
real-chip timing or power loss.
"""
import argparse, os, shutil, socket, struct, subprocess, sys, tempfile, time, zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser()
p.add_argument('--emulator', type=Path, required=True)
p.add_argument('--api-tools', type=Path, required=True)
p.add_argument('--bootjacker', type=Path, default=ROOT / 'default/BJTEST.UZE',
               help='make emulator-test: skips the chip ID checks emulators cannot answer')
p.add_argument('--bl5', type=Path, default=ROOT / '../../uzenet-browser/bootloader5/default/Bootloader5.hex')
p.add_argument('--bl6', type=Path, default=ROOT / '../Bootloader6/default/thin-fit.hex')
p.add_argument('--untool', type=Path, help='UN_TOOL.UZE for the return test')
p.add_argument('--output', type=Path, default=Path(tempfile.gettempdir()) / 'bootjacker-emulator')
a = p.parse_args()
sys.path.insert(0, str(a.api_tools))
from cuzebox_api import CUzeBoxApi

B, START, UP, DOWN, A = 1, 8, 16, 32, 256


def boot_image(path):
    mem = bytearray(b'\xff' * 65536)
    base = 0
    for line in path.read_text().split():
        r = bytes.fromhex(line[1:])
        n, addr, kind = r[0], (r[1] << 8) | r[2], r[3]
        if kind == 0:
            mem[base + addr:base + addr + n] = r[4:4 + n]
        elif kind in (2, 4):
            base = ((r[4] << 8) | r[5]) << (4 if kind == 2 else 16)
    return bytes(mem[0xF000:])


class Emulator:
    def __init__(self, work, bootloader):
        with socket.socket() as probe:
            probe.bind(('127.0.0.1', 0))
            port = probe.getsockname()[1]
        self.log = (work / 'emulator.log').open('a')
        self.process = subprocess.Popen([str(a.emulator.resolve()), '--headless', '--paused', '--api-port', str(port)],
                                        cwd=work, stdout=self.log, stderr=self.log)
        self.client = CUzeBoxApi(port=port, timeout=20)
        self.client.wait_ready(15)
        self.work = work
        for c in ('EMU_SET resident_bootloader 1', 'EMU_SET resident_bootloader_file ' + str(bootloader.resolve()),
                  'EMU_SET frame_limiter 0', 'EMU_SET fast_flash 1'):
            self.command(c)

    def command(self, text):
        result = self.client.command(text)
        assert result.get('ok'), (text, result)
        return result

    def run(self, frames):
        self.command(f'RUN_FRAMES {frames}')
        deadline = time.monotonic() + 120
        while self.command('GET_STATE')['run_frames_remaining']:
            assert time.monotonic() < deadline, 'frame run timed out'
            time.sleep(.05)

    def memory(self, region, address, count):
        out = b''
        while count:
            n = min(count, 256)
            out += bytes(self.command(f'READ_MEM {region} {address} {n}')['values'])
            address += n
            count -= n
        return out

    def boot(self):
        return self.memory('FLASH', 0xF000, 4096)

    def text(self):
        """Mode 5 VRAM holds characters minus 32."""
        return bytes((b + 32) & 255 for b in self.memory('SRAM', 0x100, 4096 - 0x100))

    def wait_text(self, text, frames=3000):
        for _ in range(frames // 30):
            if text.encode() in self.text():
                return
            self.run(30)
        raise AssertionError('screen never showed ' + text)

    def press(self, mask, hold=4):
        self.command(f'SET_INPUT 0 {mask} {hold}')
        self.run(hold + 10)

    def shot(self, name):
        self.command('SCREENSHOT ' + str((self.work / (name + '.png')).resolve()))

    def close(self):
        try:
            self.command('QUIT')
        except Exception:
            pass
        self.client.close()
        try:
            self.process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            self.process.kill()


def install(name, resident, target_row_presses, expected):
    work = a.output / name
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    shutil.copy(a.bootjacker, work / 'BJTOV5.UZE')
    emu = Emulator(work, resident)
    try:
        emu.command('LOAD_ROM WAIT ' + str((work / 'BJTOV5.UZE').resolve()))
        emu.run(120)
        assert emu.boot() == boot_image(resident), 'resident bootloader not loaded'
        emu.wait_text('SELECT BOOTLOADER TO INSTALL')
        assert b'BACK TO UN_TOOL' not in emu.text(), 'return offered without the UN_TOOL marker'
        for _ in range(target_row_presses):
            emu.press(DOWN)
        emu.press(A)
        emu.wait_text('CHECKS PASSED')
        emu.shot(name + '-checks')
        assert emu.boot() == boot_image(resident), 'preflight wrote flash'
        emu.run(30)
        emu.command(f'SET_INPUT 0 {START | A} 240')
        emu.run(260)
        emu.wait_text('ALL 4096 BYTES VERIFIED', 6000)
        emu.shot(name + '-done')
        assert emu.boot() == expected, 'installed boot section differs from the payload'
    finally:
        emu.close()


def return_test():
    work = a.output / 'return'
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    shutil.copy(a.bootjacker, work / 'BJTOV5.UZE')
    shutil.copy(a.untool, work / 'UN_TOOL.UZE')
    emu = Emulator(work, a.bl5)
    try:
        emu.command('LOAD_ROM WAIT ' + str((work / 'BJTOV5.UZE').resolve()))
        # UN_TOOL's marker: ESPT, version 2, action 4 (return to Tools), check pair.
        marker = [ord('E'), ord('S'), ord('P'), ord('T'), 2, 4, 0x5a, 0xa5]
        emu.command('WRITE_MEM SPIRAM ' + str(0x1C000) + ' ' + ' '.join(map(str, marker)))
        emu.run(120)
        emu.wait_text('B: BACK TO UN_TOOL')
        emu.shot('return-offered')
        before = emu.boot()
        emu.press(B)
        main = a.untool.read_bytes()[512:512 + 128]
        for _ in range(100):
            emu.run(30)
            if emu.memory('FLASH', 0, 128) == main:
                break
        else:
            raise AssertionError('UN_TOOL.UZE was not loaded')
        assert emu.boot() == before, 'return changed the bootloader'
    finally:
        emu.close()


def build_spiram_mailbox(payload: bytes, flags: int = 1, corrupt_payload: bool = False) -> bytes:
    assert len(payload) == 4096
    crc = zlib.crc32(payload) & 0xFFFFFFFF
    inv = crc ^ 0xFFFFFFFF
    hdr28 = b'BJMB' + struct.pack('<BBHII', 1, flags, 4096, crc, inv) + bytes(12)
    hcrc = zlib.crc32(hdr28) & 0xFFFFFFFF
    body = bytearray(payload)
    if corrupt_payload:
        body[1234] ^= 0x01
    return hdr28 + struct.pack('<I', hcrc) + bytes(body)


def write_spiram_blob(emu, base_addr: int, data: bytes):
    off = 0
    while off < len(data):
        chunk = data[off:off + 256]
        emu.command('WRITE_MEM SPIRAM ' + str(base_addr + off) + ' ' + ' '.join(map(str, chunk)))
        off += len(chunk)


def spiram_auto_install_test(resident_hex, target_bytes):
    work = a.output / 'spiram-auto'
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    shutil.copy(a.bootjacker, work / 'BJTOV5.UZE')
    emu = Emulator(work, resident_hex)
    try:
        emu.command('LOAD_ROM WAIT ' + str((work / 'BJTOV5.UZE').resolve()))
        assert emu.boot() == boot_image(resident_hex), 'resident bootloader not loaded'
        blob = build_spiram_mailbox(target_bytes, flags=1)  # BJ_MB_FLAG_AUTO_WRITE
        write_spiram_blob(emu, 0x1A000, blob)
        # Zero button presses: BootJacker validates SPI RAM mailbox, runs preflight,
        # auto-flashes all 16 pages, verifies byte-for-byte, and writes "BJOK" status!
        emu.wait_text('ALL 4096 BYTES VERIFIED', 6000)
        emu.shot('spiram-auto-done')
        assert emu.boot() == target_bytes, 'SPI RAM auto-installed boot section differs from payload'
        res = emu.memory('SPIRAM', 0x1A000, 16)
        assert res[:4] == b'BJOK' and res[4] == 1 and res[5] == 0, f'unexpected BJOK status: {res.hex()}'
        assert (zlib.crc32(res[:12]) & 0xFFFFFFFF) == struct.unpack('<I', res[12:16])[0]
        # Verify one-shot consumption: rebooting BJTOV5.UZE must NOT re-trigger mailbox!
        emu.command('LOAD_ROM WAIT ' + str((work / 'BJTOV5.UZE').resolve()))
        emu.run(120)
        emu.wait_text('SELECT BOOTLOADER TO INSTALL')
    finally:
        emu.close()


def spiram_corrupt_reject_test(resident_hex, target_bytes):
    work = a.output / 'spiram-corrupt'
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    shutil.copy(a.bootjacker, work / 'BJTOV5.UZE')
    emu = Emulator(work, resident_hex)
    try:
        emu.command('LOAD_ROM WAIT ' + str((work / 'BJTOV5.UZE').resolve()))
        before = emu.boot()
        blob = build_spiram_mailbox(target_bytes, flags=1, corrupt_payload=True)
        write_spiram_blob(emu, 0x1A000, blob)
        emu.wait_text('PAYLOAD CRC FAILED', 3000)
        emu.shot('spiram-corrupt')
        assert emu.boot() == before, 'corrupt SPI RAM mailbox modified bootloader flash!'
        res = emu.memory('SPIRAM', 0x1A000, 16)
        assert res[:4] == b'BJER' and res[4] == 1 and res[5] == 4, f'unexpected BJER status: {res.hex()}'
        assert (zlib.crc32(res[:12]) & 0xFFFFFFFF) == struct.unpack('<I', res[12:16])[0]
    finally:
        emu.close()


bl5, bl6 = boot_image(a.bl5), boot_image(a.bl6)
assert bl5[0xF00:] != bl6[0xF00:], 'test needs differing last pages'
install('v5-to-v6', a.bl5, 1, bl6)
install('v6-to-v5', a.bl6, 0, bl5)
spiram_auto_install_test(a.bl5, bl6)
spiram_corrupt_reject_test(a.bl5, bl6)
results = [
    'V5->V6 and V6->V5 installs verified byte-for-byte (helper/temporary-page path)',
    'SPI RAM BJMB auto-write (0 button presses, one-shot BJOK) + corrupt payload reject (BJER)'
]
if a.untool:
    return_test()
    results.append('return to UN_TOOL.UZE with the tool marker')
print('PASS: ' + '; '.join(results))
