#!/usr/bin/env python3
"""Check server-side installation plans on disposable mkfs.fat images.

Requires mkfs.fat and fsck.fat. No physical card or network connection is
touched. fsck.fat independently checks allocation/directory/FSInfo results.
"""
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import zlib

from unfs_fat import FatVolume, short_name


for tool in ('mkfs.fat', 'fsck.fat'):
    if not shutil.which(tool):
        raise SystemExit(f'{tool} is required for check-unfs-fat')


class Image:
    def __init__(self, path):
        self.path = path
        self.handle = path.open('r+b')
        self.writes = 0

    def read(self, lba):
        self.handle.seek(lba * 512)
        data = self.handle.read(512)
        assert len(data) == 512, lba
        return data

    def write(self, lba, data):
        assert len(data) == 512
        self.handle.seek(lba * 512)
        self.handle.write(data)
        self.handle.flush()
        self.writes += 1

    def apply(self, plan):
        for write in plan.writes:
            self.write(write.lba, write.data)

    def close(self):
        self.handle.close()


def make_image(folder, bits):
    path = folder / f'fat{bits}.img'
    with path.open('wb') as handle:
        handle.truncate((16 if bits == 16 else 64) * 1024 * 1024)
    args = ['mkfs.fat', '-F', str(bits), '-s', '1', '-n', 'UNFSTEST']
    if bits == 16:
        args += ['-r', '32']
    subprocess.run(args + [str(path)],
                   check=True, stdout=subprocess.DEVNULL)
    return Image(path)


def rom(size, tail=0):
    header = bytearray(512)
    header[:7] = b'UZEBOX\x01'
    data = bytes((index * 31 + 7) & 255 for index in range(size))
    struct.pack_into('<I', header, 8, size)
    struct.pack_into('<I', header, 0x14E, zlib.crc32(data))
    # Keep executable padding and every byte of appended data in the file.
    if tail:
        data = data.ljust(61440, b'\xff') + bytes((index * 17 + 91) & 255 for index in range(tail))
    return bytes(header) + data


def root_location(image):
    volume = FatVolume(image.read)
    if volume.bits == 16:
        return volume, list(range(volume.root_start, volume.root_start + volume.root_size))
    # Decode the directory chain independently of FatVolume.chain.
    result, cluster = [], volume.root_cluster
    while cluster < 0x0FFFFFF8:
        result.extend(volume.data_start + (cluster - 2) * volume.spc + index for index in range(volume.spc))
        sector, offset = divmod(cluster * 4, 512)
        cluster = struct.unpack_from('<I', image.read(volume.fat_start + sector), offset)[0] & 0x0FFFFFFF
    return volume, result


def extract(image, name):
    volume, root = root_location(image)
    encoded = short_name(name)[0]
    for lba in root:
        sector = image.read(lba)
        for offset in range(0, 512, 32):
            entry = sector[offset:offset + 32]
            if entry[:11] != encoded or entry[11] == 15:
                continue
            cluster = int.from_bytes(entry[26:28], 'little')
            if volume.bits == 32:
                cluster |= int.from_bytes(entry[20:22], 'little') << 16
            size = int.from_bytes(entry[28:32], 'little')
            first, chain, data = cluster, [], bytearray()
            while 2 <= cluster < (0xFFF8 if volume.bits == 16 else 0x0FFFFFF8):
                assert cluster not in chain, 'cyclic result'
                chain.append(cluster)
                for index in range(volume.spc):
                    data.extend(image.read(volume.data_start + (cluster - 2) * volume.spc + index))
                sector, offset = divmod(cluster * volume.width, 512)
                cluster = int.from_bytes(image.read(volume.fat_start + sector)[offset:offset + volume.width], 'little')
                if volume.bits == 32:
                    cluster &= 0x0FFFFFFF
            assert len(data) >= size
            return bytes(data[:size]), first, chain
    raise AssertionError(('file not found', name))


def fsck(image):
    result = subprocess.run(['fsck.fat', '-n', str(image.path)], text=True, capture_output=True)
    assert result.returncode == 0, (result.stdout, result.stderr)


def raw_fat(image, volume, cluster, following):
    sector, offset = divmod(cluster * volume.width, 512)
    for copy in range(2):
        lba = volume.fat_start + copy * volume.fat_size + sector
        data = bytearray(image.read(lba))
        data[offset:offset + volume.width] = following.to_bytes(volume.width, 'little')
        image.write(lba, data)


def rejected(image, name, data, match):
    before = image.writes
    try:
        FatVolume(image.read).install(name, data)
    except ValueError as error:
        assert match in str(error), str(error)
    else:
        raise AssertionError(('accepted bad installation', name, match))
    assert image.writes == before


