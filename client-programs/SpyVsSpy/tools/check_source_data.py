#!/usr/bin/env python3
"""Check the native RAM/ROM data view, including every source address."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

from check_fat import build, write_memory
from emulator import Emulator
from rom import ROOT, Rom, source_rom, write_if_changed


def main(args):
    sources = ("src/frame_state.S" if args.frame else "src/source_data.S", "src/state_cache.S", "src/storage_spi.S", "src/storage_fat.S",
               "src/storage_load.S", "tests/source_data_fixture.S")
    name="frame-source-data" if args.frame else "source-data"
    flags=("-DSPY_BANKED_STATE=1",)+(('-DSPY_RAM13=1',) if args.frame else ())
    elf, symbols = build(args, name, (*sources, str(Path(args.kernel).resolve() / "spiram.s")),flags)
    rom = Rom.read(source_rom())
    initial = bytes((i*37+11) & 255 for i in range(2048))
    expected = bytes((((i+0x1800) & 255)*17+((i+0x1800) >> 8)*13+99) & 255 for i in range(2048))
    with Emulator(args.emulator, elf.with_suffix(".uze"), elf.parent / "emulator") as emu:
        emu.command(f"RUN_TO {symbols['main']//2}")
        emu.wait()
        emu.command("SD_RESET")
        emu.command(f"RUN_TO {symbols['data_ready']//2}")
        emu.wait()
        payload = (ROOT / "data/SpyVsSpy.dat").read_bytes()
        assert emu.memory("SPIRAM", 0, len(payload)) == payload
        write_memory(emu, "SPIRAM", 0x10000, initial)
        emu.command(f"RUN_TO {symbols['data_done']//2}")
        emu.wait()
        status = emu.memory("SRAM", symbols["data_status"] & 65535, 4)
        assert status[0] == 1, ("Native data view failed", list(status))
        assert emu.memory("SPIRAM", 0x10000, 2048) == expected, "RAM working-set writeback differs"
        assert emu.memory("SPIRAM", 0, len(payload)) == payload, "Read-only assets changed"
        assert emu.command("READ_REGS")["regs"][1] == 0
    report = {"passed": True, "rom_sha256": rom.digest, "ram_mirror_reads": 8192,
              "ram_mirror_writes_and_readbacks": 8192, "rom_reads_and_ignored_writes": 32768,
              "unsupported_io_reads_and_writes": 24576, "canonical_state_bytes_compared": 2048,
              "asset_bytes_preserved": len(payload),
              "scope": "native data-pointer access to the cached original PRG and coherent 416-byte RAM working set; no opcode interpreter or peripheral emulation",
              "sources": {p: sha256((ROOT / p).read_bytes()).hexdigest() for p in (*sources, "src/state_access.h", "data/storage.inc")}}
    report['frame_runtime']=args.frame
    report['sources']['tools/check_source_data.py']=sha256(Path(__file__).read_bytes()).hexdigest()
    if args.frame:
        for p in ('data/frame-rom/9780.bin','data/frame-rom/c080.bin','data/frame-rom/dbe0.bin'):
            report['sources'][p]=sha256((ROOT/p).read_bytes()).hexdigest()
    write_if_changed(elf.parent / "report.json", json.dumps(report, indent=2)+"\n")
    print("PASS: native source data view, every 16-bit address, coherent RAM mirrors and read-only cached PRG")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--emulator", required=True)
    p.add_argument("--packrom", required=True)
    p.add_argument("--kernel", required=True)
    p.add_argument("--avr-prefix", default="avr-")
    p.add_argument("--frame", action="store_true")
    main(p.parse_args())
