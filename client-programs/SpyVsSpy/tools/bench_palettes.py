#!/usr/bin/env python3
"""Measure verified native palette calls, with explicit video-only callbacks.

This is a cold/CLI execution cost, not a realtime scheduler/hardware result.
Build and verify `palette-oracle` first; its exact fixture ELF is measured.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys

from check_fat import write_memory
from check_graphics import reference
from emulator import Emulator
from palette_vectors import cases
from rom import ROOT, Rom, source_rom, write_if_changed

PUBLIC = ("spy_palette_select_c539", "spy_palette_bg_c56e", "spy_palette_sprites_c57e", "spy_palette_submit_c58e",
          "spy_palette_clamp_fe9e", "spy_palette_darken_fe6e", "spy_palette_save_fef8", "spy_palette_brighten_ff19",
          "spy_palette_restore_ff3c", "spy_palette_fade_out_fe44", "spy_palette_fade_in_febe", "spy_palette_clear_8f87",
          "spy_scene_clear_8542")


def main(args):
    if args.py65_path: sys.path.insert(0, str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    directory = ROOT / "data/tests/palettes"
    baseline = json.loads((directory / "report.json").read_text())
    assert baseline["passed"] and baseline["cases"] == len(cases(Rom.read(source_rom())))
    for path, digest in baseline["sources"].items():
        assert sha256((ROOT / path).read_bytes()).hexdigest() == digest, ("Stale palette oracle", path)
    elf = directory / "palettes.elf"
    symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
        [args.avr_prefix+"nm", "-n", str(elf)], text=True).splitlines() if len(p := line.split()) == 3}
    rom = Rom.read(source_rom())
    results = []
    with Emulator(args.emulator, elf.with_suffix(".uze"), directory / "benchmark") as emu:
        emu.command(f"RUN_TO {symbols['main']//2}")
        emu.wait()
        emu.command("SD_RESET")
        emu.command(f"RUN_TO {symbols['gfx_ready']//2}")
        emu.wait()
        for index, (name, kind, selector, before, video, pads) in enumerate(cases(rom)[:13]):
            original_cpus = []
            def measured_mpu(**kwargs):
                cpu = MPU(**kwargs)
                original_cpus.append(cpu)
                return cpu
            after, expected_video, waits, samples, delays = reference(measured_mpu, rom, kind, selector, before, video, pads)
            if index:
                emu.command(f"RUN_TO {symbols['gfx_run']//2}")
                emu.wait()
            write_memory(emu, "SPIRAM", 0x10000, before)
            write_memory(emu, "SPIRAM", 0x15000, video)
            write_memory(emu, "SRAM", symbols["gfx_kind"] & 65535, bytes([kind, selector, 0, *pads]))
            function = PUBLIC[kind-19]
            emu.command(f"RUN_TO {symbols[function]//2}")
            emu.wait()
            begin = emu.command("READ_REGS")
            emu.command("STEP_OUT")
            emu.wait()
            end = emu.command("READ_REGS")
            cycles = end["cycle"]-begin["cycle"]
            emu.command(f"RUN_TO {symbols['gfx_done']//2}")
            emu.wait()
            assert emu.memory("SRAM", symbols["gfx_status"] & 65535, 1) == b"\0"
            actual = emu.memory("SPIRAM", 0x10000, 2048)
            assert actual[:0x160]+actual[0x200:] == after[:0x160]+after[0x200:], name
            assert emu.memory("SPIRAM", 0x15000, 2084) == expected_video, name
            result = {"function": function, "fixture": name, "native_avr_cycles": cycles,
                      "original_body_cycles": original_cpus[0].processorCycles,
                      "original_injected_video_cycles": sum(cpu.processorCycles for cpu in original_cpus[1:]),
                      "busy_loop_source_cycles": delays[2], "video_callbacks": waits, "pad_samples": samples}
            results.append(result)
            print(f"{function}: {cycles} AVR cycles; {waits} video callbacks", flush=True)
    report = {"passed": True, "rom_sha256": rom.digest,
              "fixture_elf_sha256": sha256(elf.read_bytes()).hexdigest(),
              "oracle_report_sha256": sha256((directory / "report.json").read_bytes()).hexdigest(),
              "scope": "CLI native helper body including controlled video-only callbacks and their working-set commits; source body/video instruction cycles measured separately; enclosing work, raster, full NMI/audio and original interrupt phase excluded",
              "results": results}
    write_if_changed(directory / "benchmark.json", json.dumps(report, indent=2)+"\n")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--emulator", required=True)
    p.add_argument("--py65-path")
    p.add_argument("--avr-prefix", default="avr-")
    main(p.parse_args())
