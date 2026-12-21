"""Real IRQ/VSYNC timing for the 256K word renderer and native viewport.

Uses audited room blobs staged by the host (BL5 is checked separately).
The native viewport builder and scanline assembly produce the picture.
This is a renderer fixture, not the playable game.
"""
import os,hashlib,json,struct,subprocess,zlib,sys
from emulator_calls import Calls,ROOT,OUT as FIRMWARE
from full_color_word_assets import OUT as ASSETS,LAYOUT as L,INDEX
from full_color_fixture import preserve_logo
from full_color_word_checks import check_encoder,check_monsters,paint_overlay,check_floor_pairs,camera_window,check_live_repair,check_patch_masks,check_restore_masks,check_physical_rows,check_row_keys

OUT=ROOT/'build/full-color-256k/word-kernel-probe'
VISIBLE_ONLY='--visible-copy' in sys.argv
if VISIBLE_ONLY:OUT=OUT/'visible-copy'
if '--actor-c-reference' in sys.argv:OUT=OUT/'c-reference'


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    original=(FIRMWARE/'GAUNT128.UZE').read_bytes();symbols=(FIRMWARE/'Gauntlet.sym').read_text()
    sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    def avr(*args):return subprocess.check_output((['wsl','--exec'] if os.name=='nt' else [])+list(args),cwd=ROOT,text=True)
    stem=OUT.relative_to(ROOT).as_posix()+'/'
    raster_objects=[]
    for source in ('word-frame','word-stream-line','hud-line'):
        obj=stem+source+'.o'
        avr('avr-gcc','-mmcu=atmega644','-Os','-c','-Wa,-L','-include','fixed-raster-calls.h',
            '-DFC_WORD_KERNEL_FRAME=1','-DFC_WORD_SCROLL=1','-DFC_WORD_HSYNC=1',
            f'experiments/full-color/{source}.S','-o',obj)
        raster_objects.append(obj)
    avr('avr-gcc','-mmcu=atmega644','-Os','-c','-include','fixed-raster-calls.h',
        '-DGAUNTLET_COLOR_WORDS=1','-DNesCache=NativeNesCache','nes-cache.S','-o',stem+'nes-cache.o')
    actor_palette=json.loads((ROOT/'build/full-color-256k/assets.json').read_text())['palette']
    imports={k:sym[k] for k in ('SpiRamReadInto','SpiRamWriteFrom','SpiRamReadU8','SpiRamWriteU8','s240_cache','NesCachePair','memcpy_P','memset')}
    imports.update({a:sym[b] for a,b in {'fc_word_address':'s240_address','fc_word_row':'s240_stride_lo',
        'fc_word_fine':'s240_fine','fc_sync_flags':'sync_flags','fc_hsync_pulse':'hsync_pulse',
        'fc_word_hsync_spi':'s240_hsync_spi'}.items()})
    avr('avr-gcc','-mmcu=atmega644','-Os','-nostdlib','-nostartfiles','-Wa,-L','-Wl,-Ttext=0xa000','-Wl,--relax',
        '-DFC_WORD_ACTOR_C_REFERENCE='+str(int('--actor-c-reference' in sys.argv)),
        '-Wl,-e,fc_frame_entry','-DFC_WORD_KERNEL_FRAME=1','-DFC_WORD_SCROLL=1','-DFC_WORD_HSYNC=1',
        f'-Wl,--section-start=.data=0x{sym["nes_cache_prefix"]:x}',
        *(f'-Wl,--defsym,{k}={v}' for k,v in imports.items()),
        *raster_objects,
        'experiments/full-color/word-lut-load.S','experiments/full-color/word-tile-write.S','experiments/full-color/word-view.c',
        'experiments/full-color/word-compose.c','experiments/full-color/word-actor.c',
        'experiments/full-color/word-row-keys.S','experiments/full-color/word-row-io.S','experiments/full-color/word-merge.S',
        'experiments/full-color/word-find.S','experiments/full-color/word-colors.S',
        'experiments/full-color/word-encode.S',
        'experiments/full-color/word-dirty.c','experiments/full-color/word-restore-rows.S','experiments/full-color/word-restore-mask.S','experiments/full-color/word-blend-keys.S',
        'experiments/full-color/word-monsters.S','experiments/full-color/word-patch-masks.S',
        'experiments/full-color/word-actor-blit.S',
        'experiments/full-color/word-actor-floor.S','experiments/full-color/word-occupied-pair.S',
        'experiments/full-color/word-nes-cache.S',stem+'nes-cache.o',
        (ASSETS/'palette.S').relative_to(ROOT).as_posix(),
        '-lgcc','-o',stem+'raster.elf')
    avr('avr-objcopy','-O','binary',stem+'raster.elf',stem+'raster.bin');linked=avr('avr-nm',stem+'raster.elf')
    ls={v[2]:int(v[0],16) for line in linked.splitlines() if len(v:=line.split())==3}
    code=(OUT/'raster.bin').read_bytes();assert all(not 0xa000<=v<0xa000+len(code) for v in imports.values())
    source=f'''#include <avr/io.h>
.section .text
    jmp _start
.org 0x100
.global _start,LoadWorld,__bss_end,word_start,word_idle,word_gate,probe_prefix_end,fc_probe_logo
.set __bss_end,{sym['__bss_end']}
_start:
    cli
    clr r1
    ldi r16,hi8(RAMEND-4)
    out _SFR_IO_ADDR(SPH),r16
    ldi r16,lo8(RAMEND-4)
    out _SFR_IO_ADDR(SPL),r16
LoadWorld:
    ret
word_start:
    ldi r16,9
    sts _SFR_MEM_ADDR(TCCR1B),r16
    ldi r16,2
    sts _SFR_MEM_ADDR(TIMSK1),r16
    sei
word_idle:
    rcall word_gate
    rjmp word_idle
word_gate:
fc_probe_logo:
    ret
probe_prefix_end:
.org {sym['sub_video_mode14']}
    jmp {ls['fc_frame_entry']}
'''
    (OUT/'probe.S').write_text(source)
    avr('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles','-Wl,-Ttext=0','-Wl,-e,_start',stem+'probe.S','-o',stem+'probe.elf')
    avr('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin');prefix=avr('avr-nm',stem+'probe.elf')
    ps={v[2]:int(v[0],16) for line in prefix.splitlines() if len(v:=line.split())==3}
    rom=bytearray(original);binary=(OUT/'probe.bin').read_bytes()
    for lo,hi in ((0,4),(0x100,ps['probe_prefix_end']),(sym['sub_video_mode14'],sym['sub_video_mode14']+4)):
        rom[512+lo:512+hi]=binary[lo:hi]
    rom[512+0xa000:512+0xa000+len(code)]=code;preserve_logo(rom,original,sym,ps['fc_probe_logo'])
    size=struct.unpack_from('<I',rom,8)[0];struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
    (OUT/'GAUNT128.UZE').write_bytes(rom)
    omitted=('BootFsAvailable','gauntlet_frontend_skip','gauntlet_boot_ready')
    (OUT/'Gauntlet.sym').write_text('\n'.join(line for line in symbols.splitlines() if not any(n in line for n in omitted))+'\n'+linked+'\n'+prefix)
    catalog=(ASSETS/'FCLEVEL.DAT').read_bytes();scenes={}
    for n in range(354):
        level,variant,crc,at,length=INDEX.unpack_from(catalog,16+n*INDEX.size)
        if variant==0:scenes[level]=catalog[at+12:at+length]
    cases=[];compositions=[];fast_actors=[];moves=[];restorations=[];monster_frames=[];culled=[];pair_checks=0;allocator=None;atlas=(ROOT/'build/full-color-256k/ATLAS4.DAT').read_bytes()
    with Calls(OUT,OUT/'emulator',resident_bootloader=False,spiram_pages_mode=4) as c:
        c.write('SPIRAM',131072,atlas)
        def run(name):
            c.api.command(f'RUN_TO {c.sym[name]//2}');c.api.wait();return c.api.command('READ_REGS')
        def timer():return int.from_bytes(c.api.memory('IO',0x84,2),'little')
        for index,(level,x,y) in enumerate(((9,151,223),(37,503,223),(98,0,0),
                                          (98,248,216),(98,504,216),(98,0,0))):
            if index:run('word_gate')
            c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
            assert c.call('SpiRamInitGetSize')[0]==4
            c.write('SPIRAM',L['FC_WORD_SCENE_BASE'],scenes[level]);c.call('FullColorWordLutLoad')
            _,view_cycles=c.call('FullColorWordViewBuild',[(24,x,2),(22,y,2)])
            # Compose actual unaligned, overlapping atlas pixels over native
            # walls/items/floor. The hash and dynamic LUT are built by AVR C.
            pages=(1,2,3,4,6,7,8,9,10,11,12,13)
            if level==98 and allocator is None:allocator=check_encoder(c,scenes[level],L,pages)
            def decoded_view():
                stream=c.api.memory('SPIRAM',16384,37800)
                tables={page:c.api.memory('SRAM',page*256,256) for page in pages}
                result=bytearray()
                for at in range(0,len(stream),3):
                    page,left,right=stream[at:at+3]
                    result.extend(tables[page>>4][left:left+4]+tables[page&15][right:right+4])
                return result
            expected=decoded_view();background=expected.copy();context=0x5f1
            c.write('SRAM',context,struct.pack('<HHHHHBBBBH',x,y,0,0,0,scenes[level][L['FC_WORD_INFO_OFFSET']],0,32 if VISIBLE_ONLY else 0,0,0))
            c.call('FullColorWordComposeReset',[(24,context,2)])
            c.call('FullColorWordFrameInit')
            if not index:
                physical_row_checks=check_physical_rows(c)
                row_key_checks=check_row_keys(c)
                pair_checks=check_floor_pairs(c,L)
                live_repairs=check_live_repair(c,L,context,pages)
                patch_mask_checks=check_patch_masks(c)
                restore_mask_checks=check_restore_masks(c,L)
            # A culled object must not fetch its source art into page five.
            for ox,oy in ((((x>>3)+40)*8&511,min(y+40,464)),
                          ((x+20)&511,(y>>3)*8+200),((x+20)&511,65520)):
                sentinel=bytes([165])*128;c.write('SRAM',0x500,sentinel)
                palette_before=c.api.memory('SRAM',0x580,16)
                status,cycles=c.call('FullColorWordOverlay',[(24,ox,2),(22,oy,2),(20,516,2),(18,context,2)])
                assert not status and c.api.memory('SRAM',0x500,128)==sentinel,('Offscreen atlas fetch',x,y,ox,oy)
                assert c.api.memory('SRAM',0x580,16)==palette_before
                culled.append(dict(level=level+1,x=ox,y=oy,cycles=cycles))
            info=scenes[level][L['FC_WORD_INFO_OFFSET']:L['FC_WORD_INFO_OFFSET']+6]
            floor=info[2];mask=int.from_bytes(info[4:6],'little')
            kind=next(kind for kind in range(18,27) if mask&(1<<(kind-18)))
            point=next(((wx,wy) for dy in range(24) for dx in range(31)
                if (wy:=(y>>3)+dy)<59 and (wx:=((x>>3)+dx)&63)>=0
                and all(scenes[level][(wy+(q>>1))*64+((wx+(q&1))&63)]==floor for q in range(4))),None)
            if point:
                from full_color_words import ACTOR_STARTS
                tx,ty=point
                clean=expected.copy()
                for pose in (0,7,15):
                    if pose:
                        c.call('FullColorWordFrameRestore',[(24,context,2)])
                        assert decoded_view()==background,'Floor-actor restoration'
                    status,actor_cycles=c.call('FullColorWordActorFloor',[(24,tx,1),(22,ty,1),(20,kind,1),(18,pose,1),(16,context,2)])
                    assert status==0,('Floor actor',level,kind,pose,status)
                    expected=clean.copy();frame=ACTOR_STARTS[kind]+pose
                    for sy in range(16):
                        for sx in range(16):
                            byte=atlas[frame*128+sy*8+sx//2];alpha=byte&15 if sx&1 else byte>>4
                            if not alpha:continue
                            px=(tx*8+sx)&255;py=(ty*8+sy)%200
                            expected[py*504+px]=actor_palette[alpha]
                            if px<248:expected[py*504+px+256]=actor_palette[alpha]
                    actual=decoded_view()
                    assert (camera_window(actual,x)==camera_window(expected,x) if VISIBLE_ONLY else actual==expected),('Prebaked actor pixels',level,kind,pose)
                    fast_actors.append(dict(level=level+1,kind=kind,pose=pose,cycles=actor_cycles))
                before=c.api.memory('SPIRAM',16384,37800)
                occupied_status,_=c.call('FullColorWordActorFloor',[(24,tx,1),(22,ty,1),(20,kind,1),(18,0,1),(16,context,2)])
                assert occupied_status==2 and c.api.memory('SPIRAM',16384,37800)==before,'Occupied fast path must fall back'
            if index<3:
                samples=check_monsters(c,scenes[level],L,x,y,context,atlas,actor_palette,decoded_view,background,point,VISIBLE_ONLY)
                monster_frames.extend(dict(level=level+1,**sample) for sample in samples)
                expected=background.copy()
            positions=[((x+61)&511,min(y+41,464),516),((x+74)&511,min(y+47,463),405),
                       ((x+63)&511,min(y+51,462),25)]
            positions += [((x+9+n*29)&511,min(y+8+n*21,464),169+n%4) for n in range(6)]
            if index in (3,4):
                # Physical tile31 and row199 both wrap while the sprite
                # remains visible. These use the other two hero families.
                positions=[((x+7)&511,399,433),((x+10)&511,395,470)]
            elif index==5:
                # Crop opposite horizontal viewport edges and the last
                # coarse row without overwriting their aliased cells.
                positions=[(503,193,433),(247,193,470),(65533,65532,169)]
            for ox,oy,frame in positions:
                profiling='--profile-compose' in sys.argv and index==0 and not compositions
                if profiling:c.api.commands(['PROFILE CLEAR','PROFILE ON'])
                status,compose_cycles=c.call('FullColorWordOverlay',[(24,ox,2),(22,oy,2),(20,frame,2),(18,context,2)])
                if profiling:
                    c.api.command('PROFILE OFF');profile=[]
                    for base in range(0,32768,512):
                        for block in c.api.commands([f'READ_PROFILE {pc} 64' for pc in range(base,base+512,64)]):
                            profile.extend(block['samples'])
                    assert [s['pc'] for s in profile]==list(range(32768))
                    (OUT/'compose-profile.json').write_text(json.dumps(profile))
                assert status==0,('Compositor',level,ox,oy,frame,status,c.api.memory('SRAM',context,13).hex())
                paint_overlay(expected,atlas,actor_palette,x,y,ox,oy,frame)
                actual=decoded_view()
                assert (camera_window(actual,x)==camera_window(expected,x) if VISIBLE_ONLY else actual==expected),('Transparent composition pixel mismatch',level,frame,
                    [(i%504,i//504,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b][:16],
                    c.api.memory('SRAM',context,13).hex())
                count=int.from_bytes(c.api.memory('SRAM',context+4,2),'little')
                compositions.append(dict(level=level+1,x=ox,y=oy,frame=frame,cycles=compose_cycles,dynamic_words=count))
            mutation=None
            if index==0:
                # A pickup/door/generator update changes the clean grid while
                # its cell is covered. Restoration must use the new tile.
                dirty=c.api.memory('SPIRAM',L['FC_WORD_DIRTY_BASE'],100)
                cell=next(n for n in range(800) if dirty[n//8]&(1<<(n&7)))
                py,px=divmod(cell,32)
                wx=next(n for n in (px,px+32) if ((n-(x>>3))&63)<32)
                wy=next(n for n in range(py,85,25) if 0<=n-(y>>3)<25)
                old=scenes[level][min(wy,59)*64+wx]
                new=(old+1)%scenes[level][L['FC_WORD_INFO_OFFSET']+1]
                mutation=(px,py,wx,wy,old)
                c.write('SPIRAM',L['FC_WORD_SCENE_BASE']+min(wy,59)*64+wx,bytes([new]))
                original_background=background.copy()
                raw_at=L['FC_WORD_RAW_OFFSET']+new*32;palette=scenes[level][3840:3856]
                raw=scenes[level][raw_at:raw_at+32]
                pixels=bytes(palette[n] for byte in raw for n in (byte>>4,byte&15))
                for dy in range(8):
                    for dx in range(8):
                        at=(py*8+dy)*504+px*8+dx
                        background[at]=pixels[dy*8+dx]
                        if px<31:background[at+256]=pixels[dy*8+dx]
            _,restore_cycles=c.call('FullColorWordFrameRestore',[(24,context,2)])
            assert decoded_view()==background,'Dynamic foreground restoration'
            assert c.api.memory('SPIRAM',L['FC_WORD_DIRTY_BASE'],100)==bytes(100)
            if mutation:
                px,py,wx,wy,old=mutation
                c.write('SPIRAM',L['FC_WORD_SCENE_BASE']+min(wy,59)*64+wx,bytes([old]))
                c.call('FullColorWordTileWrite',[(24,px,1),(22,py,1),(20,old,1)])
                assert decoded_view()==original_background
                background=original_background
            restorations.append(dict(level=level+1,x=x,y=y,cycles=restore_cycles))
            tables_before={page:c.api.memory('SRAM',page*256,256) for page in pages}
            lut=c.api.memory('SPIRAM',L['FC_WORD_SCENE_BASE']+L['FC_WORD_LUT_OFFSET'],3072)
            for n,page in enumerate(pages):
                if page>=6:assert tables_before[page][136:200]==lut[n*256+136:n*256+200]
            # Simulate the simulator's cache ownership, then restore exactly
            # its eight borrowed bands from the updated SPI dictionary.
            for page in range(6,14):c.write('SRAM',page*256+136,bytes([165])*64)
            # The regular simulator load must not retain DAC pixels as NES
            # state even when the preceding low-color cache prefix was zero.
            nes=bytes((n*37+19)&255 for n in range(2048));c.write('SPIRAM',97088,nes)
            c.put('nes_cache_prefix',0)
            c.call('NesCache',[(24,2,1)])
            for offset,count,page in ((0x380,64,6),(0x3c0,64,7),(0,56,8),
                                      (0x100,32,9),(0x500,64,10),(0x540,64,11),(0x600,64,12),(0x640,64,13)):
                wanted=(nes[:8]+nes[0x60:0x88]+nes[0xc0:0xc8]) if page==8 else nes[offset:offset+count]
                assert c.api.memory('SRAM',page*256+136,count)==wanted,('NES full-cache load',page)
            _,repair_cycles=c.call('FullColorWordLutRepair')
            for page in pages:assert c.api.memory('SRAM',page*256,256)==tables_before[page]
            if level==37:
                # Clear dynamically inserted keys only after restoring all
                # old foreground pixels. Exercise both camera seam directions.
                c.call('FullColorWordViewBuild',[(24,x,2),(22,y,2)])
                c.call('FullColorWordComposeReset',[(24,context,2)])
                cleared=c.api.memory('SPIRAM',L['FC_WORD_SCENE_BASE']+L['FC_WORD_HASH_OFFSET'],8192)
                original_hash=scenes[level][L['FC_WORD_HASH_OFFSET']:L['FC_WORD_HASH_OFFSET']+8192]
                for at in range(0,8192,4):
                    if original_hash[at+2]==255:
                        generation=c.api.memory('SRAM',context+13,1)[0]
                        assert cleared[at+2]==255 or cleared[at+2]&240!=generation
                    else:assert cleared[at:at+4]==original_hash[at:at+4]
                for mx,my in ((0,0),(8,0),(16,0),(16,8),(16,16),(16,8),(16,0),(8,8),(0,0),
                              (504,0),(496,0),(504,0),(0,0),
                              (248,192),(256,192),(248,192),(240,192),
                              (0,472),(8,472),(0,472),(7,471),(8,464),(511,471),(503,479),(151,223),(x,y)):
                    _,move_cycles=c.call('FullColorWordViewMove',[(24,mx,2),(22,my,2),(20,context,2)])
                    incremental=c.api.memory('SPIRAM',16384,37800)
                    c.call('FullColorWordViewBuild',[(24,mx,2),(22,my,2)])
                    assert c.api.memory('SPIRAM',16384,37800)==incremental,('Incremental camera',mx,my)
                    moves.append(dict(x=mx,y=my,cycles=move_cycles))
                    if (mx,my)==(503,479):
                        # All 800 cells, full-width runs and clamped bottom
                        # guards. This also exercises the last mirrored column.
                        c.write('SPIRAM',16384,bytes([165])*37800)
                        c.write('SPIRAM',L['FC_WORD_DIRTY_BASE'],bytes([255])*100)
                        _,full_restore_cycles=c.call('FullColorWordFrameRestore',[(24,context,2)])
                        assert c.api.memory('SPIRAM',16384,37800)==incremental,'Full dirty viewport restoration'
                        assert c.api.memory('SPIRAM',L['FC_WORD_DIRTY_BASE'],100)==bytes(100)
                        restorations.append(dict(level=level+1,x=mx,y=my,cells=800,cycles=full_restore_cycles))
            c.write('SRAM',0x501,bytes((n*17)&255 for n in range(240)))
            for name,value in {'SpeechEnabled':0,'link_rx_large':0,'link_rx_head':0,'link_tx_left':0,
                'sync_phase':0,'sync_pulse':18,'sync_flags':0,'first_render_line':36,'render_lines_count':192,
                'ApuPulse1Amp':0,'ApuPulse2Amp':0,'ApuTriAmp':0,'ApuNoiseAmp':0}.items():c.put(name,value)
            for name in ('pre_vsync_user_callback','post_vsync_user_callback','vsync_counter'):c.put(name,0,2)
            io=['WRITE_MEM IO 76 80','WRITE_MEM IO 77 1','WRITE_MEM IO 33 16','WRITE_MEM IO 128 0',
                'WRITE_MEM IO 136 27 7','WRITE_MEM IO 132 0 0','WRITE_MEM IO 54 7',
                'WRITE_MEM IO 39 255','WRITE_MEM IO 36 1','WRITE_MEM IO 34 16']
            for at in range(0,len(io),8):c.api.commands(io[at:at+8])
            c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
            c.write('SRAM',c.sp+1,(c.sym['word_start']//2).to_bytes(2,'big'))
            c.api.command('STEP_INTO');idle=run('word_idle');entry=run('fc_frame_entry');entry_timer=timer()
            first=run('hsync_pulse');first_timer=timer()
            c.api.command('STEP_INTO');second=run('hsync_pulse');assert second['cycle']-first['cycle']==1820
            run('fc_frame_exit');returned=run('word_idle')
            assert returned['sp']==idle['sp'] and returned['regs'][1]==0
            assert all(returned['regs'][r]==idle['regs'][r] for r in (*range(2,18),28,29))
            next_entry=run('fc_frame_entry');period=next_entry['cycle']-entry['cycle']
            assert period==476840,('field period',period,entry_timer,first_timer)
            assert first_timer==47,('first HSYNC phase',first_timer)
            run('fc_frame_exit');run('word_idle');run('fc_frame_entry')
            if level==9:
                c.api.frames(2)
                c.api.screenshot(OUT/'level10-background.bmp')
            cases.append(dict(level=level+1,x=x,y=y,view_cycles=view_cycles,entry_timer=entry_timer,
                first_hsync_timer=first_timer,field_cycles=period,lut_repair_cycles=repair_cycles))
    assert (FIRMWARE/'GAUNT128.UZE').read_bytes()==original
    result=dict(passed=True,code_bytes=len(code),cases=cases,compositions=compositions,fast_actors=fast_actors,camera_moves=moves,restorations=restorations,monster_frames=monster_frames,allocator=allocator,
        paired_occupancy_checks=pair_checks,offscreen_culls=culled,actor_c_reference='--actor-c-reference' in sys.argv,
        visible_copy_only=VISIBLE_ONLY,
        live_lut_repairs=live_repairs,
        patch_mask_checks=patch_mask_checks,
        restore_mask_checks=restore_mask_checks,
        physical_row_checks=physical_row_checks,
        row_key_checks=row_key_checks,
        minimum_stack_guard=c.minimum_guard,static_sram_added=0,
        normal_sha256=hashlib.sha256(original).hexdigest(),debugger_scene_staging=True,linker_relaxation=True,sealed_raster_calls=True,
        scope='Real IRQ/VSYNC, native viewport, alpha composition, dirty restoration and 128-slot actor-plane rendering; game-loop integration pending')
    (OUT/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))


if __name__=='__main__':main()
