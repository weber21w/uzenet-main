#!/usr/bin/env python3
"""Compare complete native work passes with original-ROM game state.

Observe the production resident build. Compare source RAM, video requests,
controller samples and continuation results after each work pass, without
comparing instruction clocks. This does not establish TAS frame alignment.
Explicit frame waits execute the original full NMI on the host. This includes
its source RAM/audio-driver and PPU effects with zero APU-status input, without
qualifying device counters or waveform output.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys
from mainloop_oracle import WorkEmulator
from frame_work_oracle import reference
from frame_state_view import logical_state
from rom import ROOT, Rom, source_rom, write_if_changed


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def main(a):
    if a.py65_path:
        sys.path.insert(0, str(Path(a.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    ram13=getattr(a,'ram13',False);suffix='-ram13' if ram13 else ('' if a.height==224 else str(a.height));target='SpyRam13' if ram13 else 'SpyFrame'+suffix;build='data/native/frame'+suffix+'-build.json'
    elf=ROOT/'default'/(target+'.elf')
    meta=json.loads((ROOT/build).read_text())
    assert meta['elf_sha256']==h(elf)
    directory=ROOT/('data/tests/frame'+suffix+'-work')
    sources={p:h(ROOT/p) for p in ('tools/check_frame_work.py','tools/frame_state_view.py','tools/frame_work_oracle.py', 'tools/mainloop_oracle.py',
        'tools/check_graphics.py', 'tools/check_ppu.py', 'tools/time_expiry_oracle.py',
        'default/'+target+'.elf', 'default/'+target+'.uze', build)}
    sy={p[2]:int(p[0],16) for line in subprocess.check_output([a.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    addr=lambda n:sy[n]&65535
    frame_boundary='spy_frame_logic_done' if 'spy_frame_logic_done' in sy else 'spy_frame_published'
    rom=Rom.read(source_rom());rows=[]
    with WorkEmulator(a.emulator,elf.with_suffix('.uze'),directory/'emulator',filename='SpyVsSpy.uze') as emu:
        def stop(name):
            emu.command(f'RUN_TO {sy[name]//2}');emu.wait();registers=emu.command('READ_REGS')
            assert registers['pc']&32767==sy[name]//2,(name,registers)
            return registers
        def state():
            ram=bytearray(emu.memory('SPIRAM',0x10000,2048))
            for native,source,length in ((0xd9c,0,256),(0xe9c,0x400,128),(0xf1c,0x7a0,32)):
                ram[source:source+length]=emu.memory('SRAM',native,length)
            return bytes(logical_state(ram,sy,lambda p,n: emu.memory('SRAM',p,n)))
        def number():
            return int.from_bytes(emu.memory('SRAM',addr('spy_frame_number'),4),'little')
        stop('main');emu.command('SD_RESET');emu.command(f"BREAK SET {sy['spy_frame_failed']//2}")
        if ram13:stop('spy_frame_initialized')
        stop(frame_boundary)
        for index in range(a.passes):
            moving=2<=index<6
            emu.command(f'SET_INPUT 0 {128 if moving else 0} 1000000')
            emu.command(f'SET_INPUT 1 {64 if moving else 0} 1000000')
            start=stop('spy_frame_game_begin');frame=number();before=state()
            video=emu.memory('SPIRAM',0x15000,2084)
            pads=emu.memory('SRAM',addr('spy_frame_pads'),2)+b'\0'
            frame_states=[]
            expected,picture,waits,samples,value,delays,io,work=reference(
                MPU,rom,(0x9a52,'spy_gameplay_iteration_9a52','continuation'),0,0,
                before,video,pads,extra_waits=(0xdd7e,),apu_seed=0,frame_records=frame_states)
            emu.command(f"BREAK SET {sy[frame_boundary]//2}")
            observed_frames=0
            while True:
                emu.command(f"RUN_TO {sy['spy_frame_game_done']//2}");emu.wait();finish=emu.command('READ_REGS')
                if finish['pc']==sy['spy_frame_game_done']//2:break
                assert finish['pc']==sy[frame_boundary]//2,('work failed',index,finish)
                assert observed_frames<len(frame_states),('unexpected frame yield',index,observed_frames)
                frame_ram,frame_video=frame_states[observed_frames];actual_ram=state()
                differences=[(hex(i),actual_ram[i],frame_ram[i]) for i in range(2048)
                             if not 0x160<=i<0x200 and actual_ram[i]!=frame_ram[i]]
                assert not differences,('Original ROM frame RAM',index,observed_frames,differences[:24])
                assert emu.memory('SPIRAM',0x15000,2084)==frame_video,('Original ROM frame video',index,observed_frames)
                observed_frames+=1
                emu.command(f"BREAK CLEAR {sy[frame_boundary]//2}")
                emu.command('STEP_INTO');emu.wait()
                emu.command(f"BREAK SET {sy[frame_boundary]//2}")
            emu.command(f"BREAK CLEAR {sy[frame_boundary]//2}")
            assert observed_frames==len(frame_states),('missing frame yields',index,observed_frames,len(frame_states))
            actual=state()
            assert number()-frame==waits and delays==(0,0,0),('Frame service boundaries',index,number()-frame,waits,delays)
            differences=[(hex(i),actual[i],expected[i]) for i in range(2048) if not 0x160<=i<0x200 and actual[i]!=expected[i]]
            assert not differences,('Original ROM state',index,differences[:24])
            actual_video=emu.memory('SPIRAM',0x15000,2084)
            assert actual_video==picture,('Original ROM video',index,[(i,x,y) for i,(x,y) in enumerate(zip(actual_video,picture)) if x!=y][:16])
            assert finish['regs'][22]==value,('continuation',index,finish['regs'][22],value)
            write_if_changed(directory/f'pass-{index:02d}-before.bin',before)
            write_if_changed(directory/f'pass-{index:02d}-after.bin',actual)
            rows.append(dict(index=index,frame=frame,frame_yields=waits,pads=list(pads),source_ram_sha256=h(directory/f'pass-{index:02d}-after.bin'),
                video_sha256=sha256(picture).hexdigest(),wall_cycles=finish['cycle']-start['cycle'],samples=samples))
            print('PASS: original-ROM native work',rows[-1],flush=True)
            stop(frame_boundary)
    for p,digest in sources.items():
        assert h(ROOT/p)==digest,('Input changed',p)
    write_if_changed(directory/'report.json',json.dumps(dict(passed=True,scope=__doc__,sources=sources,
        rom_sha256=rom.digest,passes=rows,instruction_timing=False,tas_qualified=False,
        frame_alignment_qualified=False,source_stack_excluded=[0x160,0x200],
        original_nmi_frame_yields=sum(r['frame_yields'] for r in rows),apu_status_input=0,
        emulator_sha256=h(a.emulator)),indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--py65-path');p.add_argument('--passes',type=int,default=64)
    p.add_argument('--ram13',action='store_true');p.add_argument('--height',type=int,choices=(224,192),default=224)
    main(p.parse_args())
