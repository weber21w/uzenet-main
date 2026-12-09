#!/usr/bin/env python3
"""FAT installation worker for Room's certificate-bound boot job. GPL-3.0-or-later."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import sys
import threading
import time

from unfs_fat import FatVolume, short_name, validate_rom
from unfs_protocol import (NAK, DeviceDecoder,
                           exit_request, parse_block_reply, parse_completion_reply,
                           program_request, progress_request, read_request, write_requests)

OK, INVALID, NEEDS_SD, REJECTED, NO_READY, UNKNOWN, INSTALLED, PROGRAM_ACCEPTED, NO_SD, INVALID_CARD = range(10)


class TransferError(Exception):
    def __init__(self, status):
        self.status = status
        super().__init__(f'transfer status {status}')


class PipeTransport:
    def __init__(self):
        self.incoming, self.outgoing = sys.stdin.buffer, sys.stdout.buffer

    def exact(self, count):
        data = self.incoming.read(count)
        if len(data) != count:
            raise TransferError(UNKNOWN)
        return data

    def request(self, data):
        self.outgoing.write(data)
        self.outgoing.flush()

    def begin(self):
        self.request(b'B')
        status, flags = self.exact(2)
        if status:
            raise TransferError(status)
        return flags

    def send(self, data):
        self.request(b'S' + struct.pack('<I', len(data)) + data)
        status = self.exact(1)[0]
        if status:
            raise TransferError(status)

    def receive(self, deadline):
        while True:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TransferError(UNKNOWN)
            self.request(b'R' + struct.pack('<I', min(30000, max(1, int(remaining * 1000)))))
            status, byte = self.exact(2)
            if status == 1:
                return byte
            if status != 0:
                raise TransferError(UNKNOWN)


class Session:
    def __init__(self, transport, flags):
        self.transport, self.flags = transport, flags
        self.lock = threading.Lock()
        self.last = time.monotonic()
        self.failed = None
        self.stop = threading.Event()
        self.thread = None

    def reply(self, size, timeout):
        deadline = time.monotonic() + timeout
        wire, plain, decoder = bytearray(), bytearray(), DeviceDecoder()
        while len(plain) < size:
            byte = self.transport.receive(deadline)
            wire.append(byte)
            try:
                plain.extend(decoder.feed(bytes([byte])))
            except ValueError as error:
                raise TransferError(UNKNOWN) from error
            if plain[:1] == bytes([NAK]):
                raise TransferError(REJECTED)
        decoder.finish()
        return bytes(wire)

    def exchange(self, request, *, sector=False, timeout=20, progress=None):
        with self.lock:
            if self.failed:
                raise self.failed
            try:
                # Pipeline the display frame behind W. AVR applies it only after
                # successful writes; there is no extra network round trip.
                display = b'' if progress is None else progress_request(progress)
                self.transport.send(request + display)
                reply = self.reply(515 if sector else 3, timeout)
                result = parse_block_reply(reply, 512) if sector else parse_completion_reply(reply, request)
                if display:
                    parse_completion_reply(self.reply(3, timeout), display)
                self.last = time.monotonic()
                return result
            except (TransferError, ValueError) as error:
                self.failed = error if isinstance(error, TransferError) else TransferError(UNKNOWN)
                raise self.failed

    def read(self, lba):
        return self.exchange(read_request(lba, bool(self.flags & 2)), sector=True)

    def keepalive(self, sector_zero):
        # Disk fsync/planning can stall the worker while AVR waits for a frame.
        # R is harmless and keeps the existing inactivity timer alive. All
        # exchanges are serialized, including an entire write + completion.
        def run():
            while not self.stop.wait(.2):
                if time.monotonic() - self.last < .8:
                    continue
                try:
                    if self.read(0) != sector_zero:
                        raise TransferError(UNKNOWN)
                except Exception as error:
                    self.failed = error
                    return
        self.thread = threading.Thread(target=run, daemon=True)
        self.thread.start()

    def stop_keepalive(self):
        self.stop.set()
        if self.thread:
            self.thread.join()
        if self.failed:
            raise self.failed


def durable(path, data):
    temporary = path.with_name('.' + path.name + '.tmp')
    fd = os.open(temporary, os.O_WRONLY | os.O_CREAT | os.O_TRUNC | os.O_NOFOLLOW, 0o600)
    with os.fdopen(fd, 'wb') as output:
        output.write(data)
        output.flush()
        os.fsync(output.fileno())
    temporary.replace(path)
    fd = os.open(path.parent, os.O_RDONLY | os.O_DIRECTORY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def save_json(path, value):
    durable(path, (json.dumps(value, indent=2) + '\n').encode())


def update_filename(volume, checksum):
    """Find one installed root UZE by executable CRC; preserve its 8.3 name.

    The browser sends a cached identity, not a filename. Never guess between
    duplicate CRCs, and never install a new name when the SD copy disappeared.
    """
    if not isinstance(checksum, int) or not 0 <= checksum <= 0xffffffff:
        raise ValueError('invalid update identity')
    sectors = (range(volume.root_start, volume.root_start + volume.root_size)
               if volume.bits == 16 else
               (volume.cluster_sector(cluster) + offset
                for cluster in volume.chain(volume.root_cluster) for offset in range(volume.spc)))
    matches = []
    for index, lba in enumerate(sectors):
        sector = volume.read(lba)
        slots = min(16, volume.root_entries - index * 16) if volume.bits == 16 else 16
        for offset in range(0, slots * 32, 32):
            entry = sector[offset:offset + 32]
            if entry[0] == 0:
                break
            if entry[0] == 0xe5 or entry[11] & 0x18 or entry[8:11] != b'UZE':
                continue
            first = int.from_bytes(entry[26:28], 'little')
            if volume.bits == 32:
                first |= int.from_bytes(entry[20:22], 'little') << 16
            if not 2 <= first < volume.cluster_count + 2:
                continue
            header = volume.read(volume.cluster_sector(first))
            size = int.from_bytes(header[8:12], 'little')
            if (header[:6] != b'UZEBOX' or header[7] or not 1 <= size <= 61440 or
                    int.from_bytes(entry[28:32], 'little') < 512 + size or
                    int.from_bytes(header[0x14e:0x152], 'little') != checksum):
                continue
            stem, extension = entry[:8].decode('ascii').rstrip(), entry[8:11].decode('ascii').rstrip()
            if entry[12] & 8:
                stem = stem.lower()
            if entry[12] & 16:
                extension = extension.lower()
            name = stem + '.' + extension
            short_name(name)
            matches.append(name)
        if entry[0] == 0:
            break
    if len(matches) != 1:
        raise ValueError('selected SD ROM is missing or ambiguous')
    return matches[0]


def install(job, transport):
    name = (job / 'filename').read_text()
    short_name(name)
    data = (job / 'rom.uze').read_bytes()
    mode = (job / 'mode').read_text()
    is_rom = name.lower().endswith('.uze')
    if mode not in ('s', 'p') or not data:
        return INVALID
    if is_rom or mode == 'p':
        validate_rom(data)
    flags = transport.begin()
    session = Session(transport, flags)
    writing = False
    try:
        if not flags & 1:
            session.exchange(exit_request())
            return NO_SD
        sector_zero = session.read(0)
        session.keepalive(sector_zero)
        volume = FatVolume(lambda lba: sector_zero if lba == 0 else session.read(lba))
        # P uses BL5's existing FAT reader, whose FAT-start field is 16 bits
        # and whose MBR parser selects partition zero. Fail before any writes.
        if mode == 'p':
            first_partition = struct.unpack_from('<I', sector_zero, 0x1C6)[0]
            if volume.fat_start > 65535 or (volume.start and volume.start != first_partition):
                raise ValueError('volume exceeds BL5 FAT addressing; use SD-only installation')
        marker = json.loads((job / 'request').read_text()) if (job / 'request').exists() else {}
        if 'source_crc32' in marker:
            name = update_filename(volume, marker['source_crc32'])
        plan = volume.install(name, data, validate_uze=is_rom or mode == 'p')
        windows = job / 'windows'
        windows.mkdir(mode=0o700)
        entries = []
        for index, request in enumerate(write_requests(plan, bool(flags & 2))):
            durable(windows / f'{index:06d}.bin', request)
            entries.append({'file': f'{index:06d}.bin', 'bytes': len(request),
                            'request_crc16': request[-2:].hex()})
        # Keep original metadata and exact writes for manual reconciliation.
        snapshot = b''.join(struct.pack('<I', lba) + value for lba, value in sorted(volume.cache.items()))
        durable(job / 'snapshot.bin', snapshot)
        save_json(job / 'plan.json', {'filename': name, 'size': plan.size,
                  'crc32': f'{plan.crc32:08x}', 'first_cluster': plan.first_cluster,
                  'flags': flags, 'partition': volume.start,
                  'snapshot_sha256': hashlib.sha256(snapshot).hexdigest(), 'windows': entries})
        total = sum(entry['bytes'] for entry in entries)
        confirmed, started = 0, time.monotonic()
        for index, entry in enumerate(entries):
            progress = {'phase': 'writing', 'completed_windows': index, 'inflight_window': index,
                        'bytes_confirmed': confirmed, 'bytes_total': total}
            elapsed = time.monotonic() - started
            rate = confirmed / elapsed if confirmed else 0
            progress.update(bytes_per_second=round(rate, 1),
                            seconds_remaining=round((total-confirmed)/rate) if rate else None)
            save_json(job / 'progress.json', progress)  # Durable before W.
            request = (windows / entry['file']).read_bytes()
            writing = True
            # Each card sector has its own bounded busy wait. Do not mistake
            # a slow card for a dead network connection while that loop runs.
            count = (len(request) - 5) // 519
            session.exchange(request, timeout=max(20, count * 15 + 10),
                             progress=38 * (confirmed + len(request)) // total)
            confirmed += len(request)
            progress.update(completed_windows=index + 1, inflight_window=None, bytes_confirmed=confirmed)
            save_json(job / 'progress.json', progress)
        save_json(job / 'progress.json', {'phase': 'installed', 'completed_windows': len(entries),
                  'inflight_window': None, 'bytes_confirmed': total, 'bytes_total': total,
                  'bytes_per_second': round(total / max(.001, time.monotonic() - started), 1),
                  'seconds_remaining': 0})
        session.stop_keepalive()
        session.exchange(program_request(plan.first_cluster) if mode == 'p' else exit_request())
        return PROGRAM_ACCEPTED if mode == 'p' else INSTALLED
    except (ValueError, OSError) as error:
        print(str(error), file=sys.stderr)
        session.stop_keepalive()
        if writing:
            raise TransferError(UNKNOWN)
        session.exchange(exit_request())
        return INVALID_CARD
    finally:
        session.stop.set()
        if session.thread:
            session.thread.join()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--job-fd', type=int, required=True)
    args = parser.parse_args()
    transport = PipeTransport()
    try:
        result = install(Path(f'/proc/self/fd/{args.job_fd}'), transport)
    except TransferError as error:
        result = error.status
    except (OSError, ValueError) as error:
        print(str(error), file=sys.stderr)
        result = INVALID
    except Exception as error:
        print(str(error), file=sys.stderr)
        result = UNKNOWN
    try:
        transport.request(b'D' + bytes([result]))
    except BrokenPipeError:
        pass


if __name__ == '__main__':
    main()
