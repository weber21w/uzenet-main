#!/usr/bin/env python3
"""Execute native sprite-first composition, compare original pixels and beam."""
import argparse
import json
import subprocess
from pathlib import Path
from hashlib import sha256
from rom import ROOT, Rom, source_rom, chr_pixels, write_if_changed
from generate_ram13 import generate
from mainloop_oracle import WorkEmulator
from check_fat import write_memory
from mux_native_inputs import corpus
from check_sparse import reference_line
from title_assets import dac
from nes_colors import NES_REFERENCE_RGB
from split_palette_probe import add_records,NINE_COLOR_PLACEMENTS


def main(a):
    generate()
    jobs=getattr(a,'jobs',False)
    d=ROOT/('data/tests/ram13-jobs' if jobs else 'data/tests/ram13');obj=d/'obj';obj.mkdir(parents=True,exist_ok=True)
    sources=['src/live_fast_platform.S','src/mode13_video.S','data/ram13/render.S','src/ram13_sprites.S','src/ram13_retain.S','tests/mode13_fixture.S',str(Path(a.kernel).resolve()/'soundMixerNull.s'),str(Path(a.kernel).resolve()/'spiram.s')]
    flags=['-mmcu=atmega644','-DSPY_FRAME_HEIGHT=196','-DSPY_RAM13=1','-Os','-g','-DF_CPU=28636360UL','-I..','-I../src','-I'+str(Path(a.kernel).resolve()),'-include','../src/ram13_video_config.h','-x','assembler-with-cpp','-MMD','-MP']
    if jobs:
        sources+=['src/ram13_jobs.S','src/compact_source_abi.S']
        flags+=['-DSPY_R13_JOBS=1','-DSPY_R13_SHARED_SPARSE=1']
    objects=[];inputs={'tools/check_ram13.py':sha256(Path(__file__).read_bytes()).hexdigest()}
    for i,p in enumerate(sources):
        path=Path(p);path=path if path.is_absolute() else ROOT/path;target=obj/f'{i}.o'
        subprocess.run([a.avr_prefix+'gcc',*flags,'-c',str(path),'-o',str(target)],cwd=ROOT/'default',check=True);objects.append(str(target))
        for name in target.with_suffix('.d').read_text().replace('\\\n',' ').split('\n\n',1)[0].split(':',1)[1].split():
            dependency=(ROOT/'default'/name).resolve();inputs[str(dependency)]=sha256(dependency.read_bytes()).hexdigest()
        preprocessed=subprocess.check_output([a.avr_prefix+'gcc',*[f for f in flags if f not in ('-MMD','-MP')],'-E','-P',str(path)],cwd=ROOT/'default',text=True)
        import re
        for name in re.findall(r'\.incbin\s+"([^"]+)"',preprocessed):
            dependency=(ROOT/'default'/name).resolve();inputs[str(dependency)]=sha256(dependency.read_bytes()).hexdigest()
    elf=d/'ram13.elf'
    subprocess.run([a.avr_prefix+'gcc','-mmcu=atmega644','-Wl,--no-relax,--no-call-ret-replacement,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800100,-Tdata=0x800f7c','-T'+str(ROOT/'data/mode13/raster.ld'),*objects,'-o',str(elf)],check=True)
    subprocess.run([a.avr_prefix+'objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
    subprocess.run([a.packrom,str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),'../mode13info.properties'],cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL)
    sy={p[2]:int(p[0],16) for l in subprocess.check_output([a.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=l.split())==3};addr=lambda n:sy[n]&65535
    assert sy['spy_m13_encode']&255==0 and sy['spy_r13_packed']&255==0,'pixel lookup page alignment'
    frames,bindings,romhash=corpus(a.reference)
    frames=[f for f in frames if f['name'].startswith('captured-') and f['name']!='captured-title']
    base=next(f for f in frames if f['name']=='captured-after-start')
    cpu=bytearray(base['cpu']);cpu[0]&=~32;cpu[0x200:0x300]=bytes([255,0,0,0])*64
    for i in range(9):cpu[0x200+4*i:0x204+4*i]=bytes([31,3+i,i%4,16+i*25])
    trial=dict(base,name='admission-nine',cpu=bytes(cpu));frames.append(trial)
    for name,offset,value in [('expose-ninth',0x200,32),('hide-first',0x200,255),('right-edge',0x203,255),('flip-priority-palette',0x202,0xe3),('bank1',0,cpu[0]^8),('height16',0,cpu[0]^32),('no-sprites',1,cpu[1]&~16),('grayscale',1,cpu[1]^1)]:
        c=bytearray(cpu);c[offset]=value;frames.append(dict(trial,name=name,cpu=bytes(c)))
    # The rolling source pointer must advance even over clipped/admission-
    # masked rows, including the removed eight-line separator in a tall sprite.
    for top in (7,107,207):
        for flip in (0,128,192):
            c=bytearray(cpu);c[0]|=32
            for i in range(9):c[0x200+i*4]=top;c[0x202+i*4]=(i&3)|flip
            frames.append(dict(trial,name=f'tall-masked-rows-{top}-flip-{flip}',cpu=bytes(c)))
    for x in (0,8,9,10,15,16,17,231,232,233,238,239,240,255):
        for flip in (0,64):
            c=bytearray(base['cpu']);c[0]&=~32;c[0x200:0x300]=bytes([255,0,0,0])*64
            c[0x200:0x204]=bytes([40,0,flip,x])
            frames.append(dict(base,name=f'crop-x-{x}-flip-{flip}',cpu=bytes(c)))
    # Every original X byte crosses the rewritten pair/tile-boundary path,
    # including wraparound at the left crop. Keep each row independent and
    # the geometry bound below the available RAM tiles.
    for flip in (0,64):
        for first in range(0,256,8):
            c=bytearray(base['cpu']);c[0]&=~32;c[0x200:0x300]=bytes([255,0,0,0])*64
            for i in range(8):
                c[0x200+i*4:0x204+i*4]=bytes((40+i*16,i,flip|(i&3),first+i))
            frames.append(dict(base,name=f'all-x-{first}-flip-{flip}',cpu=bytes(c)))
    dense=next(f for f in frames if f['name']=='captured-after-a')
    frames.append(dict(dense,name='nine-colors-one-viewport',
                       cpu=add_records(Rom.read(source_rom()),dense['cpu'],NINE_COLOR_PLACEMENTS)))
    for delta in (1,2,3,7,8,15,31,63,127):
        c=bytearray(dense['cpu'])
        for i in range(64):
            if c[0x200+i*4]<231:c[0x203+i*4]=(c[0x203+i*4]+delta)&255
        frames.append(dict(dense,name=f'move-{delta}',cpu=bytes(c)))
    # Consecutive changed frames exercise the scheduler entry after actual
    # preflight, including palette/mask fallback and subsequent warm reuse.
    for delta in range(128,135):
        c=bytearray(dense['cpu']);video=bytearray(dense['video'])
        for i in range(64):
            if c[0x200+i*4]<231:c[0x203+i*4]=(c[0x203+i*4]+delta)&255
        if delta>=131:video[2048+17]^=1
        if delta>=133:c[1]^=1
        frames.append(dict(dense,name=f'prepared-move-{delta}',cpu=bytes(c),video=bytes(video),
                           prepared=True,expected_preflight=int(delta not in (131,133))))
    c=bytearray(frames[-1]['cpu']);c[0x203]^=1
    prior_video=frames[-1]['video'];video=bytearray(prior_video);video[2048+17]^=1
    frames.append(dict(dense,name='ordinary-entry-discards-stale-preflight',cpu=bytes(c),video=bytes(video),
                       preflight_video=prior_video,prepared=True,ordinary_entry=True,expected_preflight=1))
    frames.append(dict(dense,name='hud-retention-seed',expected_hud=0))
    def hud_case(name,delta,keep,*,change=None,video=None,preflight=1):
        c=bytearray(dense['cpu'])
        for i in range(64):
            if c[0x200+i*4]<231 and c[0x200+i*4] not in (15,119):
                c[0x203+i*4]=(c[0x203+i*4]+delta)&255
        if change:change(c)
        frames.append(dict(dense,name=name,cpu=bytes(c),video=video or dense['video'],
                           prepared=True,expected_preflight=preflight,expected_hud=keep))
    hud_case('hud-retain-move-1',1,8)
    hud_case('hud-retain-move-2',2,8)
    hud_case('hud-tile-change-rebuild',3,0,change=lambda c:c.__setitem__(0x269,c[0x269]^1))
    hud_case('hud-restore-rebuild',4,0)
    hud_case('hud-retain-after-restore',5,8)
    hud_case('hud-overlap-row-rebuild',6,8,change=lambda c:c.__setitem__(0x200,8))
    hud_case('hud-restore-after-overlap',7,0)
    hud_case('hud-retain-again',8,8)
    def crowd(c):
        for i in range(5):c[0x200+i*4:0x204+i*4]=bytes((15,0,0,255))
    hud_case('hud-crowded-admission-rebuild',9,0,change=crowd)
    hud_case('hud-after-crowded-rebuild',10,0)
    pal=bytearray(dense['video']);pal[2048+17]^=1
    hud_case('hud-palette-change-rebuild',11,0,video=bytes(pal),preflight=0)
    hud_case('hud-retain-new-palette',12,8,video=bytes(pal))
    # A full redraw with the overlay records first in OAM allocates the spy
    # tiles before the overlays. The next warm draw must reject that prefix.
    reordered=bytearray(dense['cpu'])
    active=[dense['cpu'][0x200+i:0x204+i] for i in range(0,256,4) if dense['cpu'][0x200+i]<239]
    overlays=[s for s in active if s[0] in (15,119)]
    other=[s for s in active if s[0] not in (15,119)]
    reordered[0x200:0x300]=b''.join(overlays+other)+bytes((240,0,0,0))*(64-len(active))
    frames.append(dict(dense,name='hud-nonprefix-seed',cpu=bytes(reordered),expected_hud=0))
    for i in range(len(overlays),len(active)):reordered[0x203+i*4]+=1
    frames.append(dict(dense,name='hud-nonprefix-rebuild',cpu=bytes(reordered),prepared=True,
                       expected_preflight=1,expected_hud=0))
    if a.limit:frames=frames[:a.limit]
    tiles=chr_pixels(Rom.read(source_rom()).chr);atlas=(ROOT/'data/ram13/rom-tiles.bin').read_bytes();lines=list(range(16,112))+list(range(120,216));results=[]
    if not a.limit:
        c=bytearray(base['cpu']);c[0]&=~40
        solid=next(i for i in range(256) if all(tiles[i]))
        for i in range(64):c[0x200+4*i:0x204+4*i]=bytes([16+(i//8)*16,solid,0,17+(i%8)*24])
        frames.insert(0,dict(base,name='explicit-tile-overflow',cpu=bytes(c),expected_status=2))
        # ROM overlays consume restore descriptors, not RAM tiles. Exhaust the
        # descriptor table first with eight HUD cells plus 64 sprite cells.
        c=bytearray(dense['cpu']);c[0]&=~40
        hud=[c[0x200+i:0x204+i] for i in range(0,256,4) if c[0x200+i] in (15,119)]
        assert len(hud)==8
        c[0x200:0x300]=bytes((255,0,0,0))*64
        for i in range(32):c[0x200+4*i:0x204+4*i]=bytes((31+(i//8)*16,solid,0,17+(i%8)*24))
        c[0x280:0x2a0]=b''.join(hud)
        empty=next(i for i in range(256) if not any(tiles[((c[0]>>4)&1)*256+i]))
        v=bytearray(dense['video']);v[:960]=bytes([empty])*960;v[960:1024]=bytes(64)
        v[1024:2048]=v[:1024]
        frames.insert(1,dict(dense,name='explicit-restore-overflow',cpu=bytes(c),video=bytes(v),expected_status=2,
                             expected_bounds={'spy_m13_bg_count':0,'spy_r13_keep_hud':8,'spy_r13_restore_count':64,'spy_r13_free':56}))
    if not a.limit:
        # Fill every key slot using distinct original CHR patterns, then repeat
        # those keys. This covers the complete 128-byte internal key table.
        c=bytearray(dense['cpu']);c[0]&=~16;c[1]&=~16
        keys=(ROOT/'data/mode13/rom-keys.bin').read_bytes()
        ids=(ROOT/'data/mode13/bg-identities.bin').read_bytes()
        seen=set();missing=[]
        for tile in range(256):
            pattern=bytes(ids[pixel] for pixel in tiles[tile])
            if keys[tile*4]>=247 and pattern not in seen:
                missing.append(tile);seen.add(pattern)
        assert len(missing)>=64
        empty=next(i for i in range(256) if not any(tiles[i]))
        v=bytearray(dense['video']);v[:960]=bytes([empty])*960;v[960:1024]=bytes(64)
        for i,(row,col) in enumerate((y,x) for y in (*range(2,14),*range(15,27)) for x in range(2,30)):
            v[row*32+col]=missing[i%64]
        v[1024:2048]=v[:1024];v[2048+7]=v[2048+3]
        frames.append(dict(dense,name='all-64-background-keys',cpu=bytes(c),video=bytes(v),expected_background_tiles=64))
        peak=ROOT/'data/rgb/peak'
        c=(peak/'peak.cpu').read_bytes();p=(peak/'peak.ppu').read_bytes()
        # The band palette is safe only while actual colour-three pixels stay
        # in the matching band. Force an opposite-palette tile in each band.
        for row,palette in ((4,1),(18,0)):
            v=bytearray(p[0x2000:0x2800]+p[0x3f00:0x3f20]+bytes((c[1],0,0,0)))
            bank=(c[0]>>4)&1
            tile=next(i for i in range(256) if 3 in tiles[bank*256+i])
            col=4;v[row*32+col]=tile
            offset=960+(row//4)*8+col//4;shift=(row&2)*2+(col&2)
            v[offset]=(v[offset]&~(3<<shift))|(palette<<shift)
            frames.append(dict(base,name=f'band-alias-reject-row-{row}',cpu=c,video=bytes(v),expected_status=3))
        frames.append(dict(base,name='real-source-peak-7877',cpu=c,
            video=p[0x2000:0x2800]+p[0x3f00:0x3f20]+bytes((c[1],0,0,0))))
    regression=ROOT/'data/regression/frame-action-183'
    meta=json.loads((regression/'manifest.json').read_text())
    assert meta['rom_sha256']==romhash
    bindings[regression/'manifest.json']=sha256((regression/'manifest.json').read_bytes()).hexdigest()
    for name,digest in meta['files'].items():
        path=regression/name
        assert sha256(path.read_bytes()).hexdigest()==digest
        bindings[path]=digest
    c=bytearray((regression/'source-ram.bin').read_bytes())
    v=(regression/'video.bin').read_bytes();c[1]=v[2080]
    frames.append(dict(base,name='live-action-183',cpu=bytes(c),video=v[:2084]))
    frames.append(dict(base,name='live-action-183-unused-tile-counts',cpu=bytes(c),video=v[:2084],verify_preparation=True))
    if a.case:
        frames=[f for f in frames if f['name']==a.case]
        assert frames,a.case
    elif jobs and not a.limit:
        # Exercise map-only updates with sprites and normal palette checking.
        # Clock source CHR is bank1; all six old cells must be native digits.
        c=bytearray(base['cpu']);c[0]=(c[0]|16)&~1;c[1]|=8
        v=bytearray(base['video'])
        positions=(0x79,0x7b,0x7c,0x219,0x21b,0x21c)
        for p in positions:v[p]=0x30
        frames.append(dict(base,name='clock-seed',cpu=bytes(c),video=bytes(v),clock_seed=True))
        for digit in range(10):
            for i,p in enumerate(positions):v[p]=0x30+(digit+i)%10
            frames.append(dict(base,name=f'clock-increment-{digit}',cpu=bytes(c),video=bytes(v),
                               dirty=2,expected_bg_update=2))
        empty=next(i for i in range(256) if not any(tiles[256+i]))
        v[positions[0]]=empty
        frames.append(dict(base,name='clock-nonnumeric-fallback',cpu=bytes(c),video=bytes(v),
                           dirty=2,expected_bg_update=1))
        v[positions[0]]=0x34
        frames.append(dict(base,name='clock-old-map-fallback',cpu=bytes(c),video=bytes(v),
                           dirty=2,expected_bg_update=1))
        peak_frame=next(f for f in frames if f['name']=='real-source-peak-7877')
        c=bytearray(peak_frame['cpu']);c[0]=(c[0]|16)&~1;c[1]|=8
        v=bytearray(peak_frame['video'])
        for p in positions:v[p]=0x30
        frames.append(dict(peak_frame,name='clock-peak-seed',cpu=bytes(c),video=bytes(v),clock_seed=True))
        for digit in range(10):
            for i,p in enumerate(positions):v[p]=0x30+(digit+i)%10
            frames.append(dict(peak_frame,name=f'clock-peak-increment-{digit}',cpu=bytes(c),video=bytes(v),
                               dirty=2,expected_bg_update=2))
    geometry=[];chr_dictionary_rows=0
    with WorkEmulator(a.emulator,elf.with_suffix('.uze'),d/'emulator') as emu:
        def stop(n):
            emu.command(f'RUN_TO {sy[n]//2}');emu.wait();r=emu.command('READ_REGS');assert r['pc']&0x7fff==sy[n]//2,(n,r);return r
        stop('m13_test_ready');payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();write_memory(emu,'SPIRAM',0,payload)
        if jobs and not a.case and not a.limit:
            write_memory(emu,'SRAM',addr('m13_test_operation'),b'\4')
            stop('m13_test_built')
            assert emu.memory('SPIRAM',0x1a000,4096)==(ROOT/'data/ram13/chr-packed2.bin').read_bytes()[4096:]
            chr_dictionary_rows=2048
            print('PASS resident CHR dictionary',chr_dictionary_rows,'original rows',flush=True)
            # Exercise the production predicate directly, then independently
            # prove every accepted overlay survives original per-line OAM
            # admission and has no other sprite rectangle over its pixels.
            rom=Rom.read(source_rom());hud=[]
            for ptr,y in ((0xef01,16),(0xef12,120)):
                raw=rom.prg[ptr-0x8000:ptr-0x8000+16]
                hud.extend(bytes((y+raw[i+1]-1,raw[i+3],raw[i+2],24+raw[i])) for i in range(0,16,4))
            empty=next(i for i in range(256) if not any(tiles[i]))
            vectors=[]
            def add_geometry(name,extra,keep,hud_first=False):
                records=(hud+extra) if hud_first else (extra+hud)
                vectors.append((name,records,keep,len(extra) if not hud_first else 0))
            for top in (8,112):
                for left in range(256):
                    add_geometry(f'x-{top}-{left}',[bytes((top,empty,0,left))],0 if 17<=left<56 else 8)
            for left in (16,17,55,56):
                for top in range(256):
                    touches=8<=top<23 or 112<=top<127
                    add_geometry(f'y-{left}-{top}',[bytes((top,empty,0,left))],
                        0 if top in (15,119) or touches and 17<=left<56 else 8)
            for count in range(6):
                for upper,lower in ((count,0),(0,count),(count,count)):
                    for left in (0,16,56,255):
                        extra=[bytes((8,empty,0,left))]*upper+[bytes((112,empty,0,left))]*lower
                        for first in (False,True):
                            add_geometry(f'admit-{upper}-{lower}-{left}-{first}',extra,8 if count<=4 else 0,first)
            for duplicate in (0,4):
                add_geometry(f'duplicate-{duplicate}',[hud[duplicate]],0)
            for name,records,keep,start in vectors:
                stop('m13_test_ready')
                write_memory(emu,'SRAM',0xd9c,b''.join(records)+bytes((240,0,0,0))*(64-len(records)))
                write_memory(emu,'SRAM',addr('m13_test_control'),bytes((0x90,0x1e)))
                write_memory(emu,'SRAM',addr('spy_r13_hud_color_ready'),b'\1')
                write_memory(emu,'SRAM',addr('m13_test_operation'),b'\3')
                stop('m13_test_built')
                actual=emu.memory('SRAM',addr('spy_r13_keep_hud'),1)[0]
                assert actual==keep,(name,'HUD geometry',actual,keep)
                if actual:
                    for h in range(start,start+8):
                        top,_,_,left=records[h]
                        for y in range(top+1,top+9):
                            admitted=[i for i,s in enumerate(records) if s[0]<y<s[0]+9][:8]
                            assert h in admitted,(name,'overlay not admitted',h,y)
                        for i,s in enumerate(records):
                            if start<=i<start+8:continue
                            assert not (max(left,s[3])<min(left+8,s[3]+8) and
                                max(top+1,s[0]+1)<min(top+9,s[0]+9)),(name,'overlay intersects another record')
                geometry.append(dict(name=name,rom_hud_eligible=actual))
            print('PASS HUD geometry/admission',len(geometry),flush=True)
        emu.command('PROFILE CLEAR');emu.command('PROFILE ON')
        guard=bytes([0xa7])*60;write_memory(emu,'SRAM',0xf3c,guard)
        clock_prefix=None
        for f in frames:
            stop('m13_test_ready');write_memory(emu,'SRAM',addr('m13_test_operation'),b'\0');write_memory(emu,'SPIRAM',0x15000,f.get('preflight_video',f['video'])[:2084]);write_memory(emu,'SPIRAM',0x10200,f['cpu'][0x200:0x300]);write_memory(emu,'SRAM',addr('m13_test_control'),bytes(f['cpu'][:2]))
            if f.get('prepared'):
                write_memory(emu,'SRAM',addr('m13_test_operation'),b'\1')
                stop('spy_r13_retain');stop('m13_test_built')
                assert emu.memory('SRAM',addr('m13_test_status'),1)==b'\0','changed frame retained'
                assert emu.memory('SRAM',addr('spy_r13_preflight_ready'),1)==bytes([f['expected_preflight']]),f['name']
                stop('m13_test_ready');write_memory(emu,'SRAM',addr('m13_test_operation'),bytes([0 if f.get('ordinary_entry') else 2]))
                if f.get('preflight_video'):write_memory(emu,'SPIRAM',0x15000,f['video'][:2084])
            else:write_memory(emu,'SRAM',addr('spy_m13_bg_dirty'),bytes([f.get('dirty',1)]))
            retained_bytes=None
            page7_guard=bytes((i*31+len(results)*7)&255 for i in range(32))
            write_memory(emu,'SRAM',0xf1c,page7_guard)
            page4_guard=None
            if f.get('prepared') and f['expected_preflight'] and not f.get('ordinary_entry') and not f['cpu'][0]&32:
                page4_guard=bytes((i*17+len(results)*13)&255 for i in range(64))
                write_memory(emu,'SRAM',0xedc,page4_guard)
            before=stop('spy_r13_render_preflight' if f.get('prepared') and not f.get('ordinary_entry') else 'spy_m13_render');probe={r:(r*73+19)&255 for r in (*range(2,18),28,29)};emu.commands(f'WRITE_REG R{r} {v}' for r,v in probe.items())
            picture_guard=[]
            if f.get('verify_preparation'):
                used=emu.memory('SRAM',addr('spy_m13_count'),1)[0]
                assert used<=60,('unused admission scratch unavailable',used)
                for p,n in ((0x100,used*32),(addr('palette'),226),(addr('palette')+254,2),(addr('vram'),725),(addr('spy_r13_restore'),192)):
                    picture_guard.append((p,emu.memory('SRAM',p,n)))
            if f.get('expected_status')==3:
                after=stop('m13_test_built')
                status=emu.memory('SRAM',addr('m13_test_status'),1)[0]
                assert status==3,(f['name'],status)
                assert all(after['regs'][r]==v for r,v in probe.items()) and after['regs'][1]==0,'rejection ABI'
                assert emu.memory('SRAM',0xf3c,60)==guard,'rejection touched source context'
                results.append(dict(name=f['name'],status=status,unsafe_palette_rejected=True))
                print('PASS palette alias rejection',f['name'],flush=True);continue
            pub=stop('spy_r13_publish_begin')
            if 'expected_bg_update' in f:
                assert emu.memory('SRAM',addr('spy_r13_bg_update'),1)==bytes([f['expected_bg_update']]),(f['name'],'incremental path not used')
            for p,prior in picture_guard:assert emu.memory('SRAM',p,len(prior))==prior,('preparation mutated old picture',f['name'],hex(p))
            gpu=stop('spy_r13_sprites');blit=stop('spy_r13_blit_begin') if f['cpu'][1]&16 else gpu;done=stop('spy_r13_blit_done');after=stop('m13_test_built');status=emu.memory('SRAM',addr('m13_test_status'),1)[0]
            assert status==f.get('expected_status',0),(f['name'],status,{n:list(emu.memory('SRAM',addr(n)&4095,1)) for n in ('spy_r13_hud_color_ready','spy_r13_keep_hud','spy_m13_bg_count','spy_r13_restore_count','spy_r13_free')})
            assert all(after['regs'][r]==v for r,v in probe.items()) and after['regs'][1]==0,'renderer ABI'
            assert emu.memory('SRAM',0xf3c,60)==guard,'source context overwritten'
            assert emu.memory('SRAM',0xf1c,32)==page7_guard,'renderer touched resident page 7'
            if page4_guard is not None:assert emu.memory('SRAM',0xedc,64)==page4_guard,'warm short masks touched resident page 4'
            if status:
                for symbol,value in f.get('expected_bounds',{}).items():
                    actual_bound=emu.memory('SRAM',addr(symbol),1)[0]
                    assert actual_bound==value,(f['name'],symbol,actual_bound,value)
                results.append(dict(name=f['name'],status=status,explicit_capacity_failure=True));print('PASS safe capacity failure',flush=True);continue
            native=emu.memory('SRAM',0x100,3228);lut=native[2048:2304];vram=bytearray(native[2304:2304+725]);count=emu.memory('SRAM',addr('spy_r13_restore_count'),1)[0];prefix=emu.memory('SRAM',addr('spy_m13_bg_count'),1)[0];restore=emu.memory('SRAM',addr('spy_r13_restore'),count*3)
            if f.get('clock_seed'):clock_prefix=prefix
            if f.get('expected_bg_update')==2:assert prefix==clock_prefix,(f['name'],'clock job allocated RAM patterns')
            if 'expected_background_tiles' in f:assert prefix==f['expected_background_tiles'],(f['name'],prefix)
            assert all(v<=224 or v==254 for v in native[:(prefix+count-emu.memory('SRAM',addr('spy_r13_keep_hud'),1)[0])*32]),'pixel indexes borrowed palette scratch'
            from ram13_pixels import decode
            actual=decode(native,restore,prefix,addr('vram'),emu.memory('SRAM',addr('spy_r13_band_live')&4095,2))
            ppu=bytearray(16384);ppu[0x2000:0x2800]=f['video'][:2048];ppu[0x2800:0x3000]=ppu[0x2000:0x2800];ppu[0x3f00:0x3f20]=f['video'][2048:2080]
            expected=b''.join(bytes(dac(NES_REFERENCE_RGB[c&(48 if f['cpu'][1]&1 else 63)]) for c in reference_line(tiles,f['cpu'],ppu,y)[3][16:240]) for y in lines)+bytes(224*4)
            if actual!=expected:
                diff=[(j//224,j%224,x,y) for j,(x,y) in enumerate(zip(actual,expected)) if x!=y]
                write_if_changed(d/'failure.json',json.dumps(dict(name=f['name'],differences=diff[:200],count=count,prefix=prefix,vram=list(vram),restore=list(restore)),indent=2)+'\n')
                raise AssertionError((f['name'],'pixel differences',len(diff),diff[:10]))
            row=dict(name=f['name'],total_clocks=after['cycle']-before['cycle'],publication_clocks=after['cycle']-pub['cycle'],admission_clocks=blit['cycle']-gpu['cycle'],blit_clocks=done['cycle']-blit['cycle'],sprite_tiles=count,background_tiles=prefix,pixels=len(actual));results.append(row);print('PASS',row,flush=True)
            if f.get('dirty')==2:row['incremental_clock_update']=True
            if picture_guard:
                assert row['admission_clocks']<1000,'exact admission remained inside publication'
                row['old_picture_preserved_during_preparation']=True
            row['rom_hud_tiles']=emu.memory('SRAM',addr('spy_r13_keep_hud'),1)[0]
            row['sprite_ram_tiles']=count-row['rom_hud_tiles']
            row['total_ram_tiles']=prefix+row['sprite_ram_tiles']
            row['resident_page7_preserved']=True
            row['resident_page4_upper_preserved']=page4_guard is not None
            if f.get('prepared'):row['prepared_palette_reused']=bool(f['expected_preflight']) and not f.get('ordinary_entry')
            assert emu.memory('SRAM',addr('spy_r13_preflight_ready'),1)==b'\0','preflight result not consumed'
            # Preflight is allowed to borrow only its AVR stack. Verify an
            # authoritative native game cache survives success and rejection.
            cache_guard=bytes((i*73+19)&255 for i in range(416))
            stop('m13_test_ready');write_memory(emu,'SRAM',0xd9c,cache_guard)
            write_memory(emu,'SRAM',addr('m13_test_operation'),b'\1')
            before=stop('spy_r13_retain');after=stop('m13_test_built')
            assert emu.memory('SRAM',addr('m13_test_status'),1)==b'\1'
            assert emu.memory('SRAM',0xd9c,416)==cache_guard,'retained frame borrowed game cache'
            assert emu.memory('SRAM',0x100,3228)==native,'retained frame changed picture/cache'
            row.update(warm_total_clocks=after['cycle']-before['cycle'],warm_publication_clocks=0,unchanged_picture_retained=True,game_cache_preserved=True)
            for address in (0x10201,0x15801):
                original=emu.memory('SPIRAM',address,1)
                write_memory(emu,'SPIRAM',address,bytes([original[0]^1]))
                stop('m13_test_ready');stop('spy_r13_retain');stop('m13_test_built')
                assert emu.memory('SRAM',addr('m13_test_status'),1)==b'\0','changed source retained'
                assert emu.memory('SRAM',0xd9c,416)==cache_guard,'preflight rejection changed game cache'
                assert emu.memory('SRAM',0x100,3228)==native,'preflight rejection changed picture'
                write_memory(emu,'SPIRAM',address,original)
            print('RETAIN',row['warm_total_clocks'],'native cache preserved',flush=True)
        write_memory(emu,'SRAM',addr('m13_test_operation'),b'\0')
        if not a.no_beam:
            write_memory(emu,'SRAM',addr('m13_test_show'),b'\1');emu.command('VIDEO_BEAM ENABLE');stop('m13_test_visible');prior=None;beam_rows=[]
            for y in range(196):
                emu.command(f'RASTER_BREAK SET {y+31} 1800');emu.wait();beam=emu.command('VIDEO_BEAM READ 0 1820');pixels=bytes(beam['pixels']);expanded=bytes(v for v in expected[y*224:(y+1)*224] for _ in range(6))
                if pixels[331:1675]!=expanded:
                    write_if_changed(d/'beam-failure.json',json.dumps(dict(y=y,beam=pixels.hex(),expected=expanded.hex(),state=emu.command('READ_REGS')),indent=2)+'\n')
                assert pixels[331:1675]==expanded,('beam pixels',y,[(i,x,z) for i,(x,z) in enumerate(zip(pixels[331:1675],expanded)) if x!=z][:5])
                assert pixels[1675:1800]==bytes(125),('beam guard',y)
                if prior is not None:assert beam['line_start_abs']-prior==1820,('line cadence',y,beam['line_start_abs']-prior)
                prior=beam['line_start_abs'];beam_rows.append(prior)
            emu.command('RASTER_BREAK CLEAR');print('PASS beam',len(beam_rows),flush=True)
        emu.command('PROFILE OFF')
        profile=[]
        for lo in range(0,32768,128):
            profile.extend(s for s in emu.command(f'READ_PROFILE {lo} 128')['samples'] if s['hits'])
        write_if_changed(d/'profile.json',json.dumps(profile)+'\n')
        assert emu.memory('SPIRAM',0,len(payload))==payload,'immutable asset mutation'
    for path in (Path(__file__),ROOT/'tools/ram13_pixels.py',ROOT/'tools/generate_ram13.py',ROOT/'tools/check_sparse.py',ROOT/'tools/mux_native_inputs.py',ROOT/'tools/split_palette_probe.py',ROOT/'tools/metasprites.py',ROOT/'data/mode13/raster.ld'):
        inputs[str(path.resolve())]=sha256(path.read_bytes()).hexdigest()
    write_if_changed(d/'report.json',json.dumps(dict(passed=True,sources=inputs,width=224,height=196,source_x=[16,240],source_y_bands=[[16,112],[120,216]],pixel_scale=[1,1],rom_sha256=romhash,elf_sha256=sha256(elf.read_bytes()).hexdigest(),uze_sha256=sha256(elf.with_suffix('.uze').read_bytes()).hexdigest(),results=results,hud_geometry_cases=len(geometry),hud_geometry=geometry,chr_dictionary_rows=chr_dictionary_rows,beam_checked=not a.no_beam,full_speed_qualified=False,tas_qualified=False),indent=2)+'\n')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True);p.add_argument('--emulator',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--reference',default=str(ROOT/'data/reference'));p.add_argument('--limit',type=int);p.add_argument('--case');p.add_argument('--no-beam',action='store_true');p.add_argument('--jobs',action='store_true');main(p.parse_args())
