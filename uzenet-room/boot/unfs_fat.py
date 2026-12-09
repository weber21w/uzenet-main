"""Server-side FAT16/32 installation planner for the Uzenet bootloader.

GPL-3.0-or-later. Input is a read_sector(lba) callback, not a local block
device. Output is ordered sector writes; planning itself changes no card
data. The UNFS transport executes these in bounded RAM windows.
This module deliberately defines no wire commands or protocol versions.
"""
from dataclasses import dataclass
import binascii
import struct
import zlib


def u16(data, offset):
    return struct.unpack_from('<H', data, offset)[0]


def u32(data, offset):
    return struct.unpack_from('<I', data, offset)[0]


def short_name(name):
    """Encode one ASCII 8.3 filename, with FAT's lowercase display flags."""
    parts = name.split('.')
    if len(parts) != 2 or not 1 <= len(parts[0]) <= 8 or not 1 <= len(parts[1]) <= 3:
        raise ValueError('an original 8.3 filename is required')
    allowed = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789$%'-_@~`!(){}^#&"
    if any(ord(char) > 127 or char.upper() not in allowed for part in parts for char in part):
        raise ValueError('invalid ASCII short filename')
    nt_flags = sum(flag for part, flag in zip(parts, (8, 16))
                   if part == part.lower() and part != part.upper())
    return ''.join(part.upper().ljust(width) for part, width in zip(parts, (8, 3))).encode('ascii'), nt_flags


def validate_rom(data):
    if len(data) < 512 or data[:6] != b'UZEBOX' or data[7] != 0:
        raise ValueError('expected an ATmega644 .uze file')
    size = u32(data, 8)
    if not 1 <= size <= 61440 or len(data) < 512 + size:
        raise ValueError('invalid or truncated .uze executable')
    if zlib.crc32(data[512:512 + size]) != u32(data, 0x14E):
        raise ValueError('.uze executable CRC32 mismatch')
    dependency = u32(data, 0x195)
    if dependency and len(data) < 61952 + dependency:
        raise ValueError('truncated appended dependency')
    if len(data) > 0xFFFFFFFF:
        raise ValueError('file exceeds FAT size limit')


@dataclass(frozen=True)
class SectorWrite:
    phase: str
    lba: int
    data: bytes

    def packet(self):
        """Data plus the SD card's two big-endian CRC16 bytes (514 total)."""
        return self.data + binascii.crc_hqx(self.data, 0).to_bytes(2, 'big')


@dataclass(frozen=True)
class InstallPlan:
    name: str
    size: int
    crc32: int
    first_cluster: int
    writes: tuple

    def runs(self, max_sectors=126):
        """Ordered phase windows; explicit addresses permit fragmented sectors.

        126 records fit the AVR's u16 payload length. Keep publication phase
        barriers, but do not introduce network round trips at every extent.
        """
        if not 1 <= max_sectors <= 126:
            raise ValueError('RAM windows must contain 1..126 sectors')
        run = []
        for write in self.writes:
            if run and (len(run) == max_sectors or write.phase != run[-1].phase):
                yield tuple(run)
                run = []
            run.append(write)
        if run:
            yield tuple(run)


