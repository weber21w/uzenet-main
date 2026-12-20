#!/usr/bin/env python3
"""Build native game routines and a frame scheduler, without source-cycle code.

Only established game objects enter native compaction. Raster, storage, SPI,
frame driver and blit/cache objects are compiled and linked unchanged.
"""
import argparse
from pathlib import Path
import json
import subprocess
import re
import shutil
import sys
import struct
import zlib
from hashlib import sha256
from rom import ROOT,Rom,source_rom,write_if_changed
from assets import generate as assets
from generate_mode13 import generate as atlas
from check_mainloop import SOURCES as GAME
from generate_banked_devices import generate as devices
from generate_frame_tiles import generate as tiles
from generate_frame_game import generate as frame_game
from generate_frame_rom import generate as frame_rom
from generate_frame_graphics import generate as frame_graphics
from generate_rom_lookup_sources import generate as lookups
from generate_compact_native import generate as compact
from native_hot_state import specialize
from native_outline_extended import outline
from native_short_branches import shorten,verify as verify_branches
from native_outline_late import outline as late_outline
from verify_native_outline_late import verify as verify_late
from native_outline_small import outline as small_outline
from verify_native_outline_small import verify as verify_small


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def main(a):
    ram13=getattr(a,'ram13',False)
    height=196 if ram13 else getattr(a,'height',224);suffix='-ram13' if ram13 else ('' if height==224 else str(height))
    target_name='SpyRam13' if ram13 else 'SpyFrame'+suffix
    # Every invocation derives/verifies graphics and data from the supplied
    # immutable ROM, including the appended packrom dependency.
    rom_path=source_rom();rom_hash=h(rom_path);assets(Rom.read(rom_path))
    subprocess.run([sys.executable,'-B',str(ROOT/'tools/raster_link.py'),'--kernel',a.kernel,'--stream'],check=True)
    atlas(a.py65_path)
    if ram13:
        from generate_ram13 import generate
        generate()
    else:tiles(height)
    frame_rom(include_room=ram13);device=devices();d=ROOT/('data/native/frame-game'+suffix);obj=d/'obj';obj.mkdir(parents=True,exist_ok=True)
    source_game=[p for p in GAME if p.startswith('src/') and p not in ('src/source_data.S','src/state_cache.S') and not Path(p).name.startswith('storage_')]
    source_game+=['src/nmi.S','src/audio_tick.S']
    render_source='data/frame-tiles'+('' if height==224 else '-192')+'/render.S'
    extra=['src/frame_main.S','src/frame_state.S','src/frame_cache.S','src/frame_ppu.S','src/live_fast_platform.S','src/mode13_video.S','src/frame_sprites.S','src/frame_damage.S','src/frame_admission.S','src/frame_flags.S','src/frame_tile_pool.S','src/native_row_blit.S','src/frame_chr.S','src/frame_dirty.S','src/apu_model.S','src/apu_bus.S','src/banked_dma.S','src/pad_convert.S','src/storage_spi.S','src/storage_fat.S','src/storage_load.S','src/frame_devices.S',render_source,str(Path(a.kernel).resolve()/'soundMixerNull.s'),str(Path(a.kernel).resolve()/'spiram.s')]
    if ram13:
        render_source='data/ram13/render.S'
        extra=[p for p in extra if p not in ('src/frame_sprites.S','src/frame_damage.S','src/frame_admission.S','src/frame_flags.S','src/frame_tile_pool.S','src/native_row_blit.S','src/frame_chr.S') and not p.startswith('data/frame-tiles')]
        extra+=['src/ram13_sprites.S','src/ram13_retain.S','src/frame_oam.S','src/ram13_jobs.S',render_source]
    flags=['-I..','-I../src','-DSPY_BANKED_STATE=1','-DSPY_WRAP_GFX=1','-DSPY_STATE_ZP=0xd9c','-DSPY_STATE_PAGE4=0xe9c','-DSPY_STATE_PAGE7=0xf1c','-DSPY_SD_CONTEXT=0xd9c','-DSPY_SD_BUFFER=ram_tiles','-DF_CPU=28636360UL','-I'+str(Path(a.kernel).resolve()),'-include','../src/mode13_video_config.h']
    if ram13:flags=[p.replace('mode13_video_config.h','ram13_video_config.h') for p in flags]+['-DSPY_RAM13=1','-DSPY_OAM_PINGPONG=1','-DSPY_IMPLICIT_SOURCE_CONTEXT=1','-DSPY_R13_SHARED_SPARSE=1','-DSPY_R13_JOBS=1']
    flags+=['-DSPY_FRAME_HEIGHT='+str(height)]
    mapping,_=lookups(d/'lookups',resident_boundary=ram13);mapping.update(frame_game(a.py65_path));mapping.update(frame_graphics());game_objects=[];selected=[];flow=[];pointers=None;records=[]
    def compile_source(source,target,compiler_flags):
        command=[a.avr_prefix+'gcc','-mmcu=atmega644','-Os','-g','-MMD','-MP',*compiler_flags,'-x','assembler-with-cpp','-c',str(source),'-o',str(target)]
        subprocess.run(command,cwd=ROOT/'default',check=True)
        deps={}
        for name in target.with_suffix('.d').read_text().replace('\\\n',' ').split('\n\n',1)[0].split(':',1)[1].split():
            path=(ROOT/'default'/name).resolve();deps[str(path)]=h(path)
        preprocessed=subprocess.check_output([a.avr_prefix+'gcc','-mmcu=atmega644',*compiler_flags,'-x','assembler-with-cpp','-E','-P',str(source)],cwd=ROOT/'default',text=True)
        for name in re.findall(r'\.incbin\s+"([^"]+)"',preprocessed):
            path=(ROOT/'default'/name).resolve();deps[str(path)]=h(path)
        return dict(command=command,object_sha256=h(target),dependencies=deps)
    for i,p in enumerate(dict.fromkeys(source_game)):
        original=ROOT/p;source=mapping.get(original.resolve(),original)
        generated,pointers,provenance=compact(source,a,[*flags,'-include','../src/compact_source_abi.h'],d/'native')
        target=obj/f'game-{i}.o';r=compile_source(generated,target,[]);r['dependencies'].update(provenance['dependencies']);r['preprocess']=provenance;r['source']=p;r['source_sha256']=h(original);records.append(r)
        if ram13:
            # Shared implicit-context entries need not save a base that this
            # entire native graph only reads. Retain the interrupt's explicit
            # all-register restore. Reject any future unproved context write.
            restores=[]
            for line in subprocess.check_output([a.avr_prefix+'objdump','-d','--no-show-raw-insn',str(target)],text=True).splitlines():
                m=re.match(r'\s*[0-9a-f]+:\s+(\w+)\s+(r1[45])(?:,|\s|$)',line)
                if not m or m[1] in ('push','cp','cpc','cpse','tst','sbrc','sbrs','bst'):continue
                assert m[1]=='pop' and p=='src/nmi.S',('implicit source context is written',p,line)
                restores.append(m[2])
            r['fixed_source_context_audit']=dict(registers=[14,15],only_interrupt_restores=restores)
        game_objects.append(str(target));selected.append(str(target));flow.append(str(target))
    for p in ('src/compact_source_abi.S','src/compact_native_helpers.S','src/rom_lookups.S'):
        target=obj/(Path(p).stem+'.o');records.append(compile_source(ROOT/p,target,flags));game_objects.append(str(target));flow.append(str(target))
    target=obj/'pointers.o';records.append(compile_source(pointers,target,[]));game_objects.append(str(target));flow.append(str(target))
    hot,_=specialize(game_objects,selected,flow,d/'hot',fixed_source=selected,constant_calls=ram13)
    paired=dict(zip(game_objects,hot));candidates=[paired[p] for p in selected]
    outputs,_=outline(candidates,d/'outlined');replaced=dict(zip(candidates,outputs));linked=[replaced.get(p,p) for p in hot]
    candidates=outputs
    shortened,_=shorten(linked,candidates,d/'branches');verify_branches(d/'branches/manifest.json')
    paired=dict(zip(linked,shortened));linked=shortened;candidates=[paired[p] for p in candidates]
    outputs,_=late_outline(candidates,d/'late');verify_late(d/'late/manifest.json')
    paired=dict(zip(candidates,outputs));linked=[paired.get(p,p) for p in linked];candidates=outputs
    outputs,_=small_outline(candidates,d/'small');verify_small(d/'small/manifest.json')
    paired=dict(zip(candidates,outputs));linked=[paired.get(p,p) for p in linked]
    for i,p in enumerate(dict.fromkeys(extra)):
        target=obj/f'fixed-{i}.o';r=compile_source(ROOT/p,target,flags);r['source']=p;r['source_sha256']=h(ROOT/p);records.append(r);linked.append(str(target))
    target=ROOT/'default'/(target_name+'.elf')
    command=[a.avr_prefix+'gcc','-mmcu=atmega644','-Wl,--gc-sections,--undefined=__do_clear_bss,--relax,--no-call-ret-replacement,--wrap=spy_gfx_service_8f37,--wrap=SpiRamReadU8,--wrap=SpiRamWriteU8,--wrap=SpiRamWriteFrom,-Map='+target_name+'.map,-Tdata=0x800f7c,--section-start=.noinit=0x800100,-T../data/mode13/raster.ld',*linked,'-o',str(target)]
    subprocess.run(command,cwd=ROOT/'default',check=True)
    subprocess.run([sys.executable,'-B',str(ROOT/'tools/fix_native_vectors.py'),str(target),'--avr-prefix',a.avr_prefix,'--report',str(d/'vectors.json')],check=True)
    subprocess.run([a.avr_prefix+'objcopy','-O','ihex',str(target),str(target.with_suffix('.hex'))],check=True)
    subprocess.run([str(Path(a.packrom).resolve()),str(target.with_suffix('.hex')),str(target.with_suffix('.uze')),'../ram13info.properties' if ram13 else '../frameinfo.properties'],cwd=ROOT/'default',check=True)
    size=subprocess.check_output([a.avr_prefix+'size',str(target)],text=True);print(size);row=size.splitlines()[-1].split();assert int(row[0])+int(row[1])<=61440,'Resident frame runtime exceeds60KiB'
    payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();uze=target.with_suffix('.uze').read_bytes();program=int(row[0])+int(row[1])
    assert uze[:6]==b'UZEBOX' and len(uze)==512+61440+len(payload)
    assert uze[0xf200:]==payload and set(uze[512+program:0xf200])<= {0xff}
    assert struct.unpack_from('<I',uze,0x14e)[0]==zlib.crc32(uze[512:512+program])
    assert h(rom_path)==rom_hash,'Original ROM changed during build'
    inputs={str(p.relative_to(ROOT)):h(p) for p in (rom_path,ROOT/('default/Makefile.ram13' if ram13 else 'default/Makefile.frame'),ROOT/('ram13info.properties' if ram13 else 'frameinfo.properties'),ROOT/'data/mode13/raster.ld',ROOT/'data/SpyVsSpy.dat',ROOT/'data/manifest.json',ROOT/'data/mode13/manifest.json',ROOT/'data/frame-game/manifest.json',ROOT/'data/frame-game/graphics.json',ROOT/'data/frame-rom/manifest.json',ROOT/render_source.replace('render.S','manifest.json'),d/'vectors.json')}
    for module in tuple(sys.modules.values()):
        path=Path(module.__file__).resolve() if getattr(module,'__file__',None) else None
        if path and path.suffix=='.py' and (path.parent==ROOT/'tools' or 'py65' in path.parts):inputs[str(path)]=h(path)
    tools={str(Path(shutil.which(name)).resolve()):h(shutil.which(name)) for name in (a.avr_prefix+'gcc',a.avr_prefix+'as',a.avr_prefix+'ld',a.avr_prefix+'objcopy',a.avr_prefix+'nm')}
    tools[str(Path(a.packrom).resolve())]=h(a.packrom)
    write_if_changed(ROOT/('data/native/frame'+suffix+'-build.json'),json.dumps(dict(passed_build=True,target=target_name,width=224 if ram13 else 256,height=height,native_sprite_first=ram13,active_lines=192 if ram13 else height,source_x=[16,240] if ram13 else [0,256],bottom_padding=4 if ram13 else 0,source_y_bands=[[8,232]] if height==224 else [[16,112],[120,216]],pixel_scale=[1,1],frame_scheduling=True,requested_logic_hz=60,requested_render_fps=30 if ram13 else 60,alternating_oam_backing_pages=ram13,instruction_timing=False,program_bytes=program,rom_sha256=rom_hash,packaging=dict(single_uze=True,payload_offset=0xf200,payload_bytes=len(payload),uze_bytes=len(uze),padding=255,crc_checked=True),sources=inputs,toolchain=tools,objects=records,linked_objects={p:h(p) for p in linked},link_command=command,elf_sha256=h(target),uze_sha256=h(target.with_suffix('.uze')),full_speed_qualified=False,tas_qualified=False),indent=2)+'\n')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('kernel','packrom'):p.add_argument('--'+n,required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--py65-path');p.add_argument('--height',type=int,choices=(224,192),default=224);p.add_argument('--ram13',action='store_true');main(p.parse_args())
