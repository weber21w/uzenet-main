#!/usr/bin/env python3
"""Check extracted interaction coordinates against the original 6502 consumer.

This is a source-asset oracle. It does not claim a native collision routine or
complete gameplay. All expected membership comes from independently decoded
ROM records; actual effects execute original $96F6..$9759.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys

from room_assets import extract_room_data
from rom import ROOT, Rom, source_rom, write_if_changed


def main(args):
    if args.py65_path: sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom = Rom.read(source_rom())
    files, summary = extract_room_data(rom)
    metadata = json.loads(files["rooms/metadata.json"])
    for name, value in files.items(): assert (ROOT / "data" / name).read_bytes() == value, name
    records = {r["source"]:{tuple(p) for p in r["cells"]} for r in metadata["interaction_probes"]}
    memory = list(bytes(0x8000)+rom.prg)
    cpu = MPU(memory=memory)
    count = matches = 0
    for record in range(15):
        pointer = int.from_bytes(rom.prg[0x1791+record*2:0x1793+record*2],"little")
        for actor in (0,32):
            for y in range(32):
                for x in range(32):
                    memory[:512] = [0]*512
                    memory[0x1fe:0x200] = [255,0x6f]
                    memory[0x8c],memory[0x8d],memory[0x8e] = x,y,record
                    memory[0x32+actor],memory[0x33+actor] = 0xa5,0x5a
                    memory[0x1f+actor],memory[0x21+actor] = 0x98,0x76
                    # Exercise both conditional player-Y correction branches.
                    memory[0x37+actor] = (x+y+record) & 1
                    cpu.pc,cpu.a,cpu.x,cpu.y,cpu.p,cpu.sp = 0x96f6,0x53,actor,0xa5,0x20,0xfd
                    for _ in range(2000):
                        cpu.step()
                        if cpu.pc == 0x7000: break
                    else: raise AssertionError(("Probe did not return",record,x,y))
                    hit = (x,y) in records[pointer]
                    assert cpu.a == (255 if hit else 128), (record,x,y,cpu.a)
                    assert bool(cpu.p & 2) == (not hit), ("Caller branch flags",record,x,y)
                    if hit:
                        assert memory[0x32+actor] == (1 << record if record < 8 else 0)
                        assert memory[0x33+actor] == (1 << (record-8) if record >= 8 else 0)
                    else:
                        assert memory[0x32+actor:0x34+actor] == [0xa5,0x5a]
                    snapped = hit and record in (0,8) and memory[0x37+actor] == 0
                    assert memory[0x1f+actor] == (0x4e if record == 0 else 0x46) if snapped else memory[0x1f+actor] == 0x98
                    assert memory[0x21+actor] == (0x4e if record == 0 else 0x46) if snapped else memory[0x21+actor] == 0x76
                    count += 1
                    matches += hit
        print(f"PASS: original room interaction record {record+1}/15",flush=True)
    report = {"passed":True,"rom_sha256":rom.digest,"scope":__doc__,"cases":count,"matching_cells":matches,
              "metadata_sha256":sha256(files["rooms/metadata.json"]).hexdigest(),
              "checker_sha256":sha256(Path(__file__).read_bytes()).hexdigest(),"summary":summary}
    write_if_changed(ROOT / "data/rooms/source-oracle.json",json.dumps(report,indent=2)+"\n")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--py65-path")
    main(p.parse_args())
