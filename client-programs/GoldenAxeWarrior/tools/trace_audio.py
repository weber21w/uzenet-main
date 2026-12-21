"""Run Golden Axe Warrior's bank-6 sound driver offline and record PSG writes.

The CPU is a build-time extractor, never part of the AVR program. Calls are
isolated driver invocations, not evidence of complete in-game audio coverage.
"""
import argparse
import hashlib
import json
from pathlib import Path
import sys
from build import ROOT, BUILD

sys.path.insert(0,str(BUILD/"python"))
from z80 import Z80Machine

ROM_SHA256="164223b3c2e0e081f7908a6a6828b23f0e75934f215e98b1094958bb96ec51a4"

def trace(rom, command, frames):
    m=Z80Machine()
    m.set_memory_block(0,rom[:0x8000])
    m.set_memory_block(0x8000,rom[0x18000:0x1c000])
    m.set_breakpoint(0x4000)
    writes=[]
    def output(port,value):
        if (port&255)!=0x7f:
            raise RuntimeError(f"Unexpected sound driver port {port:04x}")
        writes.append(value)
    m.set_output_callback(output)
    def call(address):
        m.sp=0xd000
        m.memory[0xd000:0xd002]=b"\x00\x40"
        m.pc=address
        for _ in range(4):
            m.ticks_to_stop=60000
            m.run()
            if m.pc==0x4000: return
        raise RuntimeError(f"Driver did not return: command {command:02x}, PC {m.pc:04x}")
    call(0x83ef)
    initial=list(writes); writes.clear()
    # DE06..08 are prioritized request slots processed by 8097.
    m.memory[0xde08]=command
    records=[]
    for _ in range(frames):
        call(0x8000)
        if len(writes)>255: raise RuntimeError("Frame exceeds stream record size")
        records.append(list(writes));writes.clear()
    return initial, records

def summarize(initial,records):
    latch=0; period=[0]*3; volume=[15]*4
    audible=[set() for _ in range(3)]; noise=set(); noise_periods=set(); mode=0; maximum=0
    for record in [initial,*records]:
        maximum=max(maximum,len(record))
        for value in record:
            if value&128: latch=(value>>4)&7
            ch=latch>>1
            if latch&1: volume[ch]=value&15
            elif ch==3: mode=value&7; noise.add(mode)
            elif value&128: period[ch]=(period[ch]&0x3f0)|(value&15)
            else: period[ch]=(period[ch]&15)|((value&63)<<4)
        for ch in range(3):
            if volume[ch]<15: audible[ch].add(period[ch])
        if volume[3]<15: noise_periods.add(period[2] if (mode&3)==3 else 16<<(mode&3))
    return {"max_writes_per_frame":maximum,"noise_register_values":sorted(noise),
            "audible_tone_periods":[sorted(p) for p in audible],"audible_noise_periods":sorted(noise_periods),
            "writes":sum(map(len,records))}

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--frames",type=int,default=3600)
    parser.add_argument("--command",type=lambda s:int(s,0),action="append")
    args=parser.parse_args()
    if args.frames<1: parser.error("--frames must be positive")
    rom=(ROOT/"assets/Golden Axe Warrior (1991)(Sega).bin").read_bytes()
    if hashlib.sha256(rom).hexdigest()!=ROM_SHA256:
        raise SystemExit("Unsupported ROM revision; bank-6 driver addresses require revalidation")
    directory=ROOT/"assets/audio";directory.mkdir(parents=True,exist_ok=True)
    commands=args.command or [*range(0x81,0x8e),*range(0x90,0xad)]
    report={"rom_sha256":ROM_SHA256,"driver_bank":6,"entry":32768,
            "frames_per_command":args.frames,"coverage":"Isolated music/SFX commands; excludes overlapping effects, fade/control commands and gameplay timing", "commands":{}}
    for command in commands:
        if command not in [*range(0x81,0x8e),*range(0x90,0xad)]:
            parser.error("Only validated music 0x81..0x8d / SFX 0x90..0xac commands are supported")
        initial,records=trace(rom,command,args.frames)
        # Initial silence/setup writes are prepended to the first frame.
        records[0]=initial+records[0]
        assert all(len(r)<256 for r in records)
        payload=b"".join(bytes([len(r)])+bytes(r) for r in records)
        (directory/f"command_{command:02x}.psg").write_bytes(payload)
        report["commands"][f"{command:02x}"]=summarize([],records)
        print(f"{command:02x}: {len(payload)} bytes, {report['commands'][f'{command:02x}']['writes']} writes",flush=True)
    (directory/"usage.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")

if __name__=="__main__": main()
