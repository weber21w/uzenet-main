#!/usr/bin/env python3
"""Batch original-6502/native-AVR state-effect oracle for source game routines."""
import argparse
import binascii
import json
import random
import struct
import subprocess
import sys
from pathlib import Path
from hashlib import sha256
from emulator import Emulator
from rom import ROOT, Rom, source_rom, write_if_changed

ROUTINES = [0x8950, 0x89b9, 0x8341, 0x82e7, 0xe050, 0xda55, 0xdaac]


def cases():
    result = []
    def add(kind, patches):
        result.append((kind, len(result) * 79 & 255, patches))
    # Every source gate byte on both player slots, plus coordinate wrap cases.
    for player in (0, 32):
        base = {0x1d: 0x80, 0x3d: 0x80, 0x25: 0x24, 0x45: 0x28,
                0x26: 0, 0x46: 0, 0x27: 0, 0x47: 0, 0x37: 0, 0x57: 0,
                0x1e: 0, 0x1f: 255, 0x3e: 255, 0x3f: 0}
        for field in (0x1d, 0x25, 0x26, 0x27, 0x37):
            for value in range(256):
                add(0, base | {field + player: value})
        for direction in range(16):
            for coordinate in (0, 1, 127, 128, 254, 255):
                add(0, base | {0x25 + player: 0x20 | direction,
                               0x1e + player: coordinate, 0x1f + player: coordinate})
        for value in range(256):
            add(1, base | {0x25 + player: value, 0x2d + player: value,
                           0x4d - player: 15 - (value & 15)})
            add(1, base | {0x27 + player: value})
    # Run all phase values, stopped-player bits and decimal borrow boundaries.
    digits = (0, 1, 9, 10, 59, 60, 599, 600, 3599)
    def timer(seconds):
        return f"{seconds // 60:02d}:{seconds % 60:02d}".encode()
    for phase in range(256):
        for stopped in (0, 4):
            patch = {0x0c: phase, 0x1d: 0x80 | stopped, 0x3d: 0x80,
                     **dict(enumerate(timer(digits[phase % len(digits)]), 0x400)),
                     **dict(enumerate(timer(digits[(phase + 3) % len(digits)]), 0x406))}
            add(2, patch)
    for value in range(256):
        add(2, {0x0c: 60, 0x1d: value, 0x3d: value ^ 4,
                0x400: value, 0x401: value, 0x403: value, 0x404: value,
                0x406: value, 0x407: value, 0x409: value, 0x40a: value})
        add(3, {0x5d: value, 0x7af: value % 3})
    # Deterministic adversarial combinations expose gate interactions and
    # unexpected writes beyond the explicitly checked output mutations.
    rng = random.Random(0x6502)
    fields = (0x0c, 0x1d, 0x3d, 0x25, 0x45, 0x26, 0x46, 0x27, 0x47,
              0x2d, 0x4d, 0x37, 0x57, 0x51, 0x5d, 0x7af)
    for _ in range(256):
        add(rng.randrange(4), {address: rng.randrange(256) for address in fields})
    # Every human/AI pad byte, direction transition, player selection bit,
    # high action bit, and the held-direction inventory gate on both players.
    for player in (0, 32):
        base = {0x1d: 0x80, 0x3d: 0x81, 0x25: 0x21, 0x45: 0x28,
                0x2a: 0, 0x4a: 0, 0x09: 1, 0x0a: 8, 0x6a: 4, 0x6b: 2}
        pad, ai = 0x09+player//32, 0x6a+player//32
        for value in range(256):
            for selector in (0x80, 0x81):
                add(4, base | {0x1d+player: selector, pad: value, ai: value ^ 0xc0})
            for field in (0x1d, 0x25, 0x2a):
                add(4, base | {field+player: value})
        for old in range(16):
            for new in range(16):
                add(4, base | {0x1d+player: 0x80, 0x25+player: 0x70 | old, pad: 0xc0 | new})
    for _ in range(256):
        add(4, {address: rng.randrange(256) for address in
                (0x1d, 0x3d, 0x25, 0x45, 0x2a, 0x4a, 9, 10, 0x6a, 0x6b)})
    for x in range(256):
        # Cover every X, each sloped/flat boundary and both N-bit wrap
        # transitions, alongside the floor and coordinate wrap limits.
        region = 0 if (x-0x40) & 128 else 1 if (x-0x90) & 128 else 2
        adjusted_x = (x + (-8, 0, 9)[region]) & 255
        threshold = ((128-adjusted_x) if region == 0 else 64 if region == 1 else adjusted_x-80) & 255
        ys = {0, 1, 107, 108, 111, 112, 127, 128, 235, 236, 239, 240, 254, 255}
        ys.update((threshold-(0, -2, 0)[region]+delta) & 255 for delta in (-1, 0, 1, 127, 128, 129))
        for y in sorted(ys):
            add(5, {0x1d: 0x80, 0x3d: 0x81, 0x1e: x, 0x1f: y, 0x3e: y, 0x3f: x})
        for player in (0, 32):
            add(6, {0x1d: 0x80, 0x3d: 0x80, 0x1d+player: x,
                    0x25: x ^ 0x20, 0x45: x, 0x20: x ^ 0xff, 0x21: x, 0x40: x, 0x41: x ^ 0x80})
    for _ in range(256):
        add(rng.choice((5, 6)), {address: rng.randrange(256) for address in
                               (0x1d, 0x3d, 0x1e, 0x1f, 0x3e, 0x3f, 0x25, 0x45, 0x20, 0x21, 0x40, 0x41)})
    return result


