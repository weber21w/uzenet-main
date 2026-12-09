"""Disposable card and independent FAT extraction for boot tunnel tests."""
from pathlib import Path
import binascii
import struct
import subprocess


def exact(peer, size):
    data = bytearray()
    while len(data) < size:
        part = peer.recv(size-len(data))
        assert part, 'TLS closed in a frame'
        data.extend(part)
    return bytes(data)


def quote(data):
    return bytes(data).replace(b'+', b'+\0')


class Disk:
    def __init__(self, path, bits=16):
        self.path = Path(path)
        with self.path.open('wb') as output:
            output.truncate((16 if bits == 16 else 64) * 1024 * 1024)
        subprocess.run(['mkfs.fat', '-F', str(bits), '-s', '1', str(self.path)],
                       check=True, stdout=subprocess.DEVNULL)
        self.file = self.path.open('r+b', buffering=0)
        self.writes = 0

    def read(self, lba):
        self.file.seek(lba * 512)
        data = self.file.read(512)
        assert len(data) == 512
        return data

    def write(self, lba, data):
        assert len(data) == 512 and lba * 512 < self.path.stat().st_size
        self.file.seek(lba * 512)
        self.file.write(data)
        self.writes += 1

    def extract(self, name):
        b = self.read(0)
        u16 = lambda off: int.from_bytes(b[off:off+2], 'little')
        u32 = lambda off: int.from_bytes(b[off:off+4], 'little')
        fat, fat_size, roots, spc = u16(14), u16(22) or u32(36), u16(17), b[13]
        fat32 = not u16(22)
        root_start = fat + b[16] * fat_size
        data_start = root_start + (roots * 32 + 511)//512
        width, eoc = (4, 0x0ffffff8) if fat32 else (2, 0xfff8)
        def chain(first):
            seen = set()
            while first < eoc:
                assert first >= 2 and first not in seen
                seen.add(first)
                for i in range(spc):
                    yield data_start + (first-2)*spc+i
                sector = self.read(fat + first * width // 512)
                offset = first * width % 512
                first = int.from_bytes(sector[offset:offset+width], 'little') & (0x0fffffff if fat32 else 0xffff)
        directories = chain(u32(44)) if fat32 else range(root_start, data_start)
        stem, extension = name.upper().split('.')
        encoded = (stem.ljust(8) + extension.ljust(3)).encode()
        for lba in directories:
            sector = self.read(lba)
            for offset in range(0, 512, 32):
                entry = sector[offset:offset+32]
                if entry[:11] != encoded or entry[11] == 15:
                    continue
                first = int.from_bytes(entry[26:28], 'little')
                if fat32:
                    first |= int.from_bytes(entry[20:22], 'little') << 16
                data = b''.join(self.read(lba) for lba in chain(first))
                return data[:int.from_bytes(entry[28:32], 'little')], first
        raise AssertionError(f'file {name} absent')

    def check(self):
        result = subprocess.run(['fsck.fat', '-n', str(self.path)], text=True, capture_output=True)
        assert result.returncode == 0, result.stdout + result.stderr

    def close(self):
        self.file.close()


def serve(peer, disk, *, flags=3, expected_name=None, expected_data=None, abort_window=None, reject_window=None, update=False):
    peer.settimeout(20)
    prefix = b'UNFS\x1b' if update else b'UNFSUNFS\x1b'
    assert exact(peer, len(prefix)) == prefix
    peer.sendall(quote(b'\x06' + bytes([flags]) + struct.pack('<H', binascii.crc_hqx(bytes([flags]), 0))))
    windows, opcodes, progress = 0, [], []
    while True:
        header = exact(peer, 3)
        length, command = int.from_bytes(header[:2], 'little'), header[2:]
        body, checksum = exact(peer, length), exact(peer, 2)
        assert binascii.crc_hqx(header + body, 0) == int.from_bytes(checksum, 'little')
        opcodes.append(command)
        def lba(data):
            address = int.from_bytes(data, 'little')
            assert flags & 2 or address % 512 == 0
            return address if flags & 2 else address // 512
        if command == b'R':
            assert length == 4
            data = disk.read(lba(body))
            peer.sendall(quote(b'\x06' + data + struct.pack('<H', binascii.crc_hqx(data, 0))))
        elif command == b'W':
            assert 0 < length <= 126 * 519 and length % 519 == 0
            if windows == abort_window:
                return opcodes  # Caller closes without a completion.
            next_lba = None
            for offset in range(0, length, 519):
                record = body[offset:offset+519]
                assert binascii.crc_hqx(record[5:517], 0) == int.from_bytes(record[517:], 'big')
                run_flags = record[4]
                assert run_flags <= 3
                if run_flags & 1:
                    assert next_lba is None
                    next_lba = lba(record[:4])
                assert next_lba == lba(record[:4])
                disk.write(next_lba, record[5:517])
                next_lba = None if run_flags & 2 else next_lba + 1
                if windows == reject_window:
                    peer.sendall(b'\x15')
                    # The sole allowed pipelined frame is already on the wire.
                    display = exact(peer, 5)
                    assert display[:2] == bytes(2) and 1 <= display[2] <= 39
                    assert binascii.crc_hqx(display[:3], 0) == int.from_bytes(display[3:], 'little')
                    return opcodes  # SD error after one accepted sector.
            assert next_lba is None, 'run crosses frame boundary'
            windows += 1
            peer.sendall(quote(b'\x06' + checksum))
        elif 1 <= command[0] <= 39:
            assert length == 0
            if update and not windows:
                assert command == b'\1', 'only zero-progress keepalives before writes'
                peer.sendall(quote(b'\x06' + checksum))
                continue
            assert windows
            width = command[0] - 1
            assert not progress or width >= progress[-1]
            assert len(progress) + 1 == windows, 'one pipelined display per window'
            progress.append(width)
            peer.sendall(quote(b'\x06' + checksum))
        elif command in (b'P', b'X'):
            assert length == (4 if command == b'P' else 0)
            if expected_name:
                assert len(progress) == windows and progress[-1] == 38
                data, first = disk.extract(expected_name)
                assert data == expected_data, 'full original file must exist before P/X'
                if command == b'P':
                    assert int.from_bytes(body, 'little') == first
            peer.sendall(quote(b'\x06' + checksum))
            return opcodes
        else:
            raise AssertionError(command)
