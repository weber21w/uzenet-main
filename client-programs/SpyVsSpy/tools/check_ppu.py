#!/usr/bin/env python3
"""Original 6502 video-queue effects versus the native AVR/SPI implementation."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
import sys

from check_fat import build, write_memory
from emulator import Emulator
from rom import ROOT, Rom, source_rom, write_if_changed

PRIORITY = (0x40, 0x80, 2, 4, 8, 0x10, 0x20, 1)


class VideoMemory(list):
    """Small reference bus for the actual 6502 $930C code, not a port model.

    Only the source routine's PPU register effects are supplied. The sprite
    DMA, NMI clock/audio and active rendering are outside this call boundary.
    """
    def __init__(self, rom, before, nametables, palette, registers):
        super().__init__(before + bytes(0x8000-2048) + rom.prg)
        self.nametables = bytearray(nametables)
        self.palette = bytearray(palette)
        self.mask, self.address = registers[0], int.from_bytes(registers[1:3], "little")
        self.latch = 0
        self.high = 0
        self.writes = []

    def __getitem__(self, address):
        if address == 0x2002:
            self.latch = 0
            return 0
        return super().__getitem__(address)

    def __setitem__(self, address, value):
        if address == 0x2006:
            if self.latch:
                self.address = self.high | value
            else:
                self.high = (value & 63) << 8
            self.latch ^= 1
        elif address == 0x2007:
            address = self.address & 0x3fff
            self.writes.append((address, value))
            if 0x3f00 <= address:
                index = address & 31
                if index & 0x13 == 0x10:
                    index &= 15
                self.palette[index] = value & 63
                if index & 3 == 0:
                    self.palette[index ^ 16] = value & 63
            elif 0x2000 <= address:
                self.nametables[address & 2047] = value
            self.address = (self.address+(32 if super().__getitem__(0) & 4 else 1)) & 0x3fff
        elif address == 0x2001:
            self.mask = value
        elif address == 0x2005:
            self.latch ^= 1
        else:
            super().__setitem__(address, value)


def reference(MPU, rom, before, nt, palette, registers):
    bus = VideoMemory(rom, before, nt, palette, registers)
    cpu = MPU(memory=bus)
    cpu.pc, cpu.sp, cpu.p = 0x930c, 0xfd, 0x20
    bus[0x1fe:0x200] = [255, 0x6f]
    for _ in range(30000):
        cpu.step()
        if cpu.pc == 0x7000:
            selected = next((bit for bit in PRIORITY if before[7] & bit), 0)
            regs = bytes([bus.mask])+struct.pack("<H", bus.address)+bytes([selected])
            return bytes(bus[:2048]), bytes(bus.nametables), bytes(bus.palette), regs, bus.writes
    raise AssertionError("Original PPU update failed to return")


def cases():
    rng = random.Random(0x930c)
    out = []
    def add(name, flags, selector=2, mask=0x18, ctrl=0x10, queue=0, lower=0, stop=None):
        before = bytearray(rng.randbytes(2048))
        before[0], before[1], before[7], before[0x62], before[0x81] = ctrl, mask, flags, selector, queue
        before[0x0d], before[0xbb] = lower, lower
        for i in range(0, 48, 3):
            struct.pack_into("<HB", before, 0x453+i, 0x2000+(i//3)*32, (i*7+flags) & 255)
        if stop:
            for offset, value in stop.items(): before[offset] = value
        nt = rng.randbytes(2048)
        pal = bytearray(byte & 63 for byte in rng.randbytes(32))
        for i in (0, 4, 8, 12): pal[i+16] = pal[i]
        regs = bytes([0x18, 0, 0, 0])
        out.append((name, bytes(before), nt, bytes(pal), regs))
    for flags in range(256):
        add(f"priority-{flags:02x}", flags, selector=flags % 3, mask=flags, queue=48)
    for selector in range(256):
        add(f"disable-{selector:02x}", 0x40, selector, mask=selector ^ 0x5a)
        add(f"enable-{selector:02x}", 0x80, selector, mask=selector ^ 0xa5)
    for kind in (2, 4, 8, 0x10, 0x20, 1):
        for inc32 in (0, 4):
            for lower in (0, 1, 255):
                add(f"request-{kind:02x}-inc{1 if not inc32 else 32}-lower{lower}", kind,
                    ctrl=0x10 | inc32, queue=48, lower=lower)
    for count in range(0, 49, 3):
        add(f"queue-{count}", 0x10, queue=count)
    # Repeated addresses, sequential-address optimization, palette aliases,
    # mirrored nametables, ignored CHR-ROM writes, and 8/14-bit wraps.
    addresses = (0x1fff, 0x2000, 0x2001, 0x23ff, 0x2400, 0x2800, 0x2c00, 0x3000,
                 0x3eff, 0x3f00, 0x3f04, 0x3f10, 0x3f14, 0x3f1f, 0x3fff, 0xffff)
    for inc32 in (0, 4):
        for start in addresses:
            changes = {}
            for i, address in enumerate((start, (start+1) & 65535, start, (start+32) & 65535)):
                for j, byte in enumerate(struct.pack("<HB", address, 0xff-i)):
                    changes[0x453+i*3+j] = byte
            add(f"queue-address-{start:04x}-inc{1 if not inc32 else 32}", 0x10,
                ctrl=0x10 | inc32, queue=12, stop=changes)
    for count in (1, 2, 127, 128, 254, 255):
        add(f"queue-index-wrap-{count}", 0x10, queue=count)
    return out


def main(args):
    if args.py65_path:
        sys.path.insert(0, str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom = Rom.read(source_rom())
    source_paths = ("src/ppu_tick.S", "src/ppu_config.h", "src/state_cache.S", "src/state_access.h",
                    "src/storage_spi.S", "src/storage_config.h", "tests/ppu_fixture.S", "data/nmi-outline.bin", "tools/check_ppu.py", "tools/check_fat.py", "tools/emulator.py", str(Path(args.kernel).resolve()/"spiram.s"))
    hashes = {p: sha256((ROOT / p).read_bytes()).hexdigest() for p in source_paths}
    elf, symbols = build(args, "ppu-bulk" if args.frame_bulk else "ppu", ("src/ppu_tick.S", "src/state_cache.S", "src/storage_spi.S",
                                      str(Path(args.kernel).resolve() / "spiram.s"), "tests/ppu_fixture.S"), ("-DSPY_RAM13=1",) if args.frame_bulk else ())
    inputs = cases()
    if args.frame_bulk:
        sample=next(c for c in inputs if c[0]=='priority-08')
        for offset in (None,0,31,32,63):
            _,before,nt,pal,regs=sample
            before=bytearray(before);before[0]&=~4
            before[0x120:0x160]=nt[0x3c0:0x400]
            if offset is not None:before[0x120+offset]^=0xa7
            inputs.append((f'bulk-attributes-{offset}',bytes(before),nt,pal,regs))
    if args.boundary_cases:
        inputs = [case for case in inputs if case[0] in {f"priority-{b:02x}" for b in (0, *PRIORITY)}
                  or case[0].startswith(("request-", "queue-address-", "queue-index-wrap-"))]
    capture_count, capture_hash = 0, None
    if args.captures:
        path = Path(args.captures).resolve()
        data = path.read_bytes()
        metadata = json.loads(path.with_name("report.json").read_text())
        assert metadata["rom_sha256"] == rom.digest
        capture_hash = sha256(data).hexdigest()
        assert metadata["video_capture_sha256"] == capture_hash
        assert data[:8] == b"SPYPPU01" and (len(data)-8) % 8266 == 0
        for index, offset in enumerate(range(8, len(data), 8266)):
            frame, cycles, mask_before, mask_after = struct.unpack_from("<IIBB", data, offset)
            offset += 10
            before = data[offset:offset+2048]
            offset += 2048
            picture = data[offset:offset+2080]
            offset += 2080
            after = data[offset:offset+2048]
            offset += 2048
            picture_after = data[offset:offset+2080]
            registers = bytes([mask_before, 0, 0, 0])
            expected, nt, pal, regs, _ = reference(MPU, rom, before, picture[:2048], picture[2048:], registers)
            # Independently bind the reference bus to real NES execution. The
            # internal active-rendering PPU cursor is not captured or claimed.
            assert expected[:0x160]+expected[0x200:] == after[:0x160]+after[0x200:], ("FCEUX CPU effects", index, frame, cycles)
            assert nt+pal == picture_after, ("FCEUX video effects", index, frame, cycles)
            assert regs[0] == mask_after, ("FCEUX mask effects", index, frame, cycles)
            inputs.append((f"capture-{index}-frame-{frame}", before, picture[:2048], picture[2048:], registers))
            capture_count += 1
    results, compared, ppu_writes = [], 0, 0
    with Emulator(args.emulator, elf.with_suffix(".uze"), elf.parent / "emulator") as emu:
        emu.command(f"RUN_TO {symbols['main']//2}")
        emu.wait()
        emu.command("SD_RESET")
        emu.command(f"RUN_TO {symbols['ppu_run']//2}")
        emu.wait()
        guard = bytes((i*29+53) & 255 for i in range(0x1000-0x200))
        write_memory(emu, "SRAM", 0x200, guard)
        external_guards = []
        for start, end in ((0, 0x10000), (0x10800, 0x15000), (0x15824, 0x20000)):
            value = bytes((i*73+(i >> 9)+31) & 255 for i in range(start, end))
            write_memory(emu, "SPIRAM", start, value)
            external_guards.append((start, value))
        for index, (name, before, nt, palette, registers) in enumerate(inputs):
            if index:
                emu.command(f"RUN_TO {symbols['ppu_run']//2}")
                emu.wait()
            after, expected_nt, expected_pal, expected_regs, writes = reference(MPU, rom, before, nt, palette, registers)
            write_memory(emu, "SPIRAM", 0x10000, before)
            write_memory(emu, "SPIRAM", 0x15000, nt+palette+registers)
            start_cycles = emu.command("READ_REGS")["cycle"]
            if index == 0:
                emu.command(f"RUN_TO {symbols['spy_ppu_tick_930c']//2}")
                emu.wait()
                abi_before = emu.command("READ_REGS")
                emu.command("STEP_OUT")
                emu.wait()
                abi_after = emu.command("READ_REGS")
                for register in (*range(2, 18), 28, 29):
                    assert abi_before["regs"][register] == abi_after["regs"][register], ("PPU ABI", register)
            emu.command(f"RUN_TO {symbols['ppu_done']//2}")
            emu.wait()
            cycles = emu.command("READ_REGS")["cycle"]-start_cycles
            assert emu.memory("SRAM", symbols["ppu_status"] & 65535, 1) == b"\1", name
            actual_state = emu.memory("SPIRAM", 0x10000, 2048)
            assert actual_state[:0x160]+actual_state[0x200:] == after[:0x160]+after[0x200:], (
                name, "source state differs", [(hex(a), actual_state[a], after[a]) for a in range(2048)
                                               if not 0x160 <= a < 0x200 and actual_state[a] != after[a]][:16])
            video = emu.memory("SPIRAM", 0x15000, 2084)
            expected_video = expected_nt+expected_pal+expected_regs
            assert video == expected_video, (name, "PPU output differs", [(hex(a), video[a], expected_video[a])
                                               for a in range(2084) if video[a] != expected_video[a]][:20])
            assert emu.memory("SRAM", symbols["ppu_selected"] & 65535, 1) == expected_regs[-1:], name
            internal = emu.memory("SRAM", 0x200, len(guard))
            for a, (original, actual) in enumerate(zip(guard, internal), 0x200):
                assert original == actual or 0xd1c <= a < 0xe1c or 0xe34 <= a < 0xed4, (name, "renderer memory", hex(a))
            assert emu.command("READ_REGS")["regs"][1] == 0
            results.append({"name": name, "selected_request": expected_regs[-1], "ppu_writes": len(writes),
                            "avr_cycles_including_working_set": cycles})
            compared += 1888+2084
            ppu_writes += len(writes)
            if index % 100 == 0 or index+1 == len(inputs):
                print(f"PASS: native PPU cases {index+1}/{len(inputs)} ({name})", flush=True)
        for start, original in external_guards:
            assert emu.memory("SPIRAM", start, len(original)) == original, ("Video update wrote outside state/video regions", hex(start))
    assert hashes == {p: sha256((ROOT / p).read_bytes()).hexdigest() for p in source_paths}
    report = {"passed": True, "frame_bulk":args.frame_bulk, "fixture_elf_sha256":sha256(elf.read_bytes()).hexdigest(), "rom_sha256": rom.digest, "native_source_sha256": hashes,
              "cases": len(inputs), "compared_bytes": compared, "source_ppu_data_writes": ppu_writes,
              "excluded_source_stack": "$0160..$01FF; source palette/attribute buffers $0100..$015F remain checked",
              "scope": "original $930C video-request CPU/PPU effects versus native AVR on actual emulated SPI RAM; OAM DMA, enclosing NMI, audio and scanout integration excluded",
              "results": results}
    report["captured_original_calls_checked"] = capture_count
    report["video_capture_sha256"] = capture_hash
    report["call_saved_registers_verified"] = True
    report["external_guard_bytes_verified"] = sum(len(value) for _, value in external_guards)
    if args.captures and not args.boundary_cases:
        write_if_changed(elf.parent / "capture-report.json", json.dumps(report, indent=2)+"\n")
    write_if_changed(elf.parent / ("boundary-report.json" if args.boundary_cases else "report.json"), json.dumps(report, indent=2)+"\n")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--emulator", required=True)
    p.add_argument("--packrom", required=True)
    p.add_argument("--kernel", required=True)
    p.add_argument("--py65-path")
    p.add_argument("--avr-prefix", default="avr-")
    p.add_argument("--frame-bulk",action="store_true")
    modes = p.add_mutually_exclusive_group()
    modes.add_argument("--captures", help="FCEUX video.bin generated by capture_reference.py --scheduler")
    modes.add_argument("--boundary-cases", action="store_true", help="Only request/address boundary cases; write a separate guard report")
    main(p.parse_args())
