#!/usr/bin/env python3
"""Verify extracted metasprites/draw commands against original 6502 graphics.

This is a host asset-format oracle, not proof of native sprite composition.
It executes the original $8A19 -> $8F37/$916A path, including its real OAM
capacity/wrap behavior. Controller reads return no buttons; no NMI is injected.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import sys
from emulator import Emulator
from rom import ROOT, Rom, source_rom, write_if_changed


def main(args):
    if args.py65_path:
        sys.path.insert(0, str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom = Rom.read(source_rom())
    catalog = (ROOT / "data/metasprites/catalog.bin").read_bytes()
    commands = (ROOT / "data/metasprites/commands.bin").read_bytes()
    assert struct.unpack_from("<8sHHI", catalog) == (b"SPYMETA\0", 1, 124, 264)
    assert len(commands) == 216*2
    memory = [0]*32768+list(rom.prg)
    cpu = MPU(memory=memory)
    initial = bytes((i*37+11) & 255 for i in range(2048))
    cases = 0
    vectors = []
    for command in range(216):
        selected = [index for index in commands[command*2:command*2+2] if index != 255]
        assert selected and all(index < 124 for index in selected)
        for x, y in ((0, 0), (1, 255), (127, 128), (128, 127), (255, 1), (255, 255)):
            for count in (0, 40, 60, 63, 64, 255):
                memory[:2048] = initial
                memory[0x67], memory[0x68], memory[0x69], memory[0x7b] = x, y, command, count
                memory[0x1fe:0x200] = [255, 0x6f]
                cpu.pc, cpu.sp, cpu.p, cpu.a, cpu.x, cpu.y = 0x8a19, 0xfd, 0x20, 0xc3, 0xa5, 0x5a
                for _ in range(10000):
                    cpu.step()
                    if cpu.pc == 0x7000:
                        break
                else:
                    raise AssertionError(("Original graphics path did not return", command, count, hex(cpu.pc)))
                expected = bytearray(initial[0x300:0x400])
                emitted = count
                for index in selected:
                    offset = struct.unpack_from("<H", catalog, 16+index*2)[0]
                    while emitted != 64 and catalog[offset] != 128:
                        dx, dy, attribute, tile = catalog[offset:offset+4]
                        destination = (emitted*4) & 255
                        expected[destination:destination+4] = bytes([(y+dy-1) & 255, tile, attribute, (x+dx) & 255])
                        emitted = (emitted+1) & 255
                        offset += 4
                assert memory[0x7b] == emitted and bytes(memory[0x300:0x400]) == expected, (
                    "Asset/source OAM mismatch", command, x, y, count,
                    [(i, memory[0x300+i], expected[i]) for i in range(256) if memory[0x300+i] != expected[i]][:10])
                cases += 1
                if args.emulator:
                    vectors.append(bytes([command, x, y, count, emitted])+bytes(memory[0x300:0x400]))
    report = {"passed": True, "rom_sha256": rom.digest, "catalog_sha256": sha256(catalog).hexdigest(),
              "commands_sha256": sha256(commands).hexdigest(), "cases": cases, "draw_commands": 216,
              "metasprite_records": 124, "oam_bytes_compared": cases*256,
              "source_path": "$8A19 -> $8F37/$916A, including actual $80A6 controller loop",
              "scope": "host ROM asset decoder versus original 6502; native execution reported separately when requested"}
    write_if_changed(ROOT / "data/metasprites/report.json", json.dumps(report, indent=2)+"\n")
    print(f"PASS: {cases} original 6502 draw cases, 216 commands, 124 metasprites, {cases*256} OAM bytes")
    if args.emulator:
        check_native(args, vectors, report)


def check_native(args, vectors, report):
    directory = ROOT / "data/tests"
    prefix = args.avr_prefix
    native_sources = ("src/oam.S", "tests/oam_fixture.S")
    hashes = {path: sha256((ROOT / path).read_bytes()).hexdigest() for path in native_sources}
    for start in range(0, len(vectors), 150):
        batch = vectors[start:start+150]
        write_if_changed(directory / "oam-vectors.bin", struct.pack("<H", len(batch))+b"".join(batch))
        elf = directory / "oam.elf"
        subprocess.run([prefix+"gcc", "-mmcu=atmega644", "-Os", "-g", "-ffunction-sections", "-fdata-sections",
                        "-Wl,--gc-sections,--undefined=__do_clear_bss", "-x", "assembler-with-cpp", "../src/oam.S",
                        "../tests/oam_fixture.S", "-o", str(elf)], cwd=ROOT / "default", check=True)
        subprocess.run([prefix+"objcopy", "-O", "ihex", str(elf), str(directory / "oam.hex")], check=True)
        subprocess.run([str(Path(args.packrom).resolve()), str(directory / "oam.hex"), str(directory / "oam.uze"),
                        "../gameinfo.properties"], cwd=ROOT / "default", check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
            [prefix+"nm", "-n", str(elf)], text=True).splitlines() if len(p := line.split()) == 3}
        with Emulator(args.emulator, directory / "oam.uze", directory / "oam-emulator") as emu:
            emu.command(f"RUN_TO {symbols['oracle_done']//2}")
            emu.wait()
            status = emu.memory("SRAM", symbols["oracle_status"] & 65535, 1)
            if status != b"\x01":
                remaining = int.from_bytes(emu.memory("SRAM", symbols["oracle_remaining"] & 65535, 2), "little")
                index = start+len(batch)-remaining
                actual = emu.memory("SRAM", symbols["spy_oam"] & 65535, 256)
                raise AssertionError(("Native OAM mismatch", index, list(vectors[index][:5]),
                    [(i, actual[i], vectors[index][5+i]) for i in range(256) if actual[i] != vectors[index][5+i]][:12]))
        print(f"PASS: native OAM cases {start}..{start+len(batch)-1}", flush=True)
    assert hashes == {path: sha256((ROOT / path).read_bytes()).hexdigest() for path in native_sources}
    report = dict(report, native_avr_execution=True, native_source_sha256=hashes,
                  scope="native OAM/count emission and host asset decoder versus original 6502; controller refresh/source timing handled separately")
    write_if_changed(ROOT / "data/metasprites/native-report.json", json.dumps(report, indent=2)+"\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--py65-path")
    parser.add_argument("--emulator")
    parser.add_argument("--packrom", default=ROOT / "../../../uzebox-master/bin/packrom")
    parser.add_argument("--avr-prefix", default="avr-")
    main(parser.parse_args())
