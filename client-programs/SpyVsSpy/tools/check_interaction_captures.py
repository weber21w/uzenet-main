#!/usr/bin/env python3
"""Replay non-NMI original gameplay calls through independent 6502 and AVR.

The capture is generated reference evidence, not user-provided input footage
or a runtime asset. This validates observed routine states, not full gameplay.
"""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys

from check_interactions import FUNCTIONS
from source_call_oracle import reference, run
from rom import ROOT, Rom, source_rom, write_if_changed


def main(args):
    if args.py65_path: sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    directory=Path(args.captures).resolve()
    report=json.loads((directory/"report.json").read_text())
    binary=(directory/"interactions.bin").read_bytes()
    rom=Rom.read(source_rom())
    assert report["rom_sha256"]==rom.digest
    assert sha256(binary).hexdigest()==report["interaction_capture_sha256"]
    assert sha256((directory/"capture.lua").read_bytes()).hexdigest()==report["capture_script_sha256"]
    assert sha256((ROOT/"tools/reference_interactions.lua").read_bytes()).hexdigest()==report["interaction_hook_sha256"]
    assert binary[:8]==b"SPYINT01" and (len(binary)-8)%4110==0
    coverage=json.loads((ROOT/"data/analysis/coverage.json").read_text())
    assert coverage["rom_sha256"]==rom.digest
    returns={(row["to"],row["from"]+3) for row in coverage["edges"] if row["kind"]=="jsr"}
    kinds={row[0]:i for i,row in enumerate(FUNCTIONS)}
    counts=Counter()
    inputs=[]
    video=bytes(2084)
    for index,start in enumerate(range(8,len(binary),4110)):
        pc,actor,frame,cycles,target,actual_a=struct.unpack_from("<HBIIHB",binary,start)
        assert (pc,target) in returns,(hex(pc),hex(target))
        kind=kinds[pc]
        assert kind!=13, "Room drawing is not a pure captured call"
        before=binary[start+14:start+2062]
        actual_after=binary[start+2062:start+4110]
        assert before[12]==actual_after[12],"NMI-interleaved capture"
        cpus=[]
        def measured_mpu(**kwargs):
            cpu=MPU(**kwargs)
            cpus.append(cpu)
            return cpu
        after,after_video,waits,samples,value=reference(measured_mpu,rom,FUNCTIONS[kind],actor,before,video,bytes(3))
        assert after[:0x160]+after[0x200:]==actual_after[:0x160]+actual_after[0x200:],(
            index,hex(pc),"Captured source effects",[(hex(a),after[a],actual_after[a]) for a in range(2048)
                if not 0x160<=a<0x200 and after[a]!=actual_after[a]][:12])
        assert len(cpus)==1 and waits==samples==0 and after_video==video
        assert cpus[0].a==actual_a,(index,hex(pc),"Captured A return",cpus[0].a,actual_a)
        inputs.append((f"capture-{index}-{pc:04x}-frame-{frame}",kind,actor,before,video,bytes(3)))
        counts[f"{pc:04X}"]+=1
    assert len(inputs)==report["interaction_captures"] and inputs
    print(f"PASS: {len(inputs)} actual original calls match independent 6502 execution",flush=True)
    sources=("src/interactions.S","src/room_data.S","src/room_draw.S","src/graphics.S","src/palettes.S",
             "src/source_data.S","src/ppu_tick.S","src/state_cache.S","src/storage_spi.S","src/storage_fat.S",
             "src/storage_load.S","src/direction.S","tests/source_call_fixture.S")
    run(args,"interaction-captures",sources,FUNCTIONS,inputs,
        ("tools/check_interactions.py","tools/check_interaction_captures.py","tools/interaction_vectors.py",
         "tools/room_assets.py","tools/reference_interactions.lua"))
    path=ROOT/"data/tests/interaction-captures"/("quick-report.json" if args.limit or args.match else "report.json")
    native=json.loads(path.read_text())
    native["original_captured_calls_checked"]=len(inputs)
    native["captured_call_counts"]=dict(sorted(counts.items()))
    native["capture_sha256"]=sha256(binary).hexdigest()
    native["capture_report_sha256"]=sha256((directory/"report.json").read_bytes()).hexdigest()
    native["source_scope"]=__doc__
    write_if_changed(path,json.dumps(native,indent=2)+"\n")


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--emulator",required=True)
    p.add_argument("--packrom",required=True)
    p.add_argument("--kernel",required=True)
    p.add_argument("--py65-path")
    p.add_argument("--avr-prefix",default="avr-")
    p.add_argument("--captures",default=str(ROOT/"data/reference-interactions"))
    p.add_argument("--limit",type=int)
    p.add_argument("--match")
    main(p.parse_args())
