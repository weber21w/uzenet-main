#!/usr/bin/env python3
"""SDS1000X-E capture using complete USBTMC messages.

The Linux usbtmc read path can return the first USB packet without the tail
on this scope/firmware. Keep reading the declared message length, checking
bTag, before issuing another SCPI command. Raw captures can contain secrets.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import time

import usb.core
import usb.util


class Scope:
    def __init__(self):
        self.dev = usb.core.find(idVendor=0xf4ec, idProduct=0xee38)
        if self.dev is None:
            raise RuntimeError('Siglent scope not connected')
        self.detached = False
        self.tag = 100

    def __enter__(self):
        if self.dev.is_kernel_driver_active(0):
            self.dev.detach_kernel_driver(0)
            self.detached = True
        usb.util.claim_interface(self.dev, 0)
        for endpoint in (1, 0x81):
            self.dev.clear_halt(endpoint)
        # Drain only stale transport bytes, without resetting scope settings.
        for _ in range(32):
            try:
                self.dev.read(0x81, 65536, timeout=100)
            except usb.core.USBTimeoutError:
                break
        return self

    def __exit__(self, *_):
        usb.util.dispose_resources(self.dev)
        if self.detached:
            self.dev.attach_kernel_driver(0)

    def _header(self, kind, length, flags):
        self.tag = (self.tag % 255) + 1
        return struct.pack('<BBBBIBBBB', kind, self.tag, 255-self.tag, 0,
                           length, flags, 0, 0, 0)

    def send(self, command):
        time.sleep(.02)
        data = (command + '\n').encode('ascii')
        packet = self._header(1, len(data), 1) + data
        packet += b'\0' * (-len(data) % 4)
        if self.dev.write(1, packet, timeout=3000) != len(packet):
            raise IOError('Short USBTMC command write')

    def receive(self, limit=32*1024*1024):
        # Zero-length USB packets can occur before or within the reply.
        # They do not end the declared USBTMC message. Keep the original
        # IN request/tag and consume its complete payload before proceeding.
        time.sleep(.05)
        header = self._header(2, limit, 0)
        self.dev.write(1, header, timeout=3000)
        deadline = time.monotonic()+30
        data = bytearray()
        while not data:
            data.extend(self.dev.read(0x81, 4096, timeout=10000))
            if time.monotonic()>deadline:
                raise TimeoutError('No USBTMC reply header')
        if len(data) < 12 or data[0] != 2 or data[1] != self.tag or data[2] != 255-self.tag:
            raise IOError('Invalid USBTMC reply header')
        size = struct.unpack_from('<I', data, 4)[0]
        if size > limit or not data[8] & 1:
            raise IOError('Oversized or non-final USBTMC reply')
        while len(data) < ((size+3)&~3)+12:
            chunk = self.dev.read(0x81, 65536, timeout=10000)
            if chunk:
                data.extend(chunk)
                deadline = time.monotonic()+30
            elif time.monotonic()>deadline:
                raise TimeoutError('Incomplete USBTMC reply')
        return bytes(data[12:12+size])

    def query(self, command):
        self.send(command)
        return self.receive(4096).decode('ascii').strip()

    def settings(self):
        queries = ['*IDN?', 'TDIV?', 'TRDL?', 'SARA?', 'MSIZ?', 'TRSE?', 'TRMD?', 'WFSU?']
        for channel in range(1, 5):
            queries += [f'C{channel}:{name}?' for name in ('ATTN', 'TRA', 'VDIV', 'OFST', 'CPL')]
        return {q: self.query(q) for q in queries}

    def arm_uart(self, trigger='C2', seconds_per_div=.5):
        self.send('STOP')
        for c, offset in enumerate((4, 0, -4, -7), 1):
            for setting in ('TRA ON', 'VDIV 2V', f'OFST {offset}V', 'CPL D1M'):
                self.send(f'C{c}:{setting}')
        attenuation = float(self.query(f'{trigger}:ATTN?').split()[-1])
        for command in (f'TDIV {seconds_per_div}S', f'TRDL {seconds_per_div*6}S',
                        'MSIZ 7M', f'TRSE EDGE,SR,{trigger},HT,OFF',
                        f'{trigger}:TRLV {1.65/attenuation}V', f'{trigger}:TRSL NEG',
                        'WFSU SP,1,NP,0,FP,0', 'TRMD SINGLE'):
            self.send(command)
        settings = self.settings()
        level = float(self.query(f'{trigger}:TRLV?').split()[-1].rstrip('V'))
        if abs(level-1.65) > .1:
            raise RuntimeError(f'Unexpected physical trigger threshold: {level} V')
        return settings

    def arm_completion(self):
        """Match the fixture's 0.5 s reset pulse, excluding 2-frame ROM entry."""
        self.send('STOP')
        attenuation = float(self.query('C3:ATTN?').split()[-1])
        for command in ('TDIV .5S', 'TRDL 0S', 'MSIZ 7M',
                        'TRSE GLIT,SR,C3,HT,P2,HV,400mS,HV2,700mS',
                        f'C3:TRLV {1.65/attenuation}V', 'C3:TRSL NEG',
                        'WFSU SP,1,NP,0,FP,0', 'TRMD SINGLE'):
            self.send(command)
        level = float(self.query('C3:TRLV?').split()[-1].rstrip('V'))
        if abs(level-1.65) > .1:
            raise RuntimeError(f'Unexpected completion threshold: {level} V')
        return self.settings()

    def capture(self, folder):
        state = self.settings()
        if state['TRMD?'] != 'TRMD STOP':
            raise RuntimeError('Acquisition has not finished; leave it armed')
        folder.mkdir(parents=True, exist_ok=False, mode=0o700)
        records = {}
        for c in range(1, 5):
            for part in ('DESC', 'DAT2'):
                self.send(f'C{c}:WF? {part}')
                payload = self.receive()
                path = folder / f'C{c}-{part}.scpi'
                path.write_bytes(payload)
                path.chmod(0o600)
                records[path.name] = {'bytes': len(payload), 'sha256': hashlib.sha256(payload).hexdigest()}
        (folder/'manifest.json').write_text(json.dumps({'settings': state, 'files': records}, indent=2)+'\n')
        return {'capture': str(folder), 'channels': 4}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='action', required=True)
    sub.add_parser('probe')
    arm = sub.add_parser('arm')
    arm.add_argument('--trigger', choices=['C1', 'C2', 'C3', 'C4'], default='C2')
    arm.add_argument('--time-div', type=float, default=.5)
    capture = sub.add_parser('capture')
    capture.add_argument('folder', type=Path)
    args = parser.parse_args()
    with Scope() as scope:
        if args.action == 'probe': result = scope.settings()
        elif args.action == 'arm': result = scope.arm_uart(args.trigger, args.time_div)
        else: result = scope.capture(args.folder)
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
