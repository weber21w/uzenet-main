#!/usr/bin/env python3
"""Check resident SD loading and full SPI cache readback on CUzeBox peripherals."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import zlib

from check_fat import build, write_memory
from emulator import Emulator
from rom import ROOT, write_if_changed


def main(args):
    sources = ("src/storage_spi.S", "src/storage_fat.S", "src/storage_load.S", "tests/storage_fixture.S")
    elf, symbols = build(args, "storage", (*sources[:3], str(Path(args.kernel).resolve() / "spiram.s"), sources[-1]))
    s = lambda name: symbols[name] & 65535
    payload = (ROOT / "data/SpyVsSpy.dat").read_bytes()
    results = []
    for preset, corruption, fault in [(p, None, None) for p in ("FAST", "NORMAL", "SLOW")] + [
            ("FAST", "ram", None), ("FAST", "payload", None), ("FAST", "header", None),
            ("FAST", None, "reject"), ("FAST", None, "response-timeout"), ("FAST", None, "token-timeout")]:
        name = corruption or fault or preset.lower()
        with Emulator(args.emulator, elf.with_suffix(".uze"), elf.parent / name) as emu:
            emu.command(f"RUN_TO {symbols['main']//2}")
            emu.wait()
            # The emulator installs the UZE through its normal bootloader first.
            # Baseline AFTER main, then reset the card to an uninitialized state.
            # All later flash bytes must stay identical, including boot space.
            flash = emu.memory("FLASH", 0, 65536)
            start_cycles = emu.command("READ_REGS")["cycle"]
            emu.command(f"SD_PRESET {preset}")
            emu.command("SD_RESET")
            if corruption in ("payload", "header"):
                path = emu.directory / "fixture.uze"
                data = bytearray(path.read_bytes())
                offset = 0xf200+12345 if corruption == "payload" else 405
                data[offset] ^= 0x40
                path.write_bytes(data)
            emu.command(f"RUN_TO {symbols['storage_ram_ready']//2}")
            emu.wait()
            assert emu.memory("SRAM", s("storage_stage"), 2) == b"\x02\x02", name
            poison = bytes(byte ^ 255 for byte in payload)
            write_memory(emu, "SPIRAM", 0, poison)
            # The sizing probe can touch addresses beyond the asset cache. Fill
            # those AFTER probing, then require the loader to preserve all of them.
            guard = bytes((i*29+53) & 255 for i in range(131072-len(payload)))
            write_memory(emu, "SPIRAM", len(payload), guard)
            if fault:
                kind, value = {"reject": ("REJECT", 4), "response-timeout": ("R1_DELAY", 32),
                               "token-timeout": ("TOKEN_DELAY", 300000)}[fault]
                emu.command(f"SD_FAULT SET 0 {kind} {value} ONCE CMD 17")
            if corruption == "ram":
                emu.command(f"RUN_TO {symbols['spy_storage_verify']//2}")
                emu.wait()
                assert emu.memory("SPIRAM", 0, len(payload)) == payload
                write_memory(emu, "SPIRAM", 12345, bytes([payload[12345] ^ 0x80]))
            emu.command(f"RUN_TO {symbols['storage_done']//2}")
            emu.wait()
            status, stage, ram_size = emu.memory("SRAM", s("storage_status"), 3)
            ctx = emu.memory("SRAM", s("spy_sd_context"), 96)
            actual = emu.memory("SPIRAM", 0, len(payload))
            if fault:
                assert (status, stage, ctx[75]) == (1, 255, 0), (name, status, stage, ctx.hex())
                assert actual == poison, (name, "cache changed before mount completed")
            elif corruption:
                expected = 7 if corruption == "header" else 8
                assert (status, stage, ctx[75]) == (expected, 255, 0), (name, status, stage, ctx.hex())
                if corruption != "header":
                    assert int.from_bytes(ctx[92:96], "little") == zlib.crc32(actual), name
                    assert actual != payload, name
                else:
                    assert actual == poison, (name, "cache changed before package validation")
            else:
                assert (status, stage, ram_size, ctx[75]) == (1, 5, 2, 1), (name, status, stage, ram_size, ctx.hex())
                assert actual == payload, (name, "SPI payload differs")
                assert int.from_bytes(ctx[92:96], "little") == zlib.crc32(payload), name
            assert emu.memory("SPIRAM", len(payload), len(guard)) == guard, (name, "out-of-range cache write")
            assert emu.memory("FLASH", 0, 65536) == flash, (name, "runtime changed flash")
            assert emu.command("READ_REGS")["regs"][1] == 0
            cycles = emu.command("READ_REGS")["cycle"]-start_cycles
            results.append({"name": name, "preset": preset, "status": status, "stage": stage,
                            "runtime_cycles": cycles, "cache_valid": ctx[75], "runtime_flash_unchanged": True,
                            "cache_poisoned_before_loading": True,
                            "cache_sha256": sha256(actual).hexdigest(), "guard_bytes_verified": len(guard)})
        print(f"PASS: resident storage {name}, status={status}, {cycles} cycles", flush=True)
    hashes = {p: sha256((ROOT / p).read_bytes()).hexdigest() for p in (*sources, "src/storage_config.h", "src/storage_fat.h", "data/storage.inc")}
    hashes["kernel/spiram.s"] = sha256((Path(args.kernel) / "spiram.s").read_bytes()).hexdigest()
    report = {"passed": True, "scope": "actual AVR SD/SPI code on emulated SDSCv2/FAT16 and 128 KiB SPI RAM; SDHC/physical hardware unverified",
              "payload_bytes": len(payload), "payload_sha256": sha256(payload).hexdigest(),
              "payload_crc32": f"{zlib.crc32(payload):08x}", "sources": hashes, "cases": results}
    write_if_changed(elf.parent / "report.json", json.dumps(report, indent=2)+"\n")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--emulator", required=True)
    p.add_argument("--packrom", required=True)
    p.add_argument("--kernel", required=True)
    p.add_argument("--avr-prefix", default="avr-")
    main(p.parse_args())
