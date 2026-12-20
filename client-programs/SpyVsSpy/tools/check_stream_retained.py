#!/usr/bin/env python3
"""Compare retained55-tile updates with independent original CHR/OAM pixels.

Includes first-eight remote effects, flips, movement, source palette/control/NT
changes and repeated allocations. Capacity/mode failures remain explicit; this
fixture does not establish a complete-game bound or a frame deadline.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from audit_reference import picture
from check_fat import write_memory
from check_sparse_dirty import cases
from check_stream_sprites import decoded_native
from mainloop_oracle import WorkEmulator
from mux_native_inputs import corpus
from nes_colors import NES_REFERENCE_RGB
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed
from title_assets import dac
from generate_stream_incremental import generate


def main(a):
    generated=generate();d=ROOT/'data/tests/stream-retained';obj=d/'obj';obj.mkdir(parents=True,exist_ok=True)
    sources=['src/live_fast_platform.S','src/live_fast_video.S','src/stream_background.S','src/stream_cells.S','src/stream_retained_render.S',
        str(generated.relative_to(ROOT)),'tests/stream_retained_fixture.S',str(Path(a.kernel).resolve()/'spiram.s'),str(Path(a.kernel).resolve()/'soundMixerNull.s')]
    flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DSPY_SPI_VIDEO=1','-DF_CPU=28636360UL',
        '-I..','-I../src','-I'+str(Path(a.kernel).resolve()),'-include','../src/live_fast_video_config.h','-x','assembler-with-cpp']
    objects=[]
    for i,p in enumerate(sources):
        path=Path(p);path=path if path.is_absolute() else ROOT/path;target=obj/f'{i}.o'
        subprocess.run([a.avr_prefix+'gcc',*flags,'-c',str(path),'-o',str(target)],cwd=ROOT/'default',check=True);objects.append(str(target))
    elf=d/'retained.elf';subprocess.run([a.avr_prefix+'gcc','-mmcu=atmega644','-Wl,--relax,--no-call-ret-replacement,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800100','-T'+str(ROOT/'data/stream-raster.ld'),*objects,'-o',str(elf)],check=True)
    subprocess.run([a.avr_prefix+'objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
    subprocess.run([str(Path(a.packrom).resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),'../livefastinfo.properties'],cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL)
    sy={p[2]:int(p[0],16) for l in subprocess.check_output([a.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=l.split())==3}
    paths=(*sources,'src/stream_incremental_stage.S','src/source_abi.h','src/stream_config.h','videoModeSpyFast/scanout.S',
        'src/ppu_config.h','src/storage_config.h','src/live_fast_video_config.h','videoModeSpyFast/videoMode.def.h','data/storage.inc','data/stream/config.inc','data/stream/foreground-pair-encode.bin','data/stream/foreground-pair-indices.bin','data/stream/pair-indices.bin','data/stream/nes-dac.bin',str(Path(a.kernel).resolve()/'uzeboxVideoEngineCore.s'),'tools/check_stream_retained.py','tools/generate_stream_incremental.py','tools/check_sparse_dirty.py','tools/check_stream_sprites.py')
    inputs={str(p):sha256((Path(p) if Path(p).is_absolute() else ROOT/p).read_bytes()).hexdigest() for p in paths}
    frames,bindings,romhash=corpus(a.reference);pairs=cases(frames)
    base=next(f for f in frames if f['name']=='captured-after-a')
    for delta in (1,2,3,7,8,15,16,31,32,63,64,127,128,191,223,239):
        cpu=bytearray(base['cpu'])
        for i in range(64):
            if cpu[0x200+i*4]<231:cpu[0x203+i*4]=(cpu[0x203+i*4]+delta)&255
        pairs.append((f'repeated-x-{delta}',base,dict(base,cpu=bytes(cpu))))
    # Keep the original capacity/mode failures, then test adversarial sprite
    # admission with an explicit four-color synthetic palette that fits cache.
    for name,old,new in list(pairs)[15:33]:
        palette=bytes([15,16,32,48])*8
        ov=bytearray(old['video']);ov[2048:2080]=palette
        nv=bytearray(new['video']);nv[2048:2080]=palette
        if name=='palette-only':nv[2049]=0x23
        pairs.append(('four-color/'+name,dict(old,video=bytes(ov)),dict(new,video=bytes(nv))))
    if a.limit:pairs=pairs[:a.limit]
    tiles=chr_pixels(Rom.read(source_rom()).chr);results=[];rejects=[];pixels=0
    with WorkEmulator(a.emulator,elf.with_suffix('.uze'),d/'emulator') as emu:
        def addr(n):return sy[n]&65535
        def put(p,data):
            while data:
                n=min(len(data),4096-(p&4095));write_memory(emu,'SRAM',p&4095,data[:n]);p+=n;data=data[n:]
        def stop(n):emu.command(f'RUN_TO {sy[n]//2}');emu.wait()
        def source(f):
            cpu=f['cpu'];write_memory(emu,'SPIRAM',0x10000,cpu[:2048]);video=bytearray(f['video']);video[2080]=cpu[1]
            write_memory(emu,'SPIRAM',0x15000,video)
        profile_state={'cold':0,'writes':0}
        def invoke():
            stop('stream_ready');put(addr('stream_build_enable'),b'\2');stop('spy_runtime_render');before=emu.command('READ_REGS')
            emu.command('PROFILE CLEAR');emu.command('PROFILE ON')
            emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
            for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],('ABI',r)
            emu.command('PROFILE OFF')
            profile_state['cold']=emu.command(f"READ_PROFILE {sy['spy_stream_retained_cold']//2} 1")['samples'][0]['hits']
            profile_state['writes']=sum(emu.command(f'READ_PROFILE {sy[n]//2} 1')['samples'][0]['hits'] for n in ('SpiRamWriteFrom','SpiRamWriteU8'))
            stop('stream_built');return after['regs'][24],after['cycle']-before['cycle']
        def check(f,label):
            nonlocal pixels
            ppu=bytearray(16384);ppu[0x2000:0x2800]=f['video'][:2048];ppu[0x3f00:0x3f20]=f['video'][2048:2080];ppu[0x2800:0x3000]=ppu[0x2000:0x2800]
            expected=bytes(dac(NES_REFERENCE_RGB[c]) for c in picture(tiles,f['cpu'],ppu)[1])[8*256:232*256]
            actual=decoded_native(emu,sy)[0][8*256:232*256]
            assert actual==expected,(label,'pixels',[(i,x,y) for i,(x,y) in enumerate(zip(actual,expected)) if x!=y][:12]);pixels+=len(actual)
        stop('stream_ready');payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();write_memory(emu,'SPIRAM',0,payload)
        sequence_started=False
        for name,old,new in pairs:
            continuing=name.startswith('repeated-x-') and sequence_started
            if not continuing:
                source(old);put(addr('spy_stream_retained_valid'),b'\0');status,cold=invoke()
            else:status,cold=0,0
            if status:
                assert status in (1,2,3),(name,'cold',status);rejects.append(dict(name=name,stage='old',status=status));continue
            if not continuing:check(old,name+'/old')
            if name.startswith('repeated-x-'):sequence_started=True
            source(new)
            # Exercise the same renderer aliases that source execution owns.
            put(0x100,bytes([0xa7])*144);put(0xd1c,bytes([0xc3])*256);put(0xe34,bytes([0x5a])*160)
            status,clocks=invoke()
            if status:
                put(addr('spy_stream_retained_valid'),b'\0');again,_=invoke();assert again==status,(name,'warm/cold admission',status,again)
                rejects.append(dict(name=name,stage='new',status=status));continue
            warm_cold_calls=profile_state['cold']
            if name.startswith('repeated-x-'):assert warm_cold_calls==0,(name,'unexpected full rebuild',warm_cold_calls)
            check(new,name+'/new')
            # Replay the same publication; stale/free slots must not grow.
            status,replay=invoke();assert status==0;check(new,name+'/repeat')
            assert profile_state['writes']==0,(name,'unchanged publication wrote SPI RAM',profile_state['writes'])
            results.append(dict(name=name,cold_cycles=cold,update_cycles=clocks,replay_cycles=replay,replay_spi_write_calls=profile_state['writes'],cold_rebuilds=warm_cold_calls,
                cache_high_water=emu.memory('SRAM',addr('spy_stream_cache_used')&4095,1)[0]))
            print('PASS: retained',name,clocks,'clocks;',replay,'idle',flush=True)
        assert emu.memory('SPIRAM',0,len(payload))==payload
    for p,h in inputs.items():assert sha256((Path(p) if Path(p).is_absolute() else ROOT/p).read_bytes()).hexdigest()==h,p
    report=dict(passed=True,tool_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),sources=inputs,bindings={str(p):v for p,v in bindings.items()},
        rom_sha256=romhash,elf_sha256=sha256(elf.read_bytes()).hexdigest(),emulator_sha256=sha256(Path(a.emulator).read_bytes()).hexdigest(),
        results=results,rejections=rejects,pixels_checked=pixels,source_viewport=[8,232],dirty_masks_supplied=False,
        complete_game_bound=False,physical_deadline_qualified=False)
    write_if_changed(d/'report.json',json.dumps(report,indent=2)+'\n');print('PASS:',len(results),'retained pairs;',len(rejects),'explicit limits;',pixels,'pixels',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('emulator','kernel','packrom','reference'):p.add_argument('--'+k,required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--limit',type=int);main(p.parse_args())
