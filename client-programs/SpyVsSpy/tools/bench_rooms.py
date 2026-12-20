#!/usr/bin/env python3
"""Measure verified native room entry points with controlled video callbacks.

These are CLI helper costs, excluding raster/audio, complete NMI and original
interrupt phase. They are not a realtime game-field budget or hardware test.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys

from check_fat import write_memory
from check_rooms import FUNCTIONS, reference
from emulator import Emulator
from room_vectors import cases
from rom import ROOT, Rom, source_rom, write_if_changed


def main(args):
    if args.py65_path: sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    reports = {}
    for suite in ("room-data","room-render"):
        path = ROOT / "data/tests" / suite / "report.json"
        data = json.loads(path.read_text())
        assert data["passed"]
        for name,digest in data["sources"].items(): assert sha256((ROOT/name).read_bytes()).hexdigest() == digest,(suite,name)
        reports[suite] = sha256(path.read_bytes()).hexdigest()
    directory = ROOT / "data/tests/room-render"
    elf = directory / "room-render.elf"
    assert sha256(elf.read_bytes()).hexdigest() == json.loads((directory/"report.json").read_text())["fixture_elf_sha256"]
    symbols = {p[2]:int(p[0],16) for line in subprocess.check_output(
        [args.avr_prefix+"nm","-n",str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    rom = Rom.read(source_rom())
    results = []
    with Emulator(args.emulator,elf.with_suffix(".uze"),directory/"benchmark") as emu:
        emu.command(f"RUN_TO {symbols['main']//2}")
        emu.wait()
        emu.command("SD_RESET")
        emu.command(f"RUN_TO {symbols['room_ready']//2}")
        emu.wait()
        for index,(name,kind,before,video,pads) in enumerate(cases(rom)[:23]):
            cpus=[]
            def measured_mpu(**kwargs):
                cpu=MPU(**kwargs)
                cpus.append(cpu)
                return cpu
            after,expected_video,waits,samples,value=reference(measured_mpu,rom,kind,before,video,pads)
            if index:
                emu.command(f"RUN_TO {symbols['room_run']//2}")
                emu.wait()
            write_memory(emu,"SPIRAM",0x10000,before)
            write_memory(emu,"SPIRAM",0x15000,video)
            write_memory(emu,"SRAM",symbols['room_kind']&65535,bytes([kind,0,0,*pads]))
            function=FUNCTIONS[kind][1]
            emu.command(f"RUN_TO {symbols[function]//2}")
            emu.wait()
            begin=emu.command("READ_REGS")
            emu.command("STEP_OUT")
            emu.wait()
            end=emu.command("READ_REGS")
            emu.command(f"RUN_TO {symbols['room_done']//2}")
            emu.wait()
            assert emu.memory("SRAM",symbols['room_status']&65535,1)==b"\0"
            actual=emu.memory("SPIRAM",0x10000,2048)
            assert actual[:0x160]+actual[0x200:]==after[:0x160]+after[0x200:],name
            assert emu.memory("SPIRAM",0x15000,2084)==expected_video,name
            cycles=end["cycle"]-begin["cycle"]
            results.append({"function":function,"fixture":name,"native_avr_cycles":cycles,
                            "original_body_cycles":cpus[0].processorCycles,
                            "original_injected_video_cycles":sum(c.processorCycles for c in cpus[1:]),
                            "video_callbacks":waits,"pad_samples":samples})
            print(f"{function}: {cycles} AVR cycles, {waits} video callbacks",flush=True)
    report={"passed":True,"rom_sha256":rom.digest,"scope":__doc__,"oracle_report_sha256":reports,
            "fixture_elf_sha256":sha256(elf.read_bytes()).hexdigest(),
            "checker_sha256":sha256(Path(__file__).read_bytes()).hexdigest(),"results":results}
    write_if_changed(directory/"benchmark.json",json.dumps(report,indent=2)+"\n")


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--emulator",required=True)
    p.add_argument("--py65-path")
    p.add_argument("--avr-prefix",default="avr-")
    main(p.parse_args())