with tempfile.TemporaryDirectory(prefix='unfs-fat-') as temporary:
    folder = Path(temporary)
    for bits in (16, 32):
        image = make_image(folder, bits)
        try:
            payload = rom(12345, tail=140000)  # Larger than all 128 KiB staging RAM.
            before = image.writes
            plan = FatVolume(image.read).install('ROMTAIL.UZE', payload)
            assert image.writes == before, 'planning wrote to the image'
            assert plan.size == len(payload) and plan.crc32 == zlib.crc32(payload)
            runs = list(plan.runs())
            assert all(1 <= len(run) <= 126 for run in runs)
            assert all(len(write.packet()) == 514 for write in plan.writes)
            assert max(sum(4 + len(write.packet()) for write in run) for run in runs) <= 65535
            assert [write for run in runs for write in run] == list(plan.writes)
            assert sum(run[0].phase == 'data' for run in runs) >= 2
            image.apply(plan)
            assert extract(image, 'ROMTAIL.UZE')[0] == payload
            fsck(image)
            _, old_first, old_chain = extract(image, 'ROMTAIL.UZE')

            smaller = rom(255)
            replace = FatVolume(image.read).install('ROMTAIL.UZE', smaller)
            assert replace.first_cluster != old_first
            for write in replace.writes:
                if write.phase == 'publish':
                    # New data/FAT allocation has not damaged the old file.
                    assert extract(image, 'ROMTAIL.UZE')[0] == payload
                image.write(write.lba, write.data)
            assert extract(image, 'ROMTAIL.UZE')[0] == smaller
            volume = FatVolume(image.read)
            assert all(volume.fat(cluster) == 0 for cluster in old_chain)
            fsck(image)

            larger = rom(61000, tail=8000)
            image.apply(FatVolume(image.read).install('ROMTAIL.UZE', larger))
            assert extract(image, 'ROMTAIL.UZE')[0] == larger
            fsck(image)

            # Bad transfers/names fail before a write plan can be executed.
            rejected(image, '../A.UZE', smaller, '8.3')
            rejected(image, 'bad name.uze', smaller, 'invalid')
            rejected(image, 'bad\u0131.uze', smaller, 'invalid')
            corrupt = bytearray(smaller)
            corrupt[-1] ^= 1
            rejected(image, 'BADCRC.UZE', corrupt, 'CRC32')
            rejected(image, 'SHORT.UZE', smaller[:-1], 'truncated')

            # Corrupt existing allocation must not be freed or overwritten.
            _, first, _ = extract(image, 'ROMTAIL.UZE')
            raw_fat(image, volume, first, first)
            rejected(image, 'ROMTAIL.UZE', smaller, 'cyclic')
            print(f'UNFS FAT{bits} OK: complete >128 KiB file/tail, bounded runs, copy-on-write replacement, shrink/grow, fsck, bad input/cyclic-chain rejection')
        finally:
            image.close()

    # Exercise FAT32 root extension and FAT16's fixed root limit.
    for bits in (16, 32):
        image = make_image(folder, bits)
        try:
            volume, root = root_location(image)
            for lba in root:
                data = bytearray(512)
                for offset in range(0, 512, 32):
                    if lba == root[0] and offset == 0:
                        data[:32] = image.read(lba)[:32]  # Keep mkfs's volume label.
                        continue
                    number = (lba - root[0]) * 16 + offset // 32
                    data[offset:offset + 11] = f'F{number:07d}BIN'.encode()
                    data[offset + 11] = 0x20
                image.write(lba, data)
            if bits == 16:
                rejected(image, 'NEW.UZE', rom(100), 'root directory is full')
            else:
                image.apply(FatVolume(image.read).install('NEW.UZE', rom(100)))
                assert extract(image, 'NEW.UZE')[0] == rom(100)
                assert len(root_location(image)[1]) > len(root)
                fsck(image)
            print(f'UNFS FAT{bits} root-capacity handling OK')
        finally:
            image.close()

    # A primary MBR partition must use absolute LBAs without touching the MBR.
    source = make_image(folder, 16)
    source.close()
    path = folder / 'partitioned.img'
    start = 2048
    sectors = source.path.stat().st_size // 512
    with path.open('wb') as handle:
        handle.truncate((start + sectors) * 512)
        mbr = bytearray(512)
        mbr[450] = 6
        struct.pack_into('<II', mbr, 454, start, sectors)
        mbr[510:] = b'\x55\xaa'
        handle.write(mbr)
        handle.seek(start * 512)
        with source.path.open('rb') as original:
            shutil.copyfileobj(original, handle)
    image = Image(path)
    try:
        plan = FatVolume(image.read).install('NETGAME.UZE', rom(1000, tail=8000))
        assert all(start <= write.lba < start + sectors for write in plan.writes)
        image.apply(plan)
        assert image.read(0) == mbr
        assert extract(image, 'NETGAME.UZE')[0] == rom(1000, tail=8000)
        # Check the resulting partition independently with fsck.
        image.handle.seek(start * 512)
        extracted = folder / 'extracted.img'
        with extracted.open('wb') as handle:
            shutil.copyfileobj(image.handle, handle)
        result = subprocess.run(['fsck.fat', '-n', str(extracted)], text=True, capture_output=True)
        assert result.returncode == 0, (result.stdout, result.stderr)
        short_mbr = bytearray(mbr)
        struct.pack_into('<I', short_mbr, 458, 1)
        image.write(0, short_mbr)
        rejected(image, 'NO.UZE', rom(100), 'exceeds its partition')
        print('UNFS MBR OK: partition-relative geometry, absolute sector plans, fsck and partition-boundary rejection')
    finally:
        image.close()

    # Force fragmentation with a valid existing file occupying alternating
    # clusters. Its data and FAT chain must survive the new installation.
    for bits in (16, 32):
        image = make_image(folder, bits)
        try:
            volume, root = root_location(image)
            occupied = (3, 5, 7, 9, 11)
            for index, cluster in enumerate(occupied):
                raw_fat(image, volume, cluster, occupied[index + 1] if index + 1 < len(occupied) else volume.eoc)
                image.write(volume.cluster_sector(cluster), bytes([0xA5]) * 512)
            directory = bytearray(image.read(root[0]))
            directory[32:43] = b'BLOCKS  BIN'
            directory[43] = 0x20
            struct.pack_into('<H', directory, 58, occupied[0])
            struct.pack_into('<I', directory, 60, len(occupied) * 512)
            image.write(root[0], directory)
            if bits == 32:
                for lba in volume.fsinfo:
                    info = bytearray(image.read(lba))
                    struct.pack_into('<I', info, 488, int.from_bytes(info[488:492], 'little') - len(occupied))
                    image.write(lba, info)
            image.apply(FatVolume(image.read).install('FRAG.UZE', rom(10000)))
            assert extract(image, 'FRAG.UZE')[0] == rom(10000)
            assert extract(image, 'BLOCKS.BIN')[0] == bytes([0xA5]) * 2560
            chain = extract(image, 'FRAG.UZE')[2]
            assert any(b != a + 1 for a, b in zip(chain, chain[1:])), chain
            fsck(image)
            print(f'UNFS FAT{bits} fragmentation OK: existing file unchanged, new scattered chain passes fsck')
        finally:
            image.close()

    image = make_image(folder, 16)
    try:
        volume, root = root_location(image)
        first = bytearray(image.read(root[0]))
        for index in range(1, 15):
            offset = index * 32
            first[offset:offset + 11] = f'F{index:07d}BIN'.encode()
            first[offset + 11] = 0x20
        image.write(root[0], first)
        stale = bytearray(512)
        stale[:11], stale[11] = b'STALE   BIN', 0x20
        image.write(root[1], stale)
        image.apply(FatVolume(image.read).install('END.UZE', rom(100)))
        assert image.read(root[1])[0] == 0, 'stale entry exposed past old directory end'
        assert extract(image, 'END.UZE')[0] == rom(100)
        fsck(image)
        protected = bytearray(image.read(root[0]))
        protected[480 + 11] |= 1
        image.write(root[0], protected)
        rejected(image, 'END.UZE', rom(200), 'read-only')
        # Disagreeing mirrors and insufficient free space also produce no writes.
        corrupt_lba = volume.fat_start + volume.fat_size
        data = bytearray(image.read(corrupt_lba))
        data[16] ^= 1
        image.write(corrupt_lba, data)
        rejected(image, 'MIRROR.UZE', rom(100), 'mirrors disagree')
        full = b'\xf7\xff' * 256
        for offset in range(volume.fat_size):
            for copy in range(2):
                image.write(volume.fat_start + copy * volume.fat_size + offset, full)
        rejected(image, 'FULL.UZE', rom(100), 'not enough free')
        print('UNFS failure/boundary checks OK: directory-end marker, read-only destination, FAT mirror mismatch and no-space rejection')
    finally:
        image.close()

print('UNFS FAT planning checks passed; no live card or network used')