def main(args):
    if args.py65_path:
        sys.path.insert(0, str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom = Rom.read(source_rom())
    native_sources = ("src/gameplay.S", "src/direction.S", "src/state_access.h", "tests/gameplay_fixture.S")
    if args.banked:
        native_sources += ("src/state_cache.S", "src/storage_spi.S", "src/storage_config.h")
    source_hashes = {path: sha256((ROOT / path).read_bytes()).hexdigest() for path in native_sources}
    memory = [0] * 0x8000 + list(rom.prg)
    cpu = MPU(memory=memory)

    def reference(kind, before):
        memory[:2048] = before
        cpu.pc, cpu.sp, cpu.p, cpu.x, cpu.y, cpu.a = ROUTINES[kind], 0xfd, 0x20, 0xa5, 0x5a, 0xc3
        memory[0x1fe:0x200] = [255, 0x6f]
        hud_calls = 0
        for _ in range(2000):
            if cpu.pc == 0x8407:
                # This oracle covers countdown state, not PPU/HUD services.
                # Observe the request and return at the original call boundary.
                hud_calls += 1
                cpu.pc = (cpu.stPopWord() + 1) & 65535
            else:
                cpu.step()
            if cpu.pc == 0x7000:
                return bytes(memory[:2048]), hud_calls
        raise AssertionError(("Source helper failed to return", kind, hex(cpu.pc)))

    all_cases = cases()
    captures = {}
    if args.captures:
        raw = Path(args.captures).read_bytes()
        metadata = json.loads(Path(args.captures).with_name("report.json").read_text())
        assert metadata["rom_sha256"] == rom.digest, "Captured helper ROM identity"
        assert metadata["helper_capture_sha256"] == sha256(raw).hexdigest(), "Captured helper identity"
        assert raw[:8] == b"SPYREF01" and (len(raw)-8) % 4105 == 0, "Reference helper format"
        for offset in range(8, len(raw), 4105):
            kind, frame, cycle = struct.unpack_from("<BII", raw, offset)
            assert kind in (0, 1, 4, 5, 6), "Unsupported captured helper"
            before = raw[offset+9:offset+2057]
            after = raw[offset+2057:offset+4105]
            captures[len(all_cases)] = (before, after, frame, cycle)
            all_cases.append((kind, 0, {}))
    encoded, expected = [], []
    exact_total = 0
    for index, (kind, seed, patches) in enumerate(all_cases):
        before = captures[index][0] if index in captures else bytes((i * 37 + seed) & 255 for i in range(2048))
        mutable = bytearray(before)
        for address, value in patches.items():
            mutable[address] = value
        after, returned = reference(kind, mutable)
        if index in captures:
            captured = captures[index][1]
            assert after[:0x1e0]+after[0x200:] == captured[:0x1e0]+captured[0x200:], (
                "Isolated source execution differs from FCEUX routine capture", index,
                captures[index][2:], [(hex(a), after[a], captured[a]) for a in range(2048)
                                     if not 0x1e0 <= a < 0x200 and after[a] != captured[a]][:20])
        crc = binascii.crc_hqx(after[:0x1e0] + after[0x200:], 0xffff)
        changes = [(a, b) for a, b in enumerate(after) if not 0x1e0 <= a < 0x200 and b != mutable[a]]
        record = bytearray((kind | (128 if index in captures else 0), seed, len(patches)))
        if index in captures:
            record.extend(before)
        for address, value in patches.items():
            record.extend(struct.pack("<HB", address, value))
        record.extend(struct.pack("<HBH", crc, returned, len(changes)))
        for address, value in changes:
            record.extend(struct.pack("<HB", address, value))
        encoded.append(record)
        expected.append(after)
        exact_total += len(changes)

    directory = ROOT / "data/tests"
    default = ROOT / "default"
    prefix = args.avr_prefix
    target = "gameplay-banked" if args.banked else "gameplay"
    count, batches = 0, 0
    cache_cycles = {}
    while count < len(encoded):
        end = count
        size = 2
        while end < len(encoded) and size + len(encoded[end]) < 40000 and end - count < 400:
            size += len(encoded[end])
            end += 1
        vectors = struct.pack("<H", end - count) + b"".join(encoded[count:end])
        write_if_changed(directory / "gameplay-vectors.bin", vectors)
        elf = directory / f"{target}.elf"
        extras = (["-DSPY_BANKED_STATE=1", "-DSPY_SD_CONTEXT=spy_sd_context", "-DSPY_SD_BUFFER=spy_sd_buffer",
                   "../src/state_cache.S", "../src/storage_spi.S", str(Path(args.kernel).resolve() / "spiram.s")]
                  if args.banked else [])
        subprocess.run([prefix + "gcc", "-mmcu=atmega644", "-Os", "-g", "-ffunction-sections",
                        "-Wl,--gc-sections,--undefined=__do_clear_bss", "-x", "assembler-with-cpp", "../src/direction.S",
                        "../src/gameplay.S", "../tests/gameplay_fixture.S", *extras, "-o", str(elf)], cwd=default, check=True)
        subprocess.run([prefix + "objcopy", "-O", "ihex", str(elf), str(elf.with_suffix(".hex"))], check=True)
        subprocess.run([str(Path(args.packrom).resolve()), str(elf.with_suffix(".hex")),
                        str(elf.with_suffix(".uze")), "../gameinfo.properties"], cwd=default, check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
            [prefix + "nm", "-n", str(elf)], text=True).splitlines() if len(p := line.split()) == 3}
        with Emulator(args.emulator, elf.with_suffix(".uze"), directory / f"{target}-emulator") as emu:
            if args.banked:
                from check_fat import write_memory
                emu.command(f"RUN_TO {symbols['main']//2}")
                emu.wait()
                emu.command("SD_RESET")
                emu.command(f"RUN_TO {symbols['oracle_state_ready']//2}")
                emu.wait()
                guard = bytes((i*29+53) & 255 for i in range(0x1000-0x200))
                write_memory(emu, "SRAM", 0x200, guard)
                if count == 0:
                    for routine in ("spy_state_load", "spy_state_commit"):
                        emu.command(f"RUN_TO {symbols[routine]//2}")
                        emu.wait()
                        before = emu.command("READ_REGS")
                        emu.command("STEP_OUT")
                        emu.wait()
                        after = emu.command("READ_REGS")
                        cache_cycles[routine] = after["cycle"]-before["cycle"]
                        for register in (*range(2, 18), 28, 29):
                            assert before["regs"][register] == after["regs"][register], (routine, "ABI", register)
                        assert after["regs"][1] == 0, (routine, "r1 not zero")
            emu.command(f"RUN_TO {symbols['oracle_done'] // 2}")
            emu.wait()
            status = emu.memory("SRAM", symbols["oracle_status"] & 4095, 1)
            if status != b"\x01":
                remaining = int.from_bytes(emu.memory("SRAM", symbols["oracle_remaining"] & 4095, 2), "little")
                index = end - remaining
                actual = (emu.memory("SPIRAM", 0x10000, 2048) if args.banked else
                          emu.memory("SRAM", symbols["oracle_state"] & 4095, 2048))
                diffs = [(hex(a), actual[a], expected[index][a]) for a in range(2048)
                         if not 0x1e0 <= a < 0x200 and actual[a] != expected[index][a]]
                raise AssertionError(("Native/source mismatch", index, all_cases[index], diffs[:20],
                                      "reason", emu.memory("SRAM", symbols["oracle_reason"] & 4095, 1)))
            if args.banked:
                actual = emu.memory("SRAM", 0x200, len(guard))
                ranges = [(symbols["spy_oam"], 256), (symbols["spy_line_admission"], 160)]
                for i, (before, after) in enumerate(zip(guard, actual), 0x200):
                    assert before == after or any(start <= i < start+size for start, size in ranges), (
                        "Native state corrupted renderer storage", hex(i), before, after)
        print(f"PASS: native gameplay cases {count}..{end-1}", flush=True)
        count, batches = end, batches + 1
    report = {"passed": True, "rom_sha256": rom.digest, "cases": count,
              "routines": {f"{address:04X}": sum(case[0] == i for case in all_cases) for i, address in enumerate(ROUTINES)},
              "exact_changed_byte_comparisons": exact_total, "state_crc_guard_bytes_per_case": 2016,
              "excluded_source_ram": "$01E0..$01FF (source call-stack scratch; lower PPU buffers remain guarded)",
              "excluded_service": "$8407 PPU/HUD service observed at call boundary, not executed",
              "batches": batches, "native_implementation": "src/gameplay.S + src/direction.S"}
    report["spi_backed_working_set"] = args.banked
    if args.banked:
        report["hot_state_bytes"] = 416
        report["canonical_spi_state_address"] = 0x10000
        report["renderer_sram_outside_working_set_preserved"] = True
        report["cache_transfer_cycles"] = cache_cycles
        report["cache_call_saved_registers_verified"] = True
        report["kernel_spiram_sha256"] = sha256((Path(args.kernel) / "spiram.s").read_bytes()).hexdigest()
    report["captured_original_calls_checked"] = len(captures)
    assert source_hashes == {path: sha256((ROOT / path).read_bytes()).hexdigest() for path in native_sources}, "Native source changed during oracle execution"
    report["native_source_sha256"] = source_hashes
    report["reference_scope"] = "original execution without NMI interleaving; source call stack excluded"
    write_if_changed(directory / f"{target}-report.json", json.dumps(report, indent=2) + "\n")
    if args.captures:
        write_if_changed(directory / f"{target}-capture-report.json", json.dumps(report, indent=2) + "\n")
    print(f"PASS: {count} original-6502/native-AVR gameplay cases, {exact_total} exact state mutation bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--emulator", required=True)
    parser.add_argument("--packrom", required=True)
    parser.add_argument("--py65-path")
    parser.add_argument("--avr-prefix", default="avr-")
    parser.add_argument("--captures", help="Original FCEUX helpers.bin; append captured-state cases")
    parser.add_argument("--banked", action="store_true", help="Execute with the 416-byte SPI-backed working set")
    parser.add_argument("--kernel", default=ROOT / "../../../uzebox-master/kernel")
    main(parser.parse_args())