class FatVolume:
    """One installation per instance; require exclusive card access throughout."""
    def __init__(self, read_sector):
        self.source = read_sector
        self.cache, self.overlay, self.dirty_fat = {}, {}, {}
        self.writes, self.reserved = [], set()
        self.used = False
        sector0 = self.read(0)
        self.start = 0
        partition_end = 0x100000000
        if not self.is_bpb(sector0):
            if sector0[510:] != b'\x55\xaa':
                raise ValueError('missing MBR/boot signature')
            partitions = [(u32(sector0, offset + 8), u32(sector0, offset + 12))
                          for offset in range(446, 510, 16)
                          if sector0[offset + 4] in (4, 6, 0x0B, 0x0C, 0x0E)]
            for start, length in partitions:
                if start and length and self.is_bpb(self.read(start)):
                    self.start = start
                    partition_end = start + length
                    break
            else:
                raise ValueError('no supported primary FAT partition')
        bpb = self.read(self.start)
        self.spc, self.reserved_sectors = bpb[13], u16(bpb, 14)
        self.fat_count, self.root_entries = bpb[16], u16(bpb, 17)
        self.fat_size = u16(bpb, 22) or u32(bpb, 36)
        total = u16(bpb, 19) or u32(bpb, 32)
        self.root_size = (self.root_entries * 32 + 511) // 512
        overhead = self.reserved_sectors + self.fat_count * self.fat_size + self.root_size
        self.cluster_count = (total - overhead) // self.spc
        if self.cluster_count < 4085:
            raise ValueError('FAT12 is not supported')
        self.bits = 16 if self.cluster_count < 65525 else 32
        self.width = self.bits // 8
        if total <= overhead or self.fat_size * 512 < (self.cluster_count + 2) * self.width:
            raise ValueError('invalid FAT geometry')
        if self.bits == 32 and (u16(bpb, 22) or self.root_entries or u16(bpb, 40) & 0x80 or u16(bpb, 42)):
            raise ValueError('unsupported FAT32 layout, mirroring or version')
        if self.bits == 16 and (not u16(bpb, 22) or not self.root_entries):
            raise ValueError('invalid FAT16 root layout')
        self.fat_start = self.start + self.reserved_sectors
        self.root_start = self.fat_start + self.fat_count * self.fat_size
        self.data_start = self.root_start + self.root_size
        self.end = self.start + total
        if self.end > partition_end or self.end > 0x100000000:
            raise ValueError('FAT volume exceeds its partition/address range')
        self.root_cluster = u32(bpb, 44) & 0x0FFFFFFF if self.bits == 32 else None
        if self.bits == 32:
            self.cluster_sector(self.root_cluster)
        self.eoc = 0xFFFF if self.bits == 16 else 0x0FFFFFFF
        self.fsinfo = []
        if self.bits == 32:
            info, backup = u16(bpb, 48), u16(bpb, 50)
            candidates = [info]
            if 0 < backup < self.reserved_sectors:
                candidates.append(backup + info)
            for offset in candidates:
                if 0 < offset < self.reserved_sectors:
                    data = self.read(self.start + offset)
                    if data[:4] == b'RRaA' and data[484:488] == b'rrAa' and data[508:] == b'\0\0\x55\xaa':
                        self.fsinfo.append(self.start + offset)
        self.hint = u32(self.read(self.fsinfo[0]), 492) if self.fsinfo else 2
        if not 2 <= self.hint < self.cluster_count + 2:
            self.hint = 2

    @staticmethod
    def is_bpb(data):
        return (len(data) == 512 and data[510:] == b'\x55\xaa' and u16(data, 11) == 512
                and data[13] != 0 and data[13] & (data[13] - 1) == 0
                and data[13] <= 128 and u16(data, 14) != 0 and data[16] == 2)

    def read(self, lba):
        if lba in self.overlay:
            return self.overlay[lba]
        if lba not in self.cache:
            data = bytes(self.source(lba))
            if len(data) != 512:
                raise ValueError('short sector read')
            self.cache[lba] = data
        return self.cache[lba]

    def stage(self, lba, data, phase):
        if not self.start <= lba < self.end or len(data) != 512:
            raise ValueError('write outside partition or wrong sector size')
        data = bytes(data)
        self.overlay[lba] = data
        self.writes.append(SectorWrite(phase, lba, data))

    def cluster_sector(self, cluster):
        if not 2 <= cluster < self.cluster_count + 2:
            raise ValueError('cluster outside data region')
        return self.data_start + (cluster - 2) * self.spc

    def fat(self, cluster):
        sector, offset = divmod(cluster * self.width, 512)
        data = self.dirty_fat[sector][0] if sector in self.dirty_fat else self.read(self.fat_start + sector)
        return int.from_bytes(data[offset:offset + self.width], 'little') & self.eoc

    def set_fat(self, cluster, value):
        self.cluster_sector(cluster)
        sector, offset = divmod(cluster * self.width, 512)
        if sector not in self.dirty_fat:
            copies = [bytearray(self.read(self.fat_start + copy * self.fat_size + sector)) for copy in range(self.fat_count)]
            if any(copy != copies[0] for copy in copies[1:]):
                raise ValueError('FAT mirrors disagree')
            self.dirty_fat[sector] = copies
        for data in self.dirty_fat[sector]:
            high = u32(data, offset) & 0xF0000000 if self.bits == 32 else 0
            data[offset:offset + self.width] = (value | high).to_bytes(self.width, 'little')

    def flush_fat(self, phase):
        # Keep each mirror's adjacent sectors together for larger wire windows.
        for index in range(self.fat_count):
            for sector, copies in sorted(self.dirty_fat.items()):
                self.stage(self.fat_start + index * self.fat_size + sector, copies[index], phase)
        self.dirty_fat.clear()

    def chain(self, first):
        seen = set()
        while first:
            self.cluster_sector(first)
            if first in seen:
                raise ValueError('cyclic cluster chain')
            seen.add(first)
            yield first
            following = self.fat(first)
            if following >= self.eoc - 7:
                return
            if not following:
                raise ValueError('cluster chain points to free space')
            first = following

    def allocate(self, count):
        chosen = []
        for start, end in ((self.hint, self.cluster_count + 2), (2, self.hint)):
            for cluster in range(start, end):
                if not self.fat(cluster) and cluster not in self.reserved:
                    self.reserved.add(cluster)
                    chosen.append(cluster)
                    if len(chosen) == count:
                        self.hint = cluster + 1 if cluster < self.cluster_count + 1 else 2
                        return chosen
        raise ValueError('not enough free clusters for copy-on-write installation')

    def install(self, name, rom, *, validate_uze=True):
        if self.used:
            raise ValueError('make a fresh volume snapshot for each installation')
        self.used = True
        name_bytes, nt_flags = short_name(name)
        rom = bytes(rom)
        if validate_uze:
            validate_rom(rom)
        elif not 1 <= len(rom) <= 0xFFFFFFFF:
            raise ValueError("file size must be 1..4294967295 bytes")
        root_chain = list(self.chain(self.root_cluster)) if self.bits == 32 else []
        root_sectors = ([self.cluster_sector(cluster) + offset for cluster in root_chain for offset in range(self.spc)]
                        if root_chain else list(range(self.root_start, self.root_start + self.root_size)))
        free_slot = found = None
        for index, lba in enumerate(root_sectors):
            data = self.read(lba)
            slots = min(16, self.root_entries - index * 16) if self.bits == 16 else 16
            for offset in range(0, slots * 32, 32):
                entry = data[offset:offset + 32]
                if entry[0] in (0, 0xE5) and free_slot is None:
                    free_slot = (lba, offset, entry[0] == 0, index)
                if entry[0] == 0:
                    break
                if entry[0] != 0xE5 and entry[11] != 15 and entry[:11] == name_bytes:
                    if entry[11] & 0x19:
                        raise ValueError('destination is read-only, a directory or a volume label')
                    found = (lba, offset, False, index)
                    break
            if found or entry[0] == 0:
                break
        old_chain = []
        if found:
            lba, offset, _, _ = found
            entry = self.read(lba)[offset:offset + 32]
            first = u16(entry, 26) | ((u16(entry, 20) << 16) if self.bits == 32 else 0)
            old_chain = list(self.chain(first))
            if u32(entry, 28) > len(old_chain) * self.spc * 512:
                raise ValueError('existing file has a truncated cluster chain')
        slot = found or free_slot
        extend_root = slot is None and self.bits == 32
        if slot is None and not extend_root:
            raise ValueError('FAT16 root directory is full')
        needed = (len(rom) + self.spc * 512 - 1) // (self.spc * 512)
        allocated = self.allocate(needed + int(extend_root))
        file_clusters = allocated[:needed]
        position = 0
        for cluster in file_clusters:
            for offset in range(self.spc):
                self.stage(self.cluster_sector(cluster) + offset, rom[position:position + 512].ljust(512, b'\0'), 'data')
                position += 512
        for index, cluster in enumerate(file_clusters):
            self.set_fat(cluster, file_clusters[index + 1] if index + 1 < needed else self.eoc)
        if extend_root:
            new_root = allocated[-1]
            lba = self.cluster_sector(new_root)
            for offset in range(self.spc):
                self.stage(lba + offset, bytes(512), 'data')
            self.set_fat(root_chain[-1], new_root)
            self.set_fat(new_root, self.eoc)
            root_sectors.extend(range(lba, lba + self.spc))
            slot = (lba, 0, True, len(root_sectors) - self.spc)
        self.flush_fat('allocate')
        lba, offset, was_end, index = slot
        directory = bytearray(self.read(lba))
        entry = bytearray(directory[offset:offset + 32]) if found else bytearray(32)
        entry[:11], entry[11], entry[12] = name_bytes, entry[11] | 0x20, nt_flags
        if not found:
            for date_offset in (16, 18, 24):
                struct.pack_into('<H', entry, date_offset, 33)  # 1980-01-01
        struct.pack_into('<H', entry, 20, file_clusters[0] >> 16 if self.bits == 32 else 0)
        struct.pack_into('<H', entry, 26, file_clusters[0] & 65535)
        struct.pack_into('<I', entry, 28, len(rom))
        directory[offset:offset + 32] = entry
        if was_end:
            if offset < 480:
                directory[offset + 32] = 0
            elif index + 1 < len(root_sectors):
                following_lba = root_sectors[index + 1]
                following = bytearray(self.read(following_lba))
                following[0] = 0
                self.stage(following_lba, following, 'directory')
        self.stage(lba, directory, 'publish')
        for cluster in old_chain:
            self.set_fat(cluster, 0)
        self.flush_fat('free-old')
        for lba in self.fsinfo:
            info = bytearray(self.read(lba))
            count = u32(info, 488)
            if count != 0xFFFFFFFF:
                count += len(old_chain) - len(allocated)
                struct.pack_into('<I', info, 488, count if 0 <= count <= self.cluster_count else 0xFFFFFFFF)
            struct.pack_into('<I', info, 492, self.hint)
            self.stage(lba, info, 'fsinfo')
        return InstallPlan(name, len(rom), zlib.crc32(rom), file_clusters[0], tuple(self.writes))
