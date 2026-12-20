#!/usr/bin/env python3
"""Profile one independently captured work pass on the verified resident backend.

Instruction counts/cycles are CPU evidence, not a source-clock/raster deadline.
The selected captured span excludes source NMI/video-tick/device interruptions.
"""
import argparse
from bisect import bisect_right
from collections import defaultdict
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
from check_fat import write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed


def main(args):
    directory=ROOT/'data/tests/resident-mainloop';report=json.loads((directory/'report.json').read_text());assert report['passed']
    for p,digest in report['sources'].items():assert sha256((ROOT/p).read_bytes()).hexdigest()==digest,p
    elf=directory/'resident-mainloop.elf';assert sha256(elf.read_bytes()).hexdigest()==report['fixture_elf_sha256']
    symbol_rows=[p for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3]
    symbols={p[2]:int(p[0],16) for p in symbol_rows}
    raw=(ROOT/'data/reference-mainloop/mainloop.bin').read_bytes();assert raw[:8]==b'SPYLOP01'
    base=8;frame,_,_,_,_,continuation,count=struct.unpack_from('<IIBBBBH',raw,base)
    before=raw[base+14:base+2062];video=raw[base+2062:base+4142]+bytes([before[1],0,0,0])
    expected=raw[base+4142:base+6190];expected_video=raw[base+6190:base+8270];pads=raw[base+8270:base+8270+3*count]
    assert count and len(pads)==count*3
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'profile') as emu:
        def stop(name):emu.command(f"RUN_TO {symbols[name]//2}");emu.wait()
        stop('main');emu.command('SD_RESET');stop('call_ready')
        write_memory(emu,'SPIRAM',0x10000,before);write_memory(emu,'SPIRAM',0x15000,video)
        write_memory(emu,'SRAM',symbols['action_apu_seed']&65535,bytes(3));write_memory(emu,'SRAM',symbols['work_cycles']&65535,bytes(92))
        streams=count if count>1 else 0;write_memory(emu,'SRAM',symbols['call_stream_len']&65535,struct.pack('<H',streams))
        if streams:write_memory(emu,'SPIRAM',0x18000,pads)
        write_memory(emu,'SRAM',symbols['call_target']&65535,struct.pack('<HBBBB',symbols['spy_gameplay_iteration_9a52']//2,0,0,0,0)+pads[:3])
        stop('spy_gameplay_iteration_9a52');begin=emu.command('READ_REGS')
        emu.command('PROFILE CLEAR');emu.command('PROFILE ON');emu.command('STEP_OUT');emu.wait();emu.command('PROFILE OFF');end=emu.command('READ_REGS')
        size=int(subprocess.check_output([args.avr_prefix+'size','-A',str(elf)],text=True).split('.text')[1].split()[0]);words=(size+1)//2
        values=emu.commands([f'READ_PROFILE {start} {min(64,words-start)}' for start in range(0,words,64)])
        samples=[s for reply in values for s in reply['samples']];assert len(samples)==words
        stop('call_done');actual=emu.memory('SPIRAM',0x10000,2048)
        assert actual[:0x160]+actual[0x200:]==expected[:0x160]+expected[0x200:]
        assert emu.memory('SPIRAM',0x15000,2080)==expected_video
        assert emu.memory('SRAM',symbols['call_status']&65535,1)==b'\0'
        assert emu.memory('SRAM',symbols['call_value']&65535,1)==bytes([continuation])
        assert emu.memory('SRAM',symbols['call_samples']&65535,2)==struct.pack('<H',count)
    active=[s for s in samples if s['hits']];cycles=end['cycle']-begin['cycle']
    assert sum(s['cycles'] for s in active)==cycles,('Profile accounting',sum(s['cycles'] for s in active),cycles)
    selected=next(r for r in report['results'] if r['name']==f'capture-0-frame-{frame}')
    assert selected['native_avr_cycles']==cycles,('Measured entry cost changed',selected['native_avr_cycles'],cycles)
    # Assembler STABS from this link do not reliably attribute source files.
    # Report exact PCs and nearest preceding ELF labels, without treating a
    # shared private-helper section as a single function's inclusive cost.
    labels=sorted((int(p[0],16)//2,p[2]) for p in symbol_rows if p[1] in ('t','T'))
    starts=[p for p,_ in labels];by_label=defaultdict(lambda:dict(cycles=0,instructions=0))
    for sample in active:
        start,label=labels[bisect_right(starts,sample['pc'])-1]
        sample.update(nearest_text_label=label,label_offset_bytes=(sample['pc']-start)*2)
        by_label[label]['cycles']+=sample['cycles'];by_label[label]['instructions']+=sample['hits']
    top=sorted((dict(nearest_text_label=p,**v) for p,v in by_label.items()),key=lambda r:r['cycles'],reverse=True)
    entries={name:next((s['hits'] for s in active if s['pc']==symbols[name]//2),0) for name in ('spy_data_read','spy_data_write','SpiRamReadInto','SpiRamReadU8','SpiRamWriteU8','spy_resident_source_read','spy_oam_publish_9085') if name in symbols}
    data=json.dumps(active,indent=2)+'\n';write_if_changed(directory/'profile-instructions.json',data)
    out=dict(passed=True,scope=__doc__,captured_frame=frame,measured_native_avr_cycles=cycles,profiled_cycles=sum(s['cycles'] for s in active),profiled_instructions=sum(s['hits'] for s in active),instruction_profile_sha256=sha256(data.encode()).hexdigest(),nearest_label_ranges=top,attribution_scope='Exact retired PCs/cycles and nearest preceding ELF text labels only; shared helper sections prevent per-function inclusive/source-file attribution.',entry_hits=entries,resident_report_sha256=sha256((directory/'report.json').read_bytes()).hexdigest(),fixture_elf_sha256=report['fixture_elf_sha256'],checker_sha256=sha256(Path(__file__).read_bytes()).hexdigest())
    write_if_changed(ROOT/'data/tests/resident-mainloop-profile.json',json.dumps(out,indent=2)+'\n')
    print('PASS: exact profile accounting',cycles,'AVR clocks',flush=True)
    for row in top[:8]:print('Label range',row['nearest_text_label'],row['cycles'],'clocks',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
