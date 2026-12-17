#!/usr/bin/env python3
"""Run the isolated one-file stage round trip through CUzeBox's localhost API."""
import argparse
import binascii
import json
from pathlib import Path
import shutil
import socket
import struct
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emulator', type=Path, required=True)
    parser.add_argument('--rom', type=Path, default=ROOT / 'default/stage-diag/OREGON85.UZE')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    with socket.socket() as probe:
        probe.bind(('127.0.0.1', 0))
        port = probe.getsockname()[1]
    report = {}
    with tempfile.TemporaryDirectory(prefix='oregon-stage-emulator-') as directory:
        work = Path(directory)
        sd = work / 'sd'; sd.mkdir()
        rom = sd / 'OREGON85.UZE'
        shutil.copyfile(args.rom, rom)
        config = work / 'config.cfg'
        config.write_text('ResidentBootloader=1\nSpiRamPagesMode=3\nFastFlash=1\nLogVerbosity=1\n')
        with (work / 'run.log').open('w') as log:
            process = subprocess.Popen([str(args.emulator.resolve()), '--headless', '--paused',
                                        '--unthrottled', '--config', str(config),
                                        '--data-dir', str(work / 'runtime'), '--api-port', str(port), str(rom)],
                                       cwd=work, stdout=log, stderr=log)
            connection = None
            try:
                deadline = time.monotonic()+15
                while connection is None:
                    try: connection = socket.create_connection(('127.0.0.1', port), timeout=1)
                    except OSError:
                        if process.poll() is not None or time.monotonic() >= deadline:
                            raise RuntimeError('emulator did not start: '+(work / 'run.log').read_text())
                        time.sleep(.01)
                connection.settimeout(10)
                stream = connection.makefile('rwb')
                json.loads(stream.readline())  # server hello

                def command(text):
                    stream.write((text+'\n').encode()); stream.flush()
                    reply = json.loads(stream.readline())
                    assert reply.get('ok'), (text, reply)
                    return reply

                def run(frames):
                    command(f'RUN_FRAMES {frames}')
                    deadline = time.monotonic()+45
                    while time.monotonic() < deadline:
                        state = command('GET_STATE')
                        if state['paused'] and not state.get('run_frames_remaining', 0): return
                        time.sleep(.01)
                    raise RuntimeError('emulator frame run timed out')

                def memory(region, offset, count):
                    return bytes(command(f'READ_MEM {region} {offset} {count}')['values'])

                report['bootloader'] = memory('FLASH', 0xf002, 6).hex()
                run(1800)
                trace = memory('EEPROM', 0x7c0, 8)
                handoff = memory('EEPROM', 0x700, 16)
                report['trace'] = trace.hex(); report['handoff'] = handoff.hex()
                assert trace[:7] == b'OSD\x01\x00\x30\x00', (report, command('READ_REGS'), command('SD_STATUS'))
                assert handoff[:6] == b'OSH\x01\x00\x08'
                assert handoff[8:] == bytes((0x20, 0x37, 0x3e, 0x45, 0x4c, 0x53, 0x5a, 0x61))
                assert struct.unpack_from('<H', handoff, 6)[0] == binascii.crc_hqx(handoff[4:6]+handoff[8:], 0xffff)
                image = rom.read_bytes()
                size = struct.unpack_from('<I', image, 8)[0]
                for offset in range(0, size, 128):
                    assert memory('FLASH', offset, min(128, size-offset)) == image[512+offset:512+min(size, offset+128)]
                report['restored_program_bytes'] = size
                command('RESET'); run(300)
                assert memory('EEPROM', 0x7c0, 7) == b'OSD\x01\x00\x30\x00'
                report['outer_restart'] = 'PASS'
                # Start a fresh trip, stop after the actual bootloader has
                # installed stage 1, discard the handoff, and reset there.
                # This exercises cold recovery without direct FLASH writes.
                command('WRITE_MEM EEPROM 0x700 0'); command('RESET')
                for _ in range(900):
                    run(1)
                    state = memory('EEPROM', 0x7c0, 7)
                    if state[4:6] == b'\x01\x01': break
                else: raise AssertionError('did not observe embedded-stage entry')
                command('WRITE_MEM EEPROM 0x700 0'); command('RESET'); run(1800)
                assert memory('EEPROM', 0x7c0, 7) == b'OSD\x01\x00\x30\x00'
                for offset in range(0, size, 128):
                    assert memory('FLASH', offset, min(128, size-offset)) == image[512+offset:512+min(size, offset+128)]
                report['embedded_cold_recovery'] = 'PASS'
                report['sd_input_files'] = ['OREGON85.UZE']
                report['round_trip'] = 'PASS'
                command('QUIT'); process.wait(timeout=10)
            finally:
                if connection: connection.close()
                if process.poll() is None: process.terminate(); process.wait(timeout=10)
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
