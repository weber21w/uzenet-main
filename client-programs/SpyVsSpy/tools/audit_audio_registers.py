#!/usr/bin/env python3
"""Inventory actual original-ROM APU requests for output-stage integration.

Uses the existing original-6502/audio-counter references, including both music
tracks, fifteen effects, direct commands and captured PPU inputs. This is an
observed register corpus, not a proof that every reachable audio state appears.
"""
import argparse
from collections import Counter,defaultdict
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
from apu_live import Primary
from check_audio_bus import scenarios as audio_scenarios
from check_nmi import scenarios as nmi_scenarios
from rom import ROOT,Rom,source_rom,write_if_changed


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom=Rom.read(source_rom());reference=ROOT/'data/tests/nmi/reference-live'
    values=defaultdict(Counter);pcs=defaultdict(Counter);timers=defaultdict(set);control=Counter();families=Counter();stream=sha256()
    with Primary(reference) as primary:
        for family,generator in (('full-nmi',nmi_scenarios),('audio-and-direct',audio_scenarios)):
            for index,row in enumerate(generator(MPU,rom,primary)):
                families[family]+=1
                # Each oracle row carries its complete preceding counter state;
                # independent/reset scenarios must not inherit prior-row timers.
                regs=bytearray(row['device'][8:28] if family=='full-nmi' else row['bus_before'][:20])
                feed=row['feed'];assert len(feed)//8==len(row['source_io_pcs'])
                for n,(time,kind,address,value) in enumerate(struct.iter_unpack('<IBHB',feed)):
                    if kind!=1 or not 0x4000<=address<=0x4017:continue
                    values[address][value]+=1;pcs[address][row['source_io_pcs'][n]]+=1
                    stream.update(struct.pack('<IBHB',time,kind,address,value))
                    if address<0x4014:
                        regs[address-0x4000]=value
                        if address in (0x4002,0x4003,0x4006,0x4007,0x400a,0x400b):
                            channel=(address-0x4000)//4;offset=channel*4
                            timers[channel].add(regs[offset+2]|(regs[offset+3]&7)<<8)
                if index%1000==0:print(f'Observed {family} calls: {index+1}',flush=True)
    hist={f'${address:04X}':{f'${value:02X}':count for value,count in sorted(histogram.items())} for address,histogram in sorted(values.items())}
    envelopes={f'${address:04X}':[v for v in sorted(values[address]) if not v&0x10] for address in (0x4000,0x4004,0x400c)}
    sweeps={f'${address:04X}':[v for v in sorted(values[address]) if v&0x80] for address in (0x4001,0x4005)}
    noise=sorted({v&15 for v in values[0x400e]});periods=(4,8,16,32,64,96,128,160,202,254,380,508,762,1016,2034,4068)
    paths=('tools/audit_audio_registers.py','tools/check_nmi.py','tools/check_audio_bus.py','tools/apu_live.py','src/audio_tick.S','src/direct_audio.S','src/ending.S')
    report=dict(scope=__doc__,rom_sha256=rom.digest,reference_executable_sha256=sha256(reference.read_bytes()).hexdigest(),
        sources={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths},calls=dict(families),
        writes=sum(sum(v.values()) for v in values.values()),register_values=hist,
        source_write_pcs={f'${address:04X}':{f'${pc:04X}':n for pc,n in sorted(counts.items())} for address,counts in sorted(pcs.items())},
        pulse_triangle_timer_values={str(ch):sorted(v) for ch,v in timers.items()},
        envelope_mode_control_values=envelopes,enabled_sweep_control_values=sweeps,
        noise_period_indices=noise,noise_mode_bits=sorted({v&0x80 for v in values[0x400e]}),
        noise_rates_hz={str(i):1789773/periods[i] for i in noise},
        noise_periods_faster_than_15734_hz=[i for i in noise if 1789773/periods[i]>15734],
        dmc_enable_observed=any(v&16 for v in values[0x4015]),write_stream_sha256=stream.hexdigest(),
        integration_note='Retain native counter/source semantics. Upstream sample output is a reuse base; do not import its clamped noise rates, frame-count gates or control-nibble amplitude shortcuts as final hardware semantics.')
    write_if_changed(ROOT/'data/analysis/audio-register-corpus.json',json.dumps(report,indent=2)+'\n')
    print('Observed original APU writes:',report['writes'],'calls:',dict(families),'noise indices:',noise,'envelope controls:',envelopes,'sweep controls:',sweeps,flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--py65-path');main(p.parse_args())
