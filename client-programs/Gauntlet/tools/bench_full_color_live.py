"""Live native-record full-color traversal through real kernel fields.

Host stages initial assets/records and changes records between updates. AVR
does traversal, projection, admission and composition; no game simulation or
network session. Uses the same existing CUzeBox executable.
"""
import argparse,hashlib,json,struct,subprocess,zlib
from pathlib import Path
import numpy as np
from emulator_calls import Calls
from full_color_fixture import preserve_logo
from full_color_recolor import live_scene
from full_color_live_assets import build_live_assets
from full_color_spi_layout import VALUES as LAYOUT
from audit_color_cache import compose,tiles_in_view

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/full-color-256k/live-probe'


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--capture',action='store_true',help='Capture twelve live monsters without replacing benchmark results')
    parser.add_argument('--recolor-terrain',action='store_true')
    parser.add_argument('--texture-terrain',action='store_true')
    options=parser.parse_args()
    global OUT
    if options.recolor_terrain:OUT=ROOT/'build/full-color-256k/live-recolor-probe'
    assert not(options.texture_terrain and options.recolor_terrain)
    if options.texture_terrain:OUT=ROOT/'build/full-color-256k/live-texture-probe'
    OUT.mkdir(parents=True,exist_ok=True)
    original=(ROOT/'default/GAUNT128.UZE').read_bytes()
    symbols=(ROOT/'default/Gauntlet.sym').read_text()
    sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    module=ROOT/('build/full-color-256k/renderer-texture' if options.texture_terrain else 'build/full-color-256k/renderer-recolor' if options.recolor_terrain else 'build/full-color-256k/renderer-live')
    linked=(module/'renderer.sym').read_text()
    ls={v[2]:int(v[0],16) for line in linked.splitlines() if len(v:=line.split())==3}
    source=f'''#include <avr/io.h>
.section .text
    jmp _start
.org 0x100
.global _start,LoadWorld,__bss_end,probe_start,probe_idle,probe_done,probe_prefix_end,fc_probe_logo
.set __bss_end,0x800e00
_start:
    cli
    clr r1
    ldi r16,hi8(RAMEND-4)
    out _SFR_IO_ADDR(SPH),r16
    ldi r16,lo8(RAMEND-4)
    out _SFR_IO_ADDR(SPL),r16
LoadWorld:
    ret
probe_start:
    call {ls['FullColorSceneInit']}
    ldi r16,9
    sts _SFR_MEM_ADDR(TCCR1B),r16
    ldi r16,2
    sts _SFR_MEM_ADDR(TIMSK1),r16
    sei
probe_idle:
    lds r24,{sym['sync_flags']}
    sbrs r24,0
    rjmp probe_idle
    andi r24,254
    sts {sym['sync_flags']},r24
    call {ls['DrawPlayerView']}
probe_done:
    rjmp probe_idle
fc_probe_logo:
    ret
probe_prefix_end:
.org {sym['sub_video_mode14']}
    jmp {ls['FullColorRender']}
'''
    (OUT/'probe.S').write_text(source)
    def avr(*args):return subprocess.check_output(['wsl','--exec',*args],cwd=ROOT,text=True)
    stem=OUT.relative_to(ROOT).as_posix()+'/'
    avr('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles','-Wl,-Ttext=0','-Wl,-e,_start',stem+'probe.S','-o',stem+'probe.elf')
    avr('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin')
    probe_symbols=avr('avr-nm',stem+'probe.elf')
    ps={v[2]:int(v[0],16) for line in probe_symbols.splitlines() if len(v:=line.split())==3}
    binary=(OUT/'probe.bin').read_bytes();rom=bytearray(original)
    for lo,hi in ((0,4),(0x100,ps['probe_prefix_end']),(sym['sub_video_mode14'],sym['sub_video_mode14']+4)):
        rom[512+lo:512+hi]=binary[lo:hi]
    code=(module/'renderer.bin').read_bytes()
    assert ls['fc_terrain']+len(code)<sym['ReadButtons']
    rom[512+ls['fc_terrain']:512+ls['fc_terrain']+len(code)]=code
    preserve_logo(rom,original,sym,ps['fc_probe_logo'])
    size=struct.unpack_from('<I',rom,8)[0];struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
    (OUT/'GAUNT128.UZE').write_bytes(rom)
    omitted=('BootFsAvailable','gauntlet_frontend_skip','gauntlet_boot_ready')
    (OUT/'Gauntlet.sym').write_text('\n'.join(line for line in symbols.splitlines() if not any(n in line for n in omitted))+'\n'+probe_symbols+'\n'+linked)
    scene=live_scene(recolor=options.recolor_terrain,texture=options.texture_terrain)
    assets=build_live_assets(scene)
    atlas=(ROOT/'build/full-color-256k/ATLAS4.DAT').read_bytes()
    palette=json.loads((ROOT/'build/full-color-256k/assets.json').read_text())['palette']
    base=np.frombuffer(b''.join(scene['flash_tiles'][index-64] for index in assets['grid']),dtype=np.uint8).reshape(60,64,8,8).transpose(0,2,1,3).reshape(480,512).copy()
    cx,cy=[v//8 for v in scene['camera']];used=set();spots=[]
    for row in range(2,21):
        for col in range(2,28):
            cells={(cy+row+y)*64+((cx+col+x)&63) for y in range(3) for x in range(3)}
            if not cells&used and all(assets['grid'][i]==64+assets['floor_index'] for i in cells):
                spots.append((cx+col,cy+row));used.update(cells)
    assert len(spots)>=14
    reports=[];covered_frames=set()
    admission_cases=[]
    for count in ((12,) if options.capture else (0,4,8,12)):
        with Calls(OUT,OUT/f'emulator-{count}',resident_bootloader=False,spiram_pages_mode=4) as c:
            def run(name):
                c.api.command(f'RUN_TO {c.sym[name]//2}');c.api.wait();return c.api.command('READ_REGS')
            def get(name,n=1):return int.from_bytes(c.api.memory('SRAM',c.sym[name],n),'little')
            expected=bytearray((i*19+(i>>8)+71)&255 for i in range(262144))
            c.write('SPIRAM',0,expected)
            def stage(address,data):
                c.write('SPIRAM',address,data);expected[address:address+len(data)]=data
            stage(LAYOUT['FC_ATLAS_BASE'],atlas)
            stage(LAYOUT['FC_BACKGROUNDS_BASE'],assets['backgrounds'])
            stage(LAYOUT['FC_WORLD_GRID_BASE'],assets['grid']+assets['palette'])
            stage(LAYOUT['FC_TERRAIN_LOOKUP_BASE'],assets['lookup'])
            stage(LAYOUT['FC_MONSTER_COMMAND_BASE'],assets['monster_commands'])
            def state(tick):
                c.put('s240_x',scene['camera'][0]+(tick&7),2);c.put('s240_y',scene['camera'][1]+(tick&7),2)
                records=bytearray(1024)
                canvas=base.copy()
                for slot,(x,y) in enumerate(spots[1:count+1]):
                    x+=tick&1;kind=18+slot%3;direction=(slot+tick)&7;phase=4 if tick&1 else 0
                    records[slot*8:slot*8+8]=bytes((x,y,kind,direction,3,1|phase,0,0))
                    frame=(kind-18)*24+(8 if phase else 0)+((direction+4)&7)
                    covered_frames.add(frame)
                    compose(canvas,atlas[frame*128:(frame+1)*128],x*8,y*8,np.array(palette,dtype=np.uint8))
                stage(96064,records)
                stage(15808,bytes(records[slot*8+2] for slot in range(128)))
                hx,hy=spots[0];px=hx*8+(tick&7);py=hy*8+(tick&7);pose=tick%24
                c.put('player_px',px,2);c.put('player_py',py,2);c.put('player_pose',pose);c.put('player_class',3)
                c.put('player_health',1234,2);c.put('player_treasure',567,2)
                c.put('player_keys',3);c.put('player_bombs',2);c.put('player_notice',0)
                frame=507+pose//8*8+((pose%8+4)&7)
                compose(canvas,atlas[frame*128:(frame+1)*128],px,py,np.array(palette,dtype=np.uint8))
                camera=(scene['camera'][0]+(tick&7),scene['camera'][1]+(tick&7))
                return tiles_in_view(canvas,camera)
            def verify(wanted):
                raw=c.api.memory('SRAM',0x100,744)+c.api.memory('SRAM',sym['s240_last_map'],31)
                cache=c.api.memory('SRAM',0x600,2048);lut=c.api.memory('SRAM',0x400,257)
                for index,desc in enumerate(raw):
                    if desc>=64:tile=scene['flash_tiles'][desc-64]
                    else:
                        tile=bytes(color for row in range(8) for b in cache[row*256+desc*4:row*256+desc*4+4] for color in (lut[b],lut[b+1]))
                    assert tile==wanted[index],('live pixels',count,index,desc)
                assert c.api.memory('SPIRAM',0,len(expected))==expected,'Live renderer wrote SPI state'
                return len(set(d for d in raw if d<54)),len(set(d for d in raw if 54<=d<64))
            wanted=state(0)
            for name,value in {'SpeechEnabled':0,'link_rx_large':0,'link_rx_head':0,'link_tx_left':0,
                'sync_phase':0,'sync_pulse':18,'sync_flags':0,'first_render_line':36,'render_lines_count':192,
                's240_enabled':1,'s240_busy':0,'hud_valid':0,'s240_missed':0,'view_player':0}.items():c.put(name,value)
            for name in ('pre_vsync_user_callback','post_vsync_user_callback','vsync_counter','s240_frames'):c.put(name,0,2)
            setup=['WRITE_MEM IO 36 160','WRITE_MEM IO 42 210','WRITE_MEM IO 43 125',
                'WRITE_MEM IO 76 80','WRITE_MEM IO 77 1','WRITE_MEM IO 33 16','WRITE_MEM IO 34 16',
                'WRITE_MEM IO 95 0','WRITE_MEM IO 128 0','WRITE_MEM IO 129 0',
                'WRITE_MEM IO 136 27 7','WRITE_MEM IO 132 0 0','WRITE_MEM IO 54 7']
            for index in range(0,len(setup),8):c.api.commands(setup[index:index+8])
            if count==0:
                def native_draw(record,next_slot,entry='FullColorMonsterDraw'):
                    c.write('SRAM',0x5e8,record)
                    c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
                    c.write('SRAM',c.sp+1,(c.sym[entry]//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
                    c.api.commands(['WRITE_REG R24 232','WRITE_REG R25 5',f'WRITE_REG R22 {next_slot}'])
                    before=c.api.command('READ_REGS');c.api.command('STEP_INTO');after=run('LoadWorld')
                    assert after['sp']==c.sp+4 and after['regs'][1]==0
                    assert all(before['regs'][r]==after['regs'][r] for r in (*range(2,18),28,29))
                    return after['regs'][24],after['regs'][25]
                floor=64+assets['floor_index']
                c.write('SRAM',0x400,scene['lut'])
                c.put('s240_x',0,2);c.put('s240_y',0,2)
                c.write('SRAM',0x100,bytes([floor])*744);c.write('SRAM',sym['s240_last_map'],bytes([floor])*31)
                c.write('SRAM',0x600,bytes([165])*2048)
                record=bytes((1,1,18,0,3,1,0,0))
                before_map=c.api.memory('SRAM',0x100,744);before_cache=c.api.memory('SRAM',0x600,2048)
                assert native_draw(record,53)==(53,1),'Cache exhaustion status'
                assert c.api.memory('SRAM',0x100,744)==before_map and c.api.memory('SRAM',0x600,2048)==before_cache,'Nonatomic cache exhaustion'
                admission_cases.append('atomic-cache-exhaustion')
                unavailable=next(i for i,v in enumerate(assets['available']) if v==255)
                c.write('SRAM',0x100+32,bytes([64+unavailable]));before_map=c.api.memory('SRAM',0x100,744)
                assert native_draw(record,0)==(0,2),'Unsupported background status'
                assert c.api.memory('SRAM',0x100,744)==before_map and c.api.memory('SRAM',0x600,2048)==before_cache,'Nonatomic background failure'
                admission_cases.append('atomic-unavailable-background')
                # Richer item paint can fit the RAM palette without being
                # admitted by this floor-only actor profile. Keep that
                # distinction explicit and preserve both map and cache.
                excluded=[i for i,v in enumerate(assets['available']) if v!=255 and i not in assets['actor_backgrounds']]
                if excluded:
                    c.write('SRAM',0x100+32,bytes([64+excluded[0]]))
                    before_map=c.api.memory('SRAM',0x100,744)
                    before_cache=c.api.memory('SRAM',0x600,2048)
                    assert native_draw(record,0)==(0,2),'Encodable background outside actor policy'
                    assert c.api.memory('SRAM',0x100,744)==before_map and c.api.memory('SRAM',0x600,2048)==before_cache,'Nonatomic policy failure'
                    admission_cases.append('atomic-encodable-item-outside-floor-policy')
                for name,record in [('undrawn',bytes((1,1,18,0,3,0,0,0))),('clipped',bytes((63,1,18,0,3,1,0,0)))]:
                    assert native_draw(record,0)==(0,0)
                    assert c.api.memory('SRAM',0x100,744)==before_map and c.api.memory('SRAM',0x600,2048)==before_cache
                    admission_cases.append(name)
                c.write('SRAM',0x100,bytes([floor])*744)
                clean=assets['backgrounds'][assets['floor_index']*32:assets['floor_index']*32+32]
                for row in range(8):c.write('SRAM',0x600+row*256+63*4,clean[row*4:row*4+4])
                canvas=np.tile(np.frombuffer(scene['flash_tiles'][assets['floor_index']],dtype=np.uint8).reshape(8,8),(25,31))
                for x,direction,next_slot,expected_next in ((1,0,0,4),(2,4,4,6)):
                    record=bytes((x,1,18,direction,3,1,0,0))
                    assert native_draw(record,next_slot)==(expected_next,0),'Shared-cell allocation'
                    frame=(direction+4)&7
                    compose(canvas,atlas[frame*128:(frame+1)*128],x*8,8,np.array(palette,dtype=np.uint8))
                    wanted_overlap=[canvas[row:row+8,col:col+8].tobytes() for row in range(0,200,8) for col in range(0,248,8)]
                    assert verify(wanted_overlap)[0]==expected_next
                admission_cases.append('overlapping-actors-share-two-cells')
                # Exercise the final native slot through the complete kind
                # bitmap and record traversal, not a direct draw call.
                c.write('SRAM',0x100,bytes([floor])*744)
                c.write('SRAM',sym['s240_last_map'],bytes([floor])*31)
                records=bytearray(1024);records[127*8:128*8]=bytes((1,1,18,0,3,1,0,0))
                stage(96064,records);stage(15808,bytes(127)+b'\x12')
                assert native_draw(bytes(8),0,entry='FullColorLiveMonsters')==(4,0),'Slot127 traversal'
                canvas=np.tile(np.frombuffer(scene['flash_tiles'][assets['floor_index']],dtype=np.uint8).reshape(8,8),(25,31))
                compose(canvas,atlas[4*128:5*128],8,8,np.array(palette,dtype=np.uint8))
                wanted_last=[canvas[row:row+8,col:col+8].tobytes() for row in range(0,200,8) for col in range(0,248,8)]
                assert verify(wanted_last)[0]==4
                admission_cases.append('last-native-slot-127')
                wanted=state(0)
            c.write('SRAM',c.sp+1,(c.sym['probe_start']//2).to_bytes(2,'big'))
            c.api.command('STEP_INTO')
            initial=run('FullColorSceneInit');idle=run('probe_idle')
            initial_cycles=idle['cycle']-initial['cycle'];verify(wanted)
            entry=run('FullColorRender');samples=[]
            for tick in range(1,9):
                verify(wanted)
                run('fc_frame_exit');returned=run('probe_idle')
                assert returned['sp']==idle['sp']
                assert all(returned['regs'][r]==idle['regs'][r] for r in (*range(2,18),28,29))
                wanted=state(tick)
                c.write('SRAM',0x600,bytes([165])*2048)
                start=run('DrawPlayerView')
                scan_start=run('FullColorLiveMonsters');scan_done=run('fc_tile_blend_done')
                hero_done=run('fc_piece_job_done');done=run('probe_done')
                assert done['sp']==start['sp']+2 and done['regs'][1]==0
                assert all(done['regs'][r]==start['regs'][r] for r in (*range(2,18),28,29))
                assert get('s240_busy')==0
                allocated=verify(wanted)
                # A missed field can set ready again while this update is
                # still running. Measure the completed update's next visible
                # field, rather than immediately starting a catch-up update.
                # Period/miss counters still include every blanked field.
                c.put('sync_flags',get('sync_flags')&254)
                next_entry=run('FullColorRender')
                assert get('s240_busy')==0
                if count==12 and tick==8:
                    # Export the exact prepared AVR frame. The emulator's
                    # frontend capture can be blank for this cycle-stepped
                    # fixture, while these buffers are independently checked.
                    from PIL import Image
                    from alternate_heroes import rgb
                    descriptors=c.api.memory('SRAM',0x100,744)+c.api.memory('SRAM',sym['s240_last_map'],31)
                    cache=c.api.memory('SRAM',0x600,2048);lut=c.api.memory('SRAM',0x400,257)
                    terrain=c.api.memory('FLASH',ls['fc_terrain'],4096)
                    world=np.zeros((200,248),dtype=np.uint8)
                    for index,desc in enumerate(descriptors):
                        if desc>=64:
                            tile=bytes(terrain[row*512+(256 if col>=4 else 0)+(desc-64)*4+col%4] for row in range(8) for col in range(8))
                        else:
                            tile=bytes(color for row in range(8) for b in cache[row*256+desc*4:row*256+desc*4+4] for color in (lut[b],lut[b+1]))
                        row,col=divmod(index,31)
                        world[row*8:row*8+8,col*8:col*8+8]=np.frombuffer(tile,dtype=np.uint8).reshape(8,8)
                    pixels=np.zeros((192,240),dtype=np.uint8)
                    hud=np.frombuffer(c.api.memory('SRAM',0x501,240),dtype=np.uint8).reshape(8,30)
                    pixels[:8]=np.unpackbits(hud,axis=1)*255
                    fx=get('s240_fine');fy=get('s240_yfine')
                    pixels[8:]=world[fy:fy+184,fx:fx+240]
                    colors=np.array([rgb(v) for v in range(256)],dtype=np.uint8)
                    prepared=Image.fromarray(colors[pixels])
                    prepared.save(OUT/'high-color-level9-live-native.png')
                    prepared.resize((720,576),Image.Resampling.NEAREST).save(OUT/'high-color-level9-live.png')
                period=next_entry['cycle']-entry['cycle']
                samples.append(dict(tick=tick,period_cycles=period,foreground_elapsed_cycles=done['cycle']-start['cycle'],
                    traversal_and_composition_cycles=scan_done['cycle']-scan_start['cycle'],
                    hero_cycles=hero_done['cycle']-scan_done['cycle'],hud_tail_cycles=done['cycle']-hero_done['cycle'],
                    ready_margin_cycles=next_entry['cycle']-done['cycle'],actor_cells=allocated[0],hero_cells=allocated[1],
                    cumulative_misses=get('s240_missed')))
                entry=next_entry
            if options.capture:
                # RUN_TO validates raster timing but does not present the
                # emulator frontend's framebuffer. Finish complete frames
                # before capturing its actual screen, after timed checks.
                from PIL import Image
                c.api.frames(2)
                screenshot=OUT/'high-color-level9-live.bmp'
                c.api.screenshot(screenshot)
                Image.open(screenshot).save(OUT/'high-color-level9-live-frontend.png')
            report=dict(monsters=count,initial_refresh_cycles=initial_cycles,samples=samples,
                all_60hz=all(s['period_cycles']==476840 for s in samples),misses=get('s240_missed'))
            reports.append(report);print(json.dumps(report),flush=True)
    result=dict(passed=True,profiles=reports,full_spi_guards=True,all_pixels_checked=True,
        functional_passed=True,all_profiles_60hz=all(p['all_60hz'] for p in reports),
        admission_cases=admission_cases,
        complete_walking_frames_checked=len(covered_frames),
        recolored_terrain=options.recolor_terrain,
        textured_terrain=options.texture_terrain,
        terrain_material=scene.get('texture_report'),
        debugger_asset_staging=True,static_sram_added=0,normal_uze_sha256=hashlib.sha256(original).hexdigest(),
        scope='Native 128-record traversal and live moving/animated common monsters plus one elf through actual kernel fields; no gameplay simulation, networking, partial actor clipping or second hero')
    (OUT/('result-capture.json' if options.capture else 'result.json')).write_text(json.dumps(result,indent=2)+'\n')
    assert (ROOT/'default/GAUNT128.UZE').read_bytes()==original


if __name__=='__main__':main()
