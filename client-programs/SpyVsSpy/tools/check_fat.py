#!/usr/bin/env python3
"""Run the resident AVR FAT parser against sparse, debugger-backed SD disks."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess

from emulator import Emulator
from rom import ROOT, write_if_changed


def build(args, name, sources, extra=()):
    out = ROOT / "data/tests" / name
    out.mkdir(parents=True, exist_ok=True)
    elf = out / (name + ".elf")
    subprocess.run([args.avr_prefix + "gcc", "-mmcu=atmega644", "-Os", "-g",
                    "-ffunction-sections", "-fdata-sections", "-Wl,--gc-sections,--undefined=__do_clear_bss",
                    "-DSPY_SD_CONTEXT=spy_sd_context", "-DSPY_SD_BUFFER=spy_sd_buffer", *extra,
                    "-x", "assembler-with-cpp", *[str(ROOT / s) for s in sources], "-o", str(elf)],
                   cwd=ROOT / "default", check=True)
    subprocess.run([args.avr_prefix + "objcopy", "-O", "ihex", str(elf), str(elf.with_suffix(".hex"))], check=True)
    subprocess.run([str(Path(args.packrom).resolve()), str(elf.with_suffix(".hex")), str(elf.with_suffix(".uze")),
                    "../gameinfo.properties"], cwd=ROOT / "default", check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
        [args.avr_prefix + "nm", "-n", str(elf)], text=True).splitlines() if len(p := line.split()) == 3}
    return elf, symbols


def write_memory(emu, region, address, value):
    requests = [f"WRITE_MEM {region} {address+start} " + " ".join(map(str, value[start:start+256]))
                for start in range(0, len(value), 256)]
    results = emu.commands(requests)
    assert sum(result["written"] for result in results) == len(value), "Truncated emulator memory write"


class Disk:
    def __init__(self, kind=16, partition=False, spc=1, count=None, active=False):
        self.kind, self.volume, self.spc = kind, 2048 if partition else 0, spc
        count = count or (5000 if kind == 16 else 70000)
        self.fatsize = (count+2+(255 if kind == 16 else 127)) // (256 if kind == 16 else 128)
        self.reserved = 1 if kind == 16 else 32
        self.fat = self.volume+self.reserved+(self.fatsize if active else 0)
        self.root = self.volume+self.reserved+2*self.fatsize
        self.data = self.root+(32 if kind == 16 else 0)
        total = self.data-self.volume+count*spc
        bpb = bytearray(512)
        bpb[:3] = b"\xeb\x3c\x90"
        struct.pack_into("<HBHBHHBHHHII", bpb, 11, 512, spc, self.reserved, 2,
                         512 if kind == 16 else 0, total if total < 65536 else 0,
                         0xf8, self.fatsize if kind == 16 else 0, 32, 64,
                         self.volume, total if total >= 65536 else 0)
        if kind == 32:
            struct.pack_into("<IHHI", bpb, 36, self.fatsize, 0x81 if active else 0, 0, 5)
        bpb[510:] = b"\x55\xaa"
        self.sectors = {self.volume: bpb}
        if partition:
            mbr = bytearray(512)
            mbr[450] = 0x0e if kind == 16 else 0x0c
            struct.pack_into("<II", mbr, 454, self.volume, total)
            mbr[510:] = b"\x55\xaa"
            self.sectors[0] = mbr
        self.fail = set()
        self.chain = [2, 300, 7]
        for cluster, nxt in zip(self.chain, self.chain[1:]+[self.eoc]):
            self.link(cluster, nxt)
        # Root file entry follows a whole directory sector/cluster of deleted
        # entries, plus a matching directory and LFN entry that must be skipped.
        first = self.root if kind == 16 else self.lba(5)
        for n in range(1 if kind == 16 else spc):
            self.sectors[first+n] = bytearray(b"\xe5"+bytes(31))*16
        if kind == 32:
            self.link(5, 9)
            self.link(9, self.eoc)
        directory = bytearray(512)
        for slot, attr in ((0, 0x10), (1, 0x0f), (2, 0x20)):
            p = slot*32
            directory[p:p+11] = b"SPYVSSPYUZE"
            directory[p+11] = attr
            struct.pack_into("<H", directory, p+26, 2)
            struct.pack_into("<I", directory, p+28, len(self.chain)*spc*512)
        self.directory = self.root+1 if kind == 16 else self.lba(9)
        self.sectors[self.directory] = directory
        self.expected = []
        for cluster in self.chain:
            for offset in range(spc):
                n = len(self.expected)
                block = bytes(((i*37+n*19) ^ (i >> 3)) & 255 for i in range(512))
                self.expected.append(block)
                self.sectors[self.lba(cluster)+offset] = bytearray(block)

    @property
    def eoc(self):
        return 0xffff if self.kind == 16 else 0x0fffffff

    def lba(self, cluster):
        return self.data+(cluster-2)*self.spc

    def link(self, cluster, nxt):
        width = 2 if self.kind == 16 else 4
        sector, offset = divmod(cluster*width, 512)
        block = self.sectors.setdefault(self.fat+sector, bytearray(512))
        struct.pack_into("<H" if width == 2 else "<I", block, offset, nxt)

    def digest(self):
        h = sha256()
        for lba, block in sorted(self.sectors.items()):
            h.update(struct.pack("<I", lba)+block)
        return h.hexdigest()


def run_case(args, elf, symbols, name, disk, count=None, status=0, stage=3, expected=None):
    s = lambda name: symbols[name] & 65535
    expected = disk.expected if expected is None else expected
    with Emulator(args.emulator, elf.with_suffix(".uze"), elf.parent / name) as emu:
        emu.command(f"RUN_TO {symbols['main']//2}")
        emu.wait()
        write_memory(emu, "SRAM", s("fat_count"), struct.pack("<H", count or len(expected)))
        for label in ("fat_io_yield", "fat_data_yield", "fat_done"):
            emu.command(f"BREAK SET {symbols[label]//2}")
        requests, actual = [], []
        emu.command("RESUME")
        for _ in range(4096):
            state = emu.wait()
            pc = emu.command("READ_REGS")["pc"]
            if pc == symbols["fat_done"]//2:
                break
            if pc == symbols["fat_io_yield"]//2:
                lba = int.from_bytes(emu.memory("SRAM", s("fat_io_lba"), 4), "little")
                dest = int.from_bytes(emu.memory("SRAM", s("fat_io_dest"), 2), "little")
                requests.append(lba)
                assert dest == s("spy_sd_buffer"), (name, "wrong buffer", dest)
                if lba in disk.fail:
                    write_memory(emu, "SRAM", s("fat_io_status"), b"\1")
                else:
                    assert lba in disk.sectors, (name, "read outside sparse image", lba)
                    write_memory(emu, "SRAM", dest, disk.sectors[lba])
                    write_memory(emu, "SRAM", s("fat_io_status"), b"\0")
            elif pc == symbols["fat_data_yield"]//2:
                block = emu.memory("SRAM", s("spy_sd_buffer"), 512)
                index = len(actual)
                assert index < len(expected) and block == expected[index], (name, "data mismatch", index)
                actual.append(block)
            else:
                raise AssertionError((name, state))
            emu.command(f"BREAK CLEAR {pc}")
            emu.command("STEP_INTO")
            emu.wait()
            emu.command(f"BREAK SET {pc}")
            emu.command("RESUME")
        else:
            raise AssertionError((name, "unbounded traversal", requests[-20:]))
        result = emu.memory("SRAM", s("fat_status"), 2)
        assert result == bytes([status, stage]), (name, "wrong status/stage", list(result), requests)
        assert len(actual) == len(expected), (name, "wrong read count", len(actual), len(expected))
        assert emu.memory("SRAM", 1, 1) == b"\0", (name, "r1 not zero")
    print(f"PASS: FAT {name}, {len(requests)} disk reads, {len(actual)} data sectors", flush=True)
    return {"name": name, "disk_sha256": disk.digest(), "io_error_sectors": sorted(disk.fail),
            "requested_sectors": requests, "status": status, "stage": stage,
            "data_bytes_compared": len(actual)*512}


def main(args):
    sources = ("src/storage_fat.S", "src/storage_fat.h", "src/storage_config.h", "tests/fat_fixture.S")
    elf, symbols = build(args, "fat", (sources[0], sources[-1]))
    results = []
    def check(name, disk, **kwargs):
        results.append(run_case(args, elf, symbols, name, disk, **kwargs))
    for kind in (16, 32):
        for part in (False, True):
            for spc in (1, 4):
                d = Disk(kind, part, spc, active=(kind == 32))
                check(f"fat{kind}-{'mbr' if part else 'vbr'}-spc{spc}", d)
        d = Disk(kind)
        check(f"fat{kind}-eoc", d, count=4, status=5)
        for value, label in ((0, "free"), (1, "reserved1"), (d.eoc-8, "bad"),
                             (d.eoc-15, "reserved"), (123456 if kind == 32 else 6000, "range")):
            d = Disk(kind)
            d.link(2, value)
            check(f"fat{kind}-{label}", d, count=4, status=4, expected=d.expected[:1])
        d = Disk(kind)
        d.link(7, 2)
        check(f"fat{kind}-cycle", d, count=20, status=4,
              expected=d.expected+d.expected[:3])
        fat_error = d.fat if kind == 16 else d.fat+(300*4)//512
        for where, stage in ((0, 1), (d.directory, 2), (d.lba(2), 3), (fat_error, 3)):
            d = Disk(kind)
            d.fail.add(where)
            expected = d.expected[:(1 if kind == 16 else 2)] if where == fat_error else []
            check(f"fat{kind}-io-{where}", d, status=1, stage=stage, expected=expected, count=4)
        for mutation in ("signature", "sector-size", "spc", "capacity", "small-volume"):
            d = Disk(kind)
            b = d.sectors[0]
            if mutation == "signature": b[510] = 0
            elif mutation == "sector-size": struct.pack_into("<H", b, 11, 1024)
            elif mutation == "spc": b[13] = 3
            elif mutation == "capacity": struct.pack_into("<H" if kind == 16 else "<I", b, 22 if kind == 16 else 36, 1)
            else:
                struct.pack_into("<H", b, 19, 10)
            check(f"fat{kind}-bad-{mutation}", d, status=2, stage=1, expected=[])
        d = Disk(kind)
        d.sectors[d.directory][64] = 0
        check(f"fat{kind}-not-found", d, status=3, stage=2, expected=[])
    d = Disk(32)
    d.link(9, 5)
    d.sectors[d.directory] = bytearray(b"\xe5"+bytes(31))*16
    check("fat32-directory-cycle", d, status=4, stage=2, expected=[])
    d = Disk(32)
    d.sectors[0][40] = 0x82
    check("fat32-invalid-active-fat", d, status=2, stage=1, expected=[])
    # Near FAT16's type boundary, reserved cluster values still cannot be read.
    d = Disk(16, count=65524)
    d.link(2, 0xfff0)
    check("fat16-reserved-high-volume", d, status=4, expected=d.expected[:1], count=4)
    report = {"passed": True, "scope": "actual AVR FAT parser; synthetic sparse sector device, not SD electrical/protocol validation",
              "sources": {p: sha256((ROOT / p).read_bytes()).hexdigest() for p in sources}, "cases": results}
    write_if_changed(elf.parent / "report.json", json.dumps(report, indent=2)+"\n")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--emulator", required=True)
    p.add_argument("--packrom", required=True)
    p.add_argument("--avr-prefix", default="avr-")
    main(p.parse_args())
