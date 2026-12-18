#!/usr/bin/env python3
"""Execute original 6502 and translated AVR direction helpers against each other.

py65 is a desktop reference dependency only. --py65-path accepts an existing
installation; it is never linked into the on-device port.
"""
import argparse
import json
import subprocess
import sys
from pathlib import Path
from emulator import Emulator
from rom import ROOT, Rom, source_rom, write_if_changed


def main(args):
    if args.py65_path:
        sys.path.insert(0, str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom = Rom.read(source_rom())
    memory = [0] * 0x8000 + list(rom.prg)
    cpu = MPU(memory=memory)

    def original(address):
        # RTS returns to a sentinel outside ROM; run actual original bytes.
        cpu.pc, cpu.sp, cpu.p = address, 0xfd, 0x20
        memory[0x1fe:0x200] = [0xff, 0x6f]
        for _ in range(30):
            cpu.step()
            if cpu.pc == 0x7000:
                return
        raise AssertionError("6502 helper did not return")

    vectors = bytearray()
    for value in range(256):
        memory[0x1b] = value
        original(0x8990)
        vectors.extend((0, value, 0, 0, memory[0x1c], 0))
    for direction in range(4):
        for value in range(256):
            cpu.x = 0
            memory[0x1e:0x20] = [value, 255 - value]
            memory[0x1c] = direction
            original(0x899b)
            vectors.extend((1, value, 255 - value, direction, memory[0x1e], memory[0x1f]))
    directory = ROOT / "data/tests"
    write_if_changed(directory / "direction-vectors.bin", vectors)
    prefix = args.avr_prefix
    default = ROOT / "default"
    elf = directory / "direction.elf"
    subprocess.run([prefix + "gcc", "-mmcu=atmega644", "-Os", "-g", "-ffunction-sections",
                    "-Wl,--gc-sections,--undefined=__do_clear_bss", "-x", "assembler-with-cpp", "../src/direction.S",
                    "../tests/direction_fixture.S", "-o", str(elf)], cwd=default, check=True)
    subprocess.run([prefix + "objcopy", "-O", "ihex", str(elf), str(directory / "direction.hex")], check=True)
    subprocess.run([str(Path(args.packrom).resolve()), str(directory / "direction.hex"),
                    str(directory / "direction.uze"), "../gameinfo.properties"], cwd=default, check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
        [prefix + "nm", "-n", str(elf)], text=True).splitlines() if len(p := line.split()) == 3}
    with Emulator(args.emulator, directory / "direction.uze", directory / "emulator") as emu:
        emu.command(f"RUN_TO {symbols['oracle_done'] // 2}")
        emu.wait()
        status = emu.memory("SRAM", symbols["oracle_status"] & 4095, 1)
        assert status == b"\x01", ("AVR/6502 helper mismatch", status,
                                   emu.memory("SRAM", symbols["oracle_remaining"] & 4095, 2))
    report = {"passed": True, "rom_sha256": rom.digest,
              "original_6502_execution": True, "native_avr_execution": True,
              "lookup_input_cases": 256, "coordinate_step_cases": 1024,
              "scope": "value/coordinate effects; original CPU flags/registers are not part of this helper ABI"}
    write_if_changed(directory / "direction-report.json", json.dumps(report, indent=2) + "\n")
    print("PASS: 1280 original-6502 versus native-AVR direction helper cases")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--emulator", required=True)
    parser.add_argument("--packrom", required=True)
    parser.add_argument("--py65-path")
    parser.add_argument("--avr-prefix", default="avr-")
    main(parser.parse_args())
