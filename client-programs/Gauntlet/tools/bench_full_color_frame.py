"""Exercise the experimental visible renderer through real kernel interrupts.
Requires the generated hsync-probe sources; never changes the normal UZE.
"""
import argparse,hashlib,json,re,struct,subprocess,zlib
from pathlib import Path
from emulator_calls import Calls
from generate_full_color_line import generate_all
from full_color_spi_layout import VALUES as SPI_LAYOUT,describe as describe_spi_layout
from full_color_fixture import preserve_logo
from full_color_scene_asset import append_scene,append_art,scene_record,art_record
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/full-color-256k/frame-probe'

def main():
    parser=argparse.ArgumentParser()
    for flag in ('scene','crowded','windows','resolve','allocate','compose','jobs','reuse',
                 'pieces','piece-frame','live-pose','full-hero','extra-hero','linked-module','world-map','hud-letter-stress','hero-allocations','sd-assets','game-view','terrain-updates'):
        parser.add_argument('--'+flag,action='store_true')
    options=parser.parse_args()
    atlas_base=SPI_LAYOUT['FC_ATLAS_BASE'] if options.linked_module else 0
    background_base=SPI_LAYOUT['FC_BACKGROUNDS_BASE'] if options.linked_module else 131072
    command_base=SPI_LAYOUT['FC_PIECE_COMMAND_BASE'] if options.linked_module else 243000
    assert not options.hud_letter_stress or options.linked_module,'HUD stress requires --linked-module'
    assert not options.hero_allocations or options.linked_module,'Hero allocation checks require --linked-module'
    assert not options.sd_assets or options.linked_module,'SD art requires --linked-module'
    assert not options.game_view or options.linked_module,'Game view requires --linked-module'
    assert not options.terrain_updates or options.game_view,'Terrain updates require --game-view'
    linked_result='result-linked-module-letter-stress.json' if options.hud_letter_stress else 'result-linked-module.json'
    if options.sd_assets:linked_result=linked_result.replace('.json','-sd.json')
    if options.game_view:linked_result=linked_result.replace('.json','-game-view.json')
    if options.terrain_updates:linked_result=linked_result.replace('.json','-terrain.json')
    if options.linked_module:
        assert not options.extra_hero,'Linked module uses the replacement-hero fixture'
        options.full_hero=True
        options.world_map=True
    assert not options.world_map or options.full_hero,'--world-map requires --full-hero'
    if options.extra_hero:options.full_hero=True
    if options.full_hero:options.live_pose=True
    if options.live_pose:options.piece_frame=True
    if options.pieces or options.piece_frame:options.reuse=True
    if options.reuse:options.jobs=True
    if options.jobs:options.compose=True
    if options.compose:options.allocate=True
    if options.resolve or options.allocate:options.windows=True
    scene=None
    if options.scene or options.crowded or options.windows:
        from full_color_scene import build_scene
        scene=build_scene(crowded=options.crowded or options.windows,omit_primary_hero=options.full_hero and not options.extra_hero,world_map=options.world_map)
        if options.windows:
            shifted=build_scene(crowded=True,camera_shift=8,omit_primary_hero=options.full_hero and not options.extra_hero,world_map=options.world_map)
            flash=sorted(set(scene['flash_tiles'])|set(shifted['flash_tiles']))
            ram=sorted((set(scene['ram_tiles'])|set(shifted['ram_tiles']))-set(flash))
            scenes=[build_scene(crowded=True,camera_shift=shift,flash_catalog=flash,ram_catalog=ram,omit_primary_hero=options.full_hero and not options.extra_hero,world_map=options.world_map) for shift in (0,8)]
            assert scenes[0]['rows']!=scenes[1]['rows'],'Camera test must change descriptors'
            scene=scenes[0]
    if options.piece_frame:
        assert scene['ram_patterns']+(10 if options.full_hero else 4)<=64,'Hero command exceeds cache capacity'
        from audit_color_cache import base_pixels,tiles_in_view
        native=tiles_in_view(base_pixels((ROOT/'default/LVL008.DAT').read_bytes()),scenes[0]['camera'])
        desc=b''.join(scenes[0]['rows']);floor=native[desc.index(0)]
        common=[b''.join(s['rows']) for s in scenes]
        quads=[row*31+col for row in range(8,18) for col in range(8,21)
            if all(d[index]>=64 and s['flash_tiles'][d[index]-64]==floor
                for s,d in zip(scenes,common) for index in (row*31+col+dy*31+dx for dy in range(3 if options.full_hero else 2) for dx in range(3 if options.full_hero else 2)))]
        assert len(quads)>=8
        quads=quads[:8];quad=quads[0]
    OUT.mkdir(parents=True,exist_ok=True)
    (OUT/'timeout.json').unlink(missing_ok=True)
    original=(ROOT/'default/GAUNT128.UZE').read_bytes()
    symbols=(ROOT/'default/Gauntlet.sym').read_text()
    sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    base=(ROOT/'build/full-color-256k/hsync-probe/probe.S').read_text()
    if options.linked_module:
        # Burst-only helpers are unused here and would cover the existing
        # BL5 filename/magic constants needed by the SD integration fixture.
        start=base.index('.global fc_runhud8')
        end=base.index('#include "hud-handoff.S"',start)
        base=base[:start]+base[end:]
    source=base.replace('.section .text','.section .text\n    jmp _start\n.org 0x100',1)
    source,count=re.subn(r'#define FC_LINE_ENTRY fc[0-7]_line_begin','#define FC_LINE_ENTRY fc0_line_begin',source)
    assert count==1,'Regenerate the hsync probe with bench_full_color_hsync.py'
    source=source.replace('#define FC_TIMED_ENTRY fc_frame_timed_line','#define FC_RUNTIME_ENTRY 1\n#define FC_TIMED_ENTRY fc_frame_timed_line')
    from full_color_hud import build_hud
    hud_code,hud_symbols=build_hud(OUT/'hud',sym)
    assert 0x5200+len(hud_code)<=0x5800,'Linked HUD overlaps composition code'
    source=source.replace('probe_prefix_end:',f'''
.set FullColorHudRefresh,{hud_symbols['FullColorHudRefresh']}
.set fc_hud_build,{hud_symbols['fc_hud_build']}
fc_hud_refresh:
    jmp FullColorHudRefresh
.set fc_yfine,{sym['s240_yfine']}
.set fc_xfine,{sym['s240_fine']}
.set fc_sync_flags,{sym['sync_flags']}
#define FC_ENTRY_WAIT 1327
#include "frame-entry.S"
.global fc_start_timer,fc_idle,fc_hud_initial_ready
fc_start_timer:
    ldi r16,9
    sts _SFR_MEM_ADDR(TCCR1B),r16
    ldi r16,2
    sts _SFR_MEM_ADDR(TIMSK1),r16
    ldi r24,lo8({sym['s240_hud_map']})
    ldi r25,hi8({sym['s240_hud_map']})
    call fc_hud_refresh
fc_hud_initial_ready:
    sei
fc_idle:
    lds r24,fc_sync_flags
    sbrs r24,0
    rjmp fc_idle
    andi r24,254
    sts fc_sync_flags,r24
    ldi r24,lo8({sym['s240_hud_map']})
    ldi r25,hi8({sym['s240_hud_map']})
    call fc_hud_refresh
    rjmp fc_idle
probe_prefix_end:
.org {sym['sub_video_mode14']}
    jmp fc_frame_entry
''')
    if scene:
        loads='\n'.join(f'    ldi r24,2\n    ldi r22,{slot*32&255}\n    ldi r23,{slot*32>>8}\n    ldi r20,{slot}\n    call FullColorTileLoad' for slot in range(scene['ram_patterns']))
        source=source.replace('    call fc_hud_refresh','    call fc_scene_refresh')
        source+=f'''
.org 0x5800
.set s240_cache,0x600
#include "color-tile-load.S"
.global fc_scene_refresh
fc_scene_refresh:
{loads}
    jmp fc_hud_refresh
.global fc_scene_code_end
fc_scene_code_end:
'''
    if options.windows:
        source=source.replace('fc_scene_refresh:', 'fc_scene_refresh:\n    call FullColorWindowLoad')
        source+=f'''
.set SpiRamReadInto,{sym['SpiRamReadInto']}
#define FC_LAST_ROW {sym['s240_last_map']&4095}
#include "window-load.S"
.global fc_window_code_end
fc_window_code_end:
'''
        if options.world_map:
            source=source.replace('#include "window-load.S"',f'''#define FC_WORLD_MAP 1
.set fc_camera_x,{sym['s240_x']}
.set fc_camera_y,{sym['s240_y']}
#include "window-load.S"''')
    if options.resolve:
        source=source.replace('    call FullColorWindowLoad','    call FullColorWindowLoad\n    call FullColorWindowResolve')
        source=source.replace('fc_window_code_end:', '#define FC_PATTERN_TABLE 0x6000\n#include "window-resolve.S"\nfc_window_code_end:')
    if options.allocate:
        assert scene['flash_patterns']+scene['ram_patterns']<=128 and scene['ram_patterns']<=64
        source=source.replace(loads,'    call FullColorWindowAllocate\n.global fc_allocation_done\nfc_allocation_done:')
        source=source.replace('fc_window_code_end:',f'#define FC_FLASH_COUNT {scene["flash_patterns"]}\n#include "window-allocate.S"\nfc_window_code_end:')
    if options.compose:
        source=source.replace('fc_allocation_done:',f'''fc_allocation_done:
    ldi r24,3
    ldi r22,lo8(241000-196608)
    ldi r23,hi8(241000-196608)
    ldi r20,0x81
    ldi r21,5
    ldi r18,32
    clr r19
    call SpiRamReadInto
    ldi r24,0x81
    ldi r25,5
    lds r22,{0x501+scene['flash_patterns']}
    ldi r20,0
    ldi r21,0x65
    call FullColorTileBlend
.global fc_tile_blend_done
fc_tile_blend_done:
''')
        source=source.replace('fc_window_code_end:', '#define FC_PAIR_DECODE 0x6200\n#define FC_PAIR_ENCODE 0x6300\n#include "tile-blend.S"\nfc_window_code_end:')
    if options.jobs:
        source=source.replace('#include "tile-blend.S"','#include "tile-blend-mask.S"')
        start=source.index('fc_allocation_done:')+len('fc_allocation_done:')
        end=source.index('.global fc_tile_blend_done',start)
        source=source[:start]+'\n    call FullColorTileJobs\n'+source[end:]
        source=source.replace('fc_window_code_end:',f'#define FC_JOB_REMAP 0x6500\n#define FC_JOB_COUNT {scene["ram_patterns"]}\n#include "tile-jobs.S"\nfc_window_code_end:')
    if options.reuse:
        source=source.replace('#include "window-allocate.S"',f'#define FC_BACKGROUND_ALIAS 0x6900\n#define FC_BACKGROUND_GROUP_COUNT {scene["ram_patterns"]}\n#include "window-allocate.S"')
        source=source.replace('fc_window_code_end:','#include "background-load.S"\nfc_window_code_end:')
    if options.pieces or options.piece_frame:source=source.replace('fc_window_code_end:','#include "piece-blend-pairs.S"\nfc_window_code_end:')
    if options.piece_frame:
        source=source.replace('fc_tile_blend_done:','fc_tile_blend_done:\n    call FullColorPieceJob\n.global fc_piece_job_done\nfc_piece_job_done:')
        source=source.replace('fc_window_code_end:',f'#define FC_PIECE_FIRST_SLOT {scene["ram_patterns"]}\n.set fc_actor_px,{sym['player_px']}\n.set fc_actor_py,{sym['player_py']}\n.set fc_camera_x,{sym['s240_x']}\n.set fc_camera_y,{sym['s240_y']}\n#include "piece-project.S"\n#include "piece-job.S"\nfc_window_code_end:')
    if options.live_pose:
        source=source.replace('#include "piece-job.S"',f'''
#define FC_LIVE_HERO 1
#define FC_PIECE_SOURCE 0x581
#define FC_PIECE_SLOTS 0x5a9
#define FC_HERO_REMAP 0x6b00
.set fc_actor_class,{sym['player_class']}
.set fc_actor_pose,{sym['player_pose']}
#include "hero-source.S"
#include "piece-job.S"
''')
    if options.full_hero:
        source=source.replace('#include "window-allocate.S"',f'#define FC_RAM_PATTERN_COUNT {scene["ram_patterns"]}\n#include "window-allocate.S"')
        source=source.replace('#include "tile-jobs.S"','#define FC_STREAMED_JOBS 1\n#include "tile-jobs.S"')
        source=source.replace('fc_window_code_end:','#include "tile-stream.S"\nfc_window_code_end:')
        source=source.replace('#include "piece-project.S"','#define FC_FULL_HERO 1\n#include "piece-project.S"')
        source=source.replace('#define FC_PIECE_SOURCE 0x581','#define FC_PIECE_SOURCE 0x5a0').replace('#define FC_PIECE_SLOTS 0x5a9','#define FC_PIECE_SLOTS 0x5c8')
        source=source.replace('    call FullColorPieceJob\n.global fc_piece_job_done','    call FullColorHeroJob\n.global fc_piece_job_done')
        source=source.replace('fc_window_code_end:','#include "hero-job.S"\nfc_window_code_end:')
    linked_code=None
    if options.linked_module:
        linked_dir=ROOT/'build/full-color-256k/renderer-link'
        linked_code=(linked_dir/'renderer.bin').read_bytes()
        linked_symbols=(linked_dir/'renderer.sym').read_text()
        ls={v[2]:int(v[0],16) for line in linked_symbols.splitlines() if len(v:=line.split())==3}
        # Use the linked handoff/world loop instead of unused prefix copies.
        # Those copies would overwrite the normal font at 0x55b, which the
        # linked compact HUD now shares with the real game's error screen.
        source=source.replace('#include "hud-handoff.S"',f'.set fc_hud_handoff,{ls["fc_hud_handoff"]}')
        source=source.replace('#include "world-loop.S"','')
        source=source.replace('fc_scene_refresh:','fc_probe_scene_refresh:')
        source=source.replace(f'.org {sym["sub_video_mode14"]}\n    jmp fc_frame_entry',
            f'.org {sym["sub_video_mode14"]}\n    jmp {ls["fc_frame_entry"]}')
        source+=f'\n.set fc_scene_refresh,{ls["FullColorSceneRefresh"]}\n'
        source=source.replace('    call fc_scene_refresh\nfc_hud_initial_ready:',
            f'    call {ls["FullColorSceneInit"]}\nfc_hud_initial_ready:')
        # One modal-return fixture invalidates the pair palette. Re-enter
        # the actual initializer instead of the ordinary retained-palette
        # refresh; the flag belongs only to this disposable probe.
        source=source.replace('    call fc_scene_refresh\n','    call fc_fixture_refresh\n')
        source=source.replace('probe_prefix_end:',f'''
fc_fixture_refresh:
    lds r24,{sym['gauntlet_ready']}
    tst r24
    breq 1f
    sts {sym['gauntlet_ready']},r1
    jmp {ls['FullColorSceneInit']}
1:  jmp {ls['DrawPlayerView'] if options.game_view else ls['FullColorSceneRefresh']}
.global fc_probe_logo
fc_probe_logo:
    ret
probe_prefix_end:
''',1)
    (OUT/'probe.S').write_text(source);generate_all(OUT/'compact-all.S',runtime=True)
    stem='build/full-color-256k/frame-probe/'
    def wsl(*a):return subprocess.check_output(['wsl','--exec',*a],cwd=ROOT,text=True)
    wsl('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles','-Wl,-Ttext=0','-Wl,-e,_start','-Iexperiments/full-color',stem+'probe.S','-o',stem+'probe.elf')
    wsl('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin')
    probe_symbols=wsl('avr-nm',stem+'probe.elf')
    ps={v[2]:int(v[0],16) for line in probe_symbols.splitlines() if len(v:=line.split())==3}
    binary=(OUT/'probe.bin').read_bytes();rom=bytearray(original)
    letters=original[512+sym['error_font']:512+sym['error_font']+26*5]
    font=bytes(v for glyph in json.loads((ROOT/'tools/hud_font.json').read_text()) for v in glyph)
    font+=b''.join(bytes(sum(((column>>y)&1)<<(6-x) for x,column in enumerate(letters[i*5:i*5+5])) for y in range(7))+b'\0' for i in range(26))
    font+=bytes((98,100,8,16,32,76,140,0))
    assert len(font)==47*8
    rom[512+0x5000:512+0x5000+len(font)]=font
    rom[512+0x5200:512+0x5200+len(hud_code)]=hud_code
    assert ps['probe_prefix_end']<sym['sub_video_mode14']
    if options.linked_module:assert ps['probe_prefix_end']<=sym['error_font'],'Fixture prefix overwrites shared font'
    if options.sd_assets:
        assert ps['probe_prefix_end']<=original[512:512+61440].index(b'GAUNT128UZE'),'Fixture prefix overwrites BL5 filename'
    for lo,hi in ((0,4),(0x100,ps['probe_prefix_end']),(sym['sub_video_mode14'],sym['sub_video_mode14']+4),(0x1000,ps['probe_raster_end']),(0x4000,0x5000)):
        rom[512+lo:512+hi]=binary[lo:hi]
    if scene:rom[512+0x4000:512+0x5000]=scene['flash']
    if scene:rom[512+0x5800:512+ps.get('fc_window_code_end',ps['fc_scene_code_end'])]=binary[0x5800:ps.get('fc_window_code_end',ps['fc_scene_code_end'])]
    if options.resolve:
        pattern_table=bytes([64+i for i in range(scene['flash_patterns'])]+list(range(scene['ram_patterns'])))
        rom[512+0x6000:512+0x6100]=pattern_table+bytes(256-len(pattern_table))
    if options.compose:
        codec=(ROOT/'player_codec.h').read_text()
        decode=bytes(map(int,re.search(r'pair_decode\[256\].*?=\{([^}]+)',codec)[1].split(',')))
        encode=bytes(map(int,re.search(r'pair_encode\[256\].*?=\{([^}]+)',codec)[1].split(',')))
        target=[v for b in scene['spi'][:32] for v in (decode[b]>>4,decode[b]&15)]
        colors=sorted(set(target));assert len(colors)<=15
        remap=bytes([0]+colors+[0]*(15-len(colors)))
        raw=[0 if i%3==0 else 1+colors.index(v) for i,v in enumerate(target)]
        sprite=bytes(raw[i]*16+raw[i+1] for i in range(0,64,2))
        background=[v if raw[i]==0 else (v^1) for i,v in enumerate(target)]
        background=bytes(encode[background[i]*16+background[i+1]] for i in range(0,64,2))
        rom[512+0x6200:512+0x6300]=decode
        rom[512+0x6300:512+0x6400]=encode
        rom[512+0x6500:512+0x6510]=remap
    if options.jobs:
        from audit_color_cache import base_pixels,tiles_in_view
        native=tiles_in_view(base_pixels((ROOT/'default/LVL008.DAT').read_bytes()),scenes[0]['camera'])
        final_colors=scene['ram_colors']
        sprites=[];backgrounds=[];remaps=[]
        desc=b''.join(scenes[0]['rows'])
        for pattern,tile in enumerate(scene['ram_tiles']):
            original_bg=native[desc.index(pattern)]
            target=[final_colors.index(v) for v in tile]
            bg=[final_colors.index(v) for v in original_bg]
            opaque=sorted({v for i,v in enumerate(target) if v!=bg[i]});assert len(opaque)<=15
            raw=[0 if v==bg[i] else 1+opaque.index(v) for i,v in enumerate(target)]
            piece=bytearray()
            for row in range(8):
                piece.append(sum((128>>x) for x in range(8) if raw[row*8+x]))
                if piece[-1]:piece.extend(encode[target[i]*16+target[i+1]] for i in range(row*8,row*8+8,2))
            sprites.append(bytes(piece))
            backgrounds.append(bytes(encode[bg[i]*16+bg[i+1]] for i in range(0,64,2)))
            remaps.append(bytes([0]+opaque+[0]*(15-len(opaque))))
        sprite=b''.join(sprites);background=b''.join(backgrounds)
        job_table=bytearray();at=241000-196608
        for piece in sprites:
            job_table.extend((at&255,at>>8,len(piece)));at+=len(piece)
        rom[512+0x6500:512+0x6500+len(job_table)]=job_table
    if options.reuse:
        aliases=bytes(backgrounds.index(bg) for bg in backgrounds)
        rom[512+0x6900:512+0x6900+len(aliases)]=aliases
    if options.piece_frame:
        target=[v for b in scenes[0]['spi'][:32] for v in (decode[b]>>4,decode[b]&15)]
        bg=[v for b in backgrounds[0] for v in (decode[b]>>4,decode[b]&15)]
        piece_raw=bytes(v for row in range(8) for v in [sum(128>>x for x in range(8) if target[row*8+x]!=bg[row*8+x])]+
            [target[i]*16+target[i+1] for i in range(row*8,row*8+8,2)])
        def prepare_piece(fx,fy,visible=True):
            if options.full_hero:
                tiles={}
                for part in range(4):
                    touched=set()
                    for y in range((part//2)*8,(part//2+1)*8):
                        for x in range((part%2)*8,(part%2+1)*8):
                            if not ((piece_raw[y*10]<<8)|piece_raw[y*10+1])&(32768>>x):continue
                            xx,yy=x+fx,y+fy;q=(yy//8)*3+xx//8;touched.add(q)
                    for q in sorted(touched):tiles.setdefault(q,bytearray(backgrounds[0]))
                    for y in range((part//2)*8,(part//2+1)*8):
                        for x in range((part%2)*8,(part%2+1)*8):
                            if not ((piece_raw[y*10]<<8)|piece_raw[y*10+1])&(32768>>x):continue
                            xx,yy=x+fx,y+fy;t=tiles[(yy//8)*3+xx//8];at=yy%8*4+(xx%8)//2
                            pair=decode[t[at]];color=target[y*16+x]
                            pair=(pair&240)|color if xx&1 else (pair&15)|(color<<4)
                            t[at]=encode[pair]
                return tiles
            if not visible:return {}
            tiles={}
            for y in range(8):
                for x in range(8):
                    if not piece_raw[y*5]&(128>>x):continue
                    xx,yy=x+fx,y+fy;q=(yy//8)*2+xx//8
                    t=tiles.setdefault(q,bytearray(backgrounds[0]));at=yy%8*4+(xx%8)//2
                    pair=decode[t[at]];color=target[y*8+x]
                    pair=(pair&240)|color if xx&1 else (pair&15)|(color<<4)
                    t[at]=encode[pair]
            return dict(sorted(tiles.items()))
        offsets=[(0,0),(3,5),(7,7),(0,7),(7,0),(1,2),(5,6),(2,4)]
        piece_modes=[True]*7+[False]
        if options.live_pose:
            atlas=(ROOT/'build/full-color-256k/ATLAS4.DAT').read_bytes()
            atlas_palette=json.loads((ROOT/'build/full-color-256k/assets.json').read_text())['palette']
            remap=bytes([0]+[final_colors.index(v) if v in final_colors else 255 for v in atlas_palette[1:]])
            for pose in range(24):
                cell=507+pose//8*8+(pose%8+4)%8
                assert all(remap[i]!=255 for b in atlas[cell*128:(cell+1)*128] for i in (b>>4,b&15) if i), 'Elf pose needs an unavailable palette color'
            rom[512+0x6b00:512+0x6b10]=remap
            if options.full_hero:
                rom[512+0x6c00:512+0x6d00]=bytes(((remap[b>>4]&15)<<4)|(remap[b&15]&15) for b in range(256))
            def hero_piece(pose):
                cell=507+pose//8*8+(pose%8+4)%8
                frame=atlas[cell*128:(cell+1)*128]
                if options.full_hero:
                    indices=[v for b in frame for v in (b>>4,b&15)]
                    pixels=[0 if not i else final_colors.index(atlas_palette[i]) for i in indices]
                    raw=bytes(v for row in range(16) for v in [sum(128>>x for x in range(8) if indices[row*16+x]),sum(128>>x for x in range(8) if indices[row*16+8+x])]+
                        [pixels[i]*16+pixels[i+1] for i in range(row*16,row*16+16,2)])
                    return pixels,raw
                indices=[v for y in range(8) for b in frame[y*8:y*8+4] for v in (b>>4,b&15)]
                pixels=[0 if not i else final_colors.index(atlas_palette[i]) for i in indices]
                raw=bytes(v for row in range(8) for v in [sum(128>>x for x in range(8) if indices[row*8+x])]+
                    [pixels[i]*16+pixels[i+1] for i in range(row*8,row*8+8,2)])
                return pixels,raw
            poses=[0,1,7,8,9,15,16,23];piece_case=0
            target,piece_raw=hero_piece(poses[0]);piece_modes=[True]*8
        piece_offset=offsets[0];piece_visible=True;extra_tiles=prepare_piece(*piece_offset)
    if options.linked_module:
        (OUT/'level9-backgrounds-fixture.dat').write_bytes(background)
        (OUT/'level9-overlays-fixture.dat').write_bytes(sprite)
        (OUT/'level9-terrain-lookup-fixture.dat').write_bytes(scene['terrain_lookup'])
    size=struct.unpack_from('<I',rom,8)[0];struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
    if linked_code is not None:
        # Replace every probe code/data address with one actually linked module.
        # Its imported kernel/ISR/SPI routines remain below the overlay region.
        rom[512+ls['fc_terrain']:512+ls['fc_terrain']+len(linked_code)]=linked_code
        assert ls['fc_terrain']+len(linked_code)<sym['ReadButtons'],'Module displaces another kernel dependency'
        fixture_logo_relocation=preserve_logo(rom,original,sym,ps['fc_probe_logo'])
        struct.pack_into('<HH',rom,512+sym['sub_video_mode14'],0x940c,ls['FullColorRender']//2)
        struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
        probe_symbols+='\n'+linked_symbols
    if options.sd_assets:
        sd_world=scene['world_map']+bytes(scene['ram_colors']+[0]*(16-len(scene['ram_colors'])))
        sd_scene_record=scene_record(sd_world+background+sprite+scene['terrain_lookup'])
        sd_art_record=art_record(atlas)
        rom=bytearray(append_art(append_scene(rom,sd_scene_record),sd_art_record))
    (OUT/'GAUNT128.UZE').write_bytes(rom)
    omitted=('gauntlet_frontend_skip','gauntlet_boot_ready')+(() if options.sd_assets else ('BootFsAvailable',))
    (OUT/'Gauntlet.sym').write_text('\n'.join(line for line in symbols.splitlines() if not any(name in line for name in omitted))+'\n'+probe_symbols)
    with Calls(OUT,OUT/'emulator',resident_bootloader=options.sd_assets,spiram_pages_mode=4) as c:
        trace_phase=-1
        # Production layout must coexist with the entire lower game image.
        # Check every SPI byte, including unused gaps and the atlas's old
        # fixture location, so a stale zero-base read cannot accidentally pass.
        spi_expected=bytearray((i*19+(i>>8)+71)&255 for i in range(262144)) if options.linked_module else None
        if spi_expected is not None:c.write('SPIRAM',0,spi_expected)
        def stage_spi(address,data):
            if spi_expected is not None:
                assert any(region['base']<=address and address+len(data)<=region['end']
                           for region in describe_spi_layout().values()),('Asset exceeds SPI reservation',address,len(data))
            if options.sd_assets and address!=SPI_LAYOUT['FC_CAMERA_PACKET_BASE']:
                assert c.api.memory('SPIRAM',address,len(data))==data,('SD asset content',address)
            else:c.write('SPIRAM',address,data)
            if spi_expected is not None:spi_expected[address:address+len(data)]=data
        def check_spi():
            if spi_expected is not None:
                assert c.api.memory('SPIRAM',0,len(spi_expected))==spi_expected,'Renderer changed SPI assets/game image'
        def run(name):
            c.api.command(f'RUN_TO {c.sym[name]//2}')
            try:c.api.wait()
            except TimeoutError:
                state=c.api.command('READ_REGS')
                (OUT/'timeout.json').write_text(json.dumps(dict(target=name,phase=trace_phase,state=state),indent=2)+'\n')
                raise
            return c.api.command('READ_REGS')
        def packet(rows):
            raw=b''.join(rows)
            descriptors=bytes(d-64 if d>=64 else scene['flash_patterns']+d for d in raw) if options.resolve or options.allocate else raw
            return descriptors
        def allocated(scene):
            slots=[];out=[]
            for d in b''.join(scene['rows']):
                if d>=64:out.append(d);continue
                if d not in slots:slots.append(d)
                out.append(slots.index(d))
            if options.piece_frame:
                for index,q in enumerate(extra_tiles):out[quad+(q//3*31+q%3 if options.full_hero else (0,1,31,32)[q])]=scene['ram_patterns']+index
            return [bytes(out[i:i+31]) for i in range(0,775,31)],slots
        def stage_position():
            if not options.piece_frame:return
            if options.live_pose:
                c.put('player_class',3)
                c.put('player_pose',poses[piece_case])
            cx=scene['camera'][0]+(piece_case if options.world_map else 0)
            cy=scene['camera'][1]+(piece_case if options.world_map else 0)
            c.put('s240_x',cx,2);c.put('s240_y',cy,2)
            c.put('player_px',scene['camera'][0]+quad%31*8+piece_offset[0],2)
            c.put('player_py',scene['camera'][1]+quad//31*8+piece_offset[1],2)
        # Independent Context layout, including the four effect bytes. Check
        # both sides after the real production DrawPlayerView swap pair.
        context_fields=[('player_px',2),('player_py',2),('player_health',2),('player_treasure',2),
            ('player_moves',2),('s240_x',2),('s240_y',2),('player_x',1),('player_y',1),
            ('player_direction',1),('player_keys',1),('player_bombs',1),('player_pose',1),
            ('player_attack',1),('player_invulnerable',1),('player_dirty',1),('bomb_held',1),
            ('player_firing',1),('player_rank',1),('player_notice',1),('player_exit',1),
            ('player_class',1),('player_upgrades',1),('player_teleport',1),('player_repellent',1),
            ('player_repellent_time',1),('player_effects',4)]
        assert sum(width for _,width in context_fields)==37
        def read_context():
            return b''.join(c.api.memory('SRAM',sym[name],width) for name,width in context_fields)
        def stage_view(side):
            selected=read_context()
            c.put('view_player',side)
            c.write('SRAM',sym['other'],selected if side else bytes((i*29+71)&255 for i in range(37)))
            if side:
                for name,width in context_fields:
                    if name in ('s240_x','s240_y','player_px','player_py','player_health','player_pose',
                                'player_keys','player_bombs','player_treasure'):
                        value=int.from_bytes(c.api.memory('SRAM',sym[name],width),'little')
                        c.put(name,value^((1<<(width*8))-1),width)
            return read_context(),c.api.memory('SRAM',sym['other'],37)
        view_checks=[]
        def timer():return int.from_bytes(c.api.memory('IO',0x84,2),'little')
        sd_loads=[]
        if options.sd_assets:
            c.put('s240_enabled',0);c.put('s240_busy',1)
            c.put('gauntlet_spi_banks',4)
            c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 36 160','WRITE_MEM IO 42 210','WRITE_MEM IO 43 125',
                            'WRITE_MEM IO 76 80','WRITE_MEM IO 77 1','WRITE_MEM IO 33 16','WRITE_MEM IO 34 16'])
            for name,value in {'SpeechEnabled':0,'link_rx_large':0,'link_rx_head':0,'link_tx_left':0,
                               'sync_phase':0,'sync_pulse':18,'sync_flags':0,'first_render_line':36,'render_lines_count':192}.items():c.put(name,value)
            for name in ('pre_vsync_user_callback','post_vsync_user_callback','vsync_counter'):c.put(name,0,2)
            c.api.commands(['WRITE_MEM IO 128 0','WRITE_MEM IO 136 27 7','WRITE_MEM IO 132 0 0',
                            'WRITE_MEM IO 54 7','WRITE_MEM IO 129 9','WRITE_MEM IO 111 2','WRITE_MEM IO 95 128'])
            for loader,segments in [('FullColorArtLoad',[(atlas_base,atlas)]),
                                    ('FullColorSceneLoad',[(SPI_LAYOUT['FC_WORLD_GRID_BASE'],sd_world),
                                      (background_base,background),(SPI_LAYOUT['FC_JOB_STREAM_BASE'],sprite),
                                      (SPI_LAYOUT['FC_TERRAIN_LOOKUP_BASE'],scene['terrain_lookup'])])]:
                c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
                c.write('SRAM',c.sp+1,(c.sym[loader]//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
                poison=[f'WRITE_REG R{i} {(i*37+19)&255}' for i in (*range(2,18),28,29)]
                for start in range(0,len(poison),8):c.api.commands(poison[start:start+8])
                before=c.api.command('READ_REGS');c.api.command('STEP_INTO');after=run('LoadWorld')
                assert after['sp']==c.sp+4 and after['regs'][1]==0
                assert all(before['regs'][i]==after['regs'][i] for i in (*range(2,18),28,29)),(loader,[(i,before['regs'][i],after['regs'][i]) for i in (*range(2,18),28,29) if before['regs'][i]!=after['regs'][i]])
                assert after['regs'][24]==0,(loader,'SD error',after['regs'][24],
                    'signature',c.api.memory('FLASH',0xf002,6).hex(),
                    'workspace',c.api.memory('SRAM',sym['s240_workspace'],41).hex())
                assert c.api.memory('SRAM',sym['s240_busy'],1)==b'\1','Loader published unfinished display'
                for address,data in segments:spi_expected[address:address+len(data)]=data
                check_spi()
                sd_loads.append(dict(loader=loader,cycles=after['cycle']-before['cycle']))
            c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
            c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0','WRITE_MEM IO 111 0'])
        if options.pieces:
            import random
            rng=random.Random(808)
            slots=[0,17,39,63];cycles=[]
            for fy in range(8):
                for fx in range(8):
                    for opaque in (False,True):
                        initial=bytes(rng.randrange(256) for _ in range(2048));expected=bytearray(initial)
                        pixels=[rng.randrange(16) for _ in range(64)]
                        masks=[255 if opaque else rng.randrange(256) for _ in range(8)]
                        raw=bytes(v for row in range(8) for v in [masks[row]]+[pixels[i]*16+pixels[i+1] for i in range(row*8,row*8+8,2)])
                        for y in range(8):
                            for x in range(8):
                                if not masks[y]&(128>>x):continue
                                xx,yy=x+fx,y+fy;slot=slots[(yy//8)*2+xx//8]
                                at=yy%8*256+slot*4+(xx%8)//2;pair=decode[expected[at]]
                                color=pixels[y*8+x]
                                pair=(pair&240)|color if xx&1 else (pair&15)|(color<<4)
                                expected[at]=encode[pair]
                        c.write('SRAM',0x600,initial);c.write('SRAM',0x501,raw+bytes(slots))
                        _,elapsed=c.call('FullColorPieceBlend',[(24,0x501,2),(22,0x529,2),(20,fx,1),(18,fy,1)])
                        assert c.api.memory('SRAM',0x600,2048)==expected,(fx,fy,opaque)
                        cycles.append(elapsed)
            # Exercise the other edited hot paths in the same native session.
            # Every opacity mask and all 64 slots; empty aligned rows omit
            # their four pairs, unlike the fixed-size unaligned source.
            aligned_cycles=[];copy_cycles=[]
            for mask in range(256):
                slot=mask&63
                initial=bytes(rng.randrange(256) for _ in range(2048));expected=bytearray(initial)
                raw=bytearray()
                for y in range(8):
                    opacity=((mask<<y)|(mask>>(8-y)))&255
                    raw.append(opacity)
                    pixels=[rng.randrange(16) for _ in range(8)]
                    if opacity:raw.extend(encode[pixels[x]*16+pixels[x+1]] for x in range(0,8,2))
                    for x,color in enumerate(pixels):
                        if not opacity&(128>>x):continue
                        at=y*256+slot*4+x//2;pair=decode[expected[at]]
                        pair=(pair&240)|color if x&1 else (pair&15)|(color<<4)
                        expected[at]=encode[pair]
                c.write('SRAM',0x600,initial);c.write('SRAM',0x581,raw)
                _,elapsed=c.call('FullColorTileBlend',[(24,0x581,2),(22,slot,1)])
                assert c.api.memory('SRAM',0x600,2048)==expected,('aligned',mask,slot)
                aligned_cycles.append(elapsed)
            for source in range(64):
                for destination in (source,(source*17+13)&63):
                    initial=bytes(rng.randrange(256) for _ in range(2048));expected=bytearray(initial)
                    for row in range(8):
                        a=row*256+source*4;b=row*256+destination*4
                        expected[b:b+4]=initial[a:a+4]
                    c.write('SRAM',0x600,initial)
                    _,elapsed=c.call('FullColorCacheCopy',[(18,source,1),(20,destination,1)])
                    assert c.api.memory('SRAM',0x600,2048)==expected,('copy',source,destination)
                    copy_cycles.append(elapsed)
            result=dict(passed=True,cases=len(cycles),cycles_min=min(cycles),cycles_max=max(cycles),
                aligned_mask_cases=len(aligned_cycles),aligned_cycles_min=min(aligned_cycles),aligned_cycles_max=max(aligned_cycles),
                cache_copy_cases=len(copy_cycles),cache_copy_cycles_min=min(copy_cycles),cache_copy_cycles_max=max(copy_cycles),
                scope='Native unaligned/aligned composition and cache-copy pixel/ABI checks; no frame-loop integration')
            (OUT/'result-pieces.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2));return
        projection_cases=0;hud_adapter_cases=0;hero_source_cases=0;hud_glyph_cycles=[];monster_source_result=None
        if options.piece_frame:
            cases=[(32,280,32,280,(0,0)),(39,287,32,280,(0,0)),
                (255,257,248,256,(0,0)),(511,257,743,439,(239,183)),
                (511,257,744,439,None),(511,257,743,440,None),
                (255,257,247,256,None),(255,257,248,255,None),
                (32,280,65535,280,None),(65535,65535,65528,65528,(0,0))]
            for cx,cy,px,py,expected in cases:
                c.put('s240_x',cx,2);c.put('s240_y',cy,2)
                c.put('player_px',px,2);c.put('player_py',py,2)
                c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
                c.write('SRAM',c.sp+1,(c.sym['FullColorPieceProject']//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
                c.api.command('WRITE_MEM IO 95 0')
                before=c.api.command('READ_REGS');c.api.command('STEP_INTO')
                c.api.command(f'RUN_TO {c.gate//2}');c.api.wait();after=c.api.command('READ_REGS')
                assert after['regs'][24]==(1 if expected is None else 0)
                assert after['sp']==c.sp+4
                assert all(before['regs'][i]==after['regs'][i] for i in (*range(2,18),28,29))
                if expected is not None:assert c.api.memory('SRAM',0x501,2)==bytes(expected)
                projection_cases+=1
            c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
        if options.linked_module:
            # Exercise the real adapter's short-text padding and clipping.
            # Calls.call poisons ordinary BSS, so retain the staged glyph row
            # with the same manual C-ABI trampoline as the projection checks.
            for length,glyph in [(n,None) for n in (0,1,18,30,31,255)]+[(30,g) for g in range(47)]:
                ids=bytes(i%47 for i in range(31)) if glyph is None else bytes([glyph])*31
                c.write('SRAM',sym['s240_hud_map'],ids)
                c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
                c.write('SRAM',c.sp+1,(c.sym['FullColorHudDraw']//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
                c.api.commands(['WRITE_MEM IO 95 0',f'WRITE_REG R24 {length}'])
                before=c.api.command('READ_REGS');c.api.command('STEP_INTO')
                c.api.command(f'RUN_TO {c.gate//2}');c.api.wait();after=c.api.command('READ_REGS')
                assert after['sp']==c.sp+4 and after['regs'][1]==0
                assert all(before['regs'][i]==after['regs'][i] for i in (*range(2,18),28,29))
                count=min(length,30);padded=ids[:count]+bytes([12])*(31-count)
                assert c.api.memory('SRAM',sym['s240_hud_map'],31)==padded
                expected=bytes(font[g*8+row] for row in range(8) for g in padded[:30])
                actual_hud=c.api.memory('SRAM',0x501,240)
                assert actual_hud==expected,('HUD pixels',length,glyph,[(i,a,b) for i,(a,b) in enumerate(zip(actual_hud,expected)) if a!=b][:12])
                if glyph is None:hud_adapter_cases+=1
                else:hud_glyph_cycles.append(dict(glyph=glyph,cycles=after['cycle']-before['cycle']))
            c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
        seq=list(map(int,re.search(r'pair_sequence\[257\].*?=\{([^}]+)',(ROOT/'player_codec.h').read_text())[1].split(',')))
        c.write('SRAM',0x400,bytes(i*17 for i in seq));c.write('SRAM',0x600,bytes(range(256))*8)
        rows=scene['rows'] if scene else [bytes((k*17+i)&127 for i in range(31)) for k in range(25)]
        if scene:
            c.write('SRAM',0x400,scene['lut']);stage_spi(background_base,(background if options.jobs else background+scene['spi'][32:]) if options.compose else scene['spi'])
            if options.linked_module:c.write('SRAM',0x400,bytes([165])*257)
            if options.compose:stage_spi(SPI_LAYOUT['FC_JOB_STREAM_BASE'],sprite)
            if options.piece_frame and not options.live_pose:stage_spi(command_base,piece_raw if piece_visible else bytes(40))
            if options.live_pose:stage_spi(atlas_base,atlas)
            c.api.commands(['WRITE_MEM IO 76 80','WRITE_MEM IO 77 1','WRITE_MEM IO 33 16','WRITE_MEM IO 34 16'])
            if options.linked_module:
                # A camera can leave every captured aligned job behind.
                # Consume its sequential commands without blending slot255.
                c.write('SRAM',0x501+(0 if options.world_map else scene['flash_patterns']),bytes([255])*scene['ram_patterns'])
                before_skip=c.api.memory('SRAM',0x100,3328)
                c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
                c.write('SRAM',c.sp+1,(c.sym['FullColorTileJobs']//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
                before=c.api.command('READ_REGS');c.api.command('STEP_INTO');after=run('LoadWorld')
                assert after['sp']==c.sp+4 and after['regs'][1]==0
                assert all(after['regs'][i]==before['regs'][i] for i in (*range(2,18),28,29))
                skipped=c.api.memory('SRAM',0x100,3328)
                assert skipped[:0x481]==before_skip[:0x481] and skipped[0x4a9:]==before_skip[0x4a9:]
                c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
                # Address multiplication crosses 64K within the elf's pose
                # range. Check every frame and all four converted pieces,
                # with exact scratch guards and the native C-ABI checks.
                for pose in range(24):
                    cell=507+pose//8*8+(pose%8+4)%8
                    frame=atlas[cell*128:(cell+1)*128]
                    indices=[v for b in frame for v in (b>>4,b&15)]
                    c.put('player_class',3);c.put('player_pose',pose)
                    for part in range(4):
                        c.write('SRAM',0x5e1,bytes([part]))
                        raw=bytearray()
                        for y in range(8):
                            row=indices[((part//2)*8+y)*16+(part%2)*8:((part//2)*8+y)*16+(part%2)*8+8]
                            raw.append(sum(128>>x for x,index in enumerate(row) if index))
                            pixels=[final_colors.index(atlas_palette[index]) if index else 0 for index in row]
                            raw.extend(pixels[x]*16+pixels[x+1] for x in range(0,8,2))
                        before_source=c.api.memory('SRAM',0x100,3328)
                        # The generic Calls guard starts at this fixture's
                        # 0xe00 BSS boundary and would poison live globals.
                        c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
                        c.write('SRAM',c.sp+1,(c.sym['FullColorHeroSource']//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
                        before_call=c.api.command('READ_REGS');c.api.command('STEP_INTO');after_call=run('LoadWorld')
                        assert after_call['sp']==c.sp+4 and after_call['regs'][1]==0
                        assert all(before_call['regs'][i]==after_call['regs'][i] for i in (*range(2,18),28,29))
                        assert after_call['regs'][24]==0,('hero source status',pose,part)
                        after_source=c.api.memory('SRAM',0x100,3328)
                        assert after_source[:0x420]==before_source[:0x420] and after_source[0x4c8:]==before_source[0x4c8:],('hero source guards',pose,part)
                        assert c.api.memory('SRAM',0x520,128)==frame,('hero frame',pose,part)
                        assert c.api.memory('SRAM',0x5a0,40)==raw,('hero piece',pose,part)
                        hero_source_cases+=1
                c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
                if options.hero_allocations:
                    # Full native hero command: all fine offsets plus every
                    # pose at the nine-cell boundary. Compare allocation
                    # order, all cache bytes, both map regions and C ABI.
                    cases=[(x,y,0) for y in range(8) for x in range(8)]+[(7,7,p) for p in range(24)]
                    measured=[];floor_id=64+scene['flash_tiles'].index(floor)
                    for fx,fy,pose in cases:
                        c.put('player_class',3);c.put('player_pose',pose)
                        c.put('s240_x',scene['camera'][0],2);c.put('s240_y',scene['camera'][1],2)
                        c.put('player_px',scene['camera'][0]+quad%31*8+fx,2)
                        c.put('player_py',scene['camera'][1]+quad//31*8+fy,2)
                        target,piece_raw=hero_piece(pose);tiles=prepare_piece(fx,fy)
                        original_map=bytes([floor_id])*775;expected_map=bytearray(original_map)
                        initial=bytes((i*37+(i>>6))&255 for i in range(2048));expected_cache=bytearray(initial)
                        for slot in range(scene['ram_patterns'],scene['ram_patterns']+10):
                            for row in range(8):expected_cache[row*256+slot*4:row*256+slot*4+4]=backgrounds[0][row*4:row*4+4]
                        for number,(cell,tile) in enumerate(tiles.items()):
                            expected_map[quad+cell//3*31+cell%3]=scene['ram_patterns']+number
                            for row in range(8):expected_cache[row*256+(scene['ram_patterns']+number)*4:row*256+(scene['ram_patterns']+number)*4+4]=tile[row*4:row*4+4]
                        c.write('SRAM',0x100,original_map[:744]);c.write('SRAM',sym['s240_last_map'],original_map[744:])
                        c.write('SRAM',0x600,initial)
                        c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
                        c.write('SRAM',c.sp+1,(c.sym['FullColorHeroJob']//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
                        before=c.api.command('READ_REGS');c.api.command('STEP_INTO');after=run('LoadWorld')
                        assert after['sp']==c.sp+4 and after['regs'][1]==0
                        assert all(before['regs'][r]==after['regs'][r] for r in (*range(2,18),28,29))
                        assert after['regs'][24]==len(tiles),(fx,fy,pose,'slot count')
                        assert c.api.memory('SRAM',0x100,744)==expected_map[:744],(fx,fy,pose,'map')
                        assert c.api.memory('SRAM',sym['s240_last_map'],31)==expected_map[744:]
                        assert c.api.memory('SRAM',0x600,2048)==expected_cache,(fx,fy,pose,'cache')
                        measured.append(dict(x=fx,y=fy,pose=pose,cells=len(tiles),cycles=after['cycle']-before['cycle']))
                    result=dict(passed=True,case_count=len(measured),cases=measured,cycles_min=min(v['cycles'] for v in measured),cycles_max=max(v['cycles'] for v in measured),scope='Native full hero composition/allocation, all 64 offsets and 24 poses; no gameplay')
                    check_spi();result['production_spi_layout']=describe_spi_layout();result['full_spi_guards']=True
                    result['debugger_asset_staging']=not options.sd_assets;result['sd_loads']=sd_loads
                    (OUT/'result-hero-allocations.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({k:v for k,v in result.items() if k!='cases'},indent=2));return
        if options.linked_module:
            from full_color_monster_probe import check_monster_sources
            monster_source_result=check_monster_sources(c,run,atlas,atlas_palette,final_colors,ROOT)
            check_spi()
        if options.windows:
            if options.world_map:
                world_scene=scene['world_map']+bytes(scene['ram_colors']+[0]*(16-len(scene['ram_colors'])))
                (OUT/'level9-map-fixture.dat').write_bytes(world_scene)
                stage_spi(SPI_LAYOUT['FC_WORLD_GRID_BASE'],world_scene)
                if options.linked_module:stage_spi(SPI_LAYOUT['FC_TERRAIN_LOOKUP_BASE'],scene['terrain_lookup'])
                stage_spi(SPI_LAYOUT['FC_CAMERA_PACKET_BASE'],bytes([165])*775)
            else:stage_spi(SPI_LAYOUT['FC_CAMERA_PACKET_BASE'],packet(rows))
            if options.allocate:rows,slot_order=allocated(scene)
            c.write('SRAM',0x100,bytes([165])*744);c.write('SRAM',sym['s240_last_map'],bytes([165])*31)
        else:
            c.write('SRAM',0x100,b''.join(rows[:24]));c.write('SRAM',sym['s240_last_map'],rows[24])
        terrain_cases=[]
        if options.terrain_updates:
            lookup=scene['terrain_lookup'];grid_base=SPI_LAYOUT['FC_WORLD_GRID_BASE']
            original_grid=scene['world_map']
            available=[];seen=set()
            for key,pattern in enumerate(lookup):
                if pattern!=255 and pattern not in seen:
                    available.append((key&255,key>>8));seen.add(pattern)
            assert len(seen)==64
            supported=available[:4]
            absent=next((key&255,key>>8) for key,p in enumerate(lookup) if p==255)
            def native_write(address,data):
                c.write('SPIRAM',address,data)
                spi_expected[address:address+len(data)]=data
            def restore_case(x,y,mask,bindings,label):
                native_write(grid_base,original_grid)
                for i,(ref,attr) in enumerate(bindings):
                    cell=(y+i//2)*64+((x+i%2)&63)
                    native_write(80704+cell,bytes([ref]));native_write(84544+cell,bytes([attr]))
                wanted=bytearray(original_grid);status=0
                for i,(ref,attr) in enumerate(bindings):
                    row=y+i//2
                    if not(mask&(1<<i)) or row>=60:continue
                    pattern=lookup[(attr&7)*256+ref]
                    if pattern==255:status=1;break
                    wanted[row*64+((x+i%2)&63)]=pattern
                if status:wanted=bytearray(original_grid)
                untouched=c.api.memory('SRAM',0x100,3328)
                c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
                c.write('SRAM',c.sp+1,(c.sym['LevelRestorePart']//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
                c.api.commands(['WRITE_MEM IO 95 0',f'WRITE_REG R24 {x}',f'WRITE_REG R22 {y}',f'WRITE_REG R20 {mask}'])
                before=c.api.command('READ_REGS');c.api.command('STEP_INTO');after=run('LoadWorld')
                assert after['regs'][24]==status,(label,x,y,mask,'status',after['regs'][24],status)
                assert after['sp']==c.sp+4 and after['regs'][1]==0
                assert all(before['regs'][i]==after['regs'][i] for i in (*range(2,18),28,29))
                assert c.api.memory('SRAM',0x100,3328)==untouched,'Terrain update touched compositor workspace'
                assert c.api.memory('SPIRAM',grid_base,3840)==wanted,(label,x,y,mask,'grid')
                spi_expected[grid_base:grid_base+3840]=wanted
                terrain_cases.append(dict(x=x,y=y,mask=mask,case=label,status=status,
                    cycles=(after['cycle']-before['cycle'])&0xffffffff))
                return bytes(wanted)
            for x,y in ((10,36),(63,36),(10,59),(63,59),(10,60),(63,255)):
                for mask in range(16):restore_case(x,y,mask,supported,'supported')
            for mask in (0,7,8,15):restore_case(10,36,mask,supported[:3]+[absent],'unavailable-last')
            for attr in range(8):
                ref=next((ref for ref in range(128,256) if lookup[attr*256+ref]!=255),0)
                restore_case(10,36,15,[(ref,attr|0x80)]*4,'phase-palette-high-bit')
            # Publish a real changed 2x2 patch away from the elf. Its pixels
            # are checked through the subsequent independent-camera fields.
            changed=restore_case(5,36,15,supported,'visible-patch')
            assert changed!=original_grid
            for s in scenes:
                s['world_map']=changed
                cx,cy=s['camera']
                desc=bytes(changed[min(59,cy//8+r)*64+((cx//8+col)&63)] for r in range(25) for col in range(31))
                s['rows']=[desc[i:i+31] for i in range(0,775,31)]
            rows,slot_order=allocated(scene)
            check_spi()
            c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
        glyphs=bytes([13,1,2,3,4,12,10,12,3,12,14,12,2,12,11,5,6,7]+[12]*12)
        hud=bytes(font[g*8+row] for row in range(8) for g in glyphs)
        c.write('SRAM',sym['s240_hud_map'],bytes([12])*30)
        c.put('player_health',1234,2);c.put('player_treasure',567,2)
        c.put('player_keys',3);c.put('player_bombs',2);c.put('player_notice',0)
        for name,value in {'SpeechEnabled':0,'link_rx_large':0,'link_rx_head':0,'link_tx_left':0,'sync_phase':0,'sync_pulse':18,'sync_flags':0,'first_render_line':36,'render_lines_count':192,'s240_yfine':7}.items():c.put(name,value)
        if options.linked_module:
            for name,value in {'s240_enabled':1,'s240_busy':0,'hud_valid':0,'s240_missed':0,'gauntlet_ready':0}.items():c.put(name,value)
            c.put('s240_frames',0,2)
        if options.game_view:c.put('view_player',0)
        for name in ('pre_vsync_user_callback','post_vsync_user_callback','vsync_counter'):c.put(name,0,2)
        c.api.commands(['WRITE_MEM IO 128 0','WRITE_MEM IO 129 0','WRITE_MEM IO 136 27 7','WRITE_MEM IO 132 0 0','WRITE_MEM IO 54 7'])
        stage_position()
        c.write('SRAM',c.sp+1,(c.sym['fc_start_timer']//2).to_bytes(2,'big'))
        c.api.command('STEP_INTO')
        if options.linked_module:
            palette_start=run('FullColorSceneInit')
            refresh_start=run('fc_scene_refresh')
            palette_init_cycles=refresh_start['cycle']-palette_start['cycle']
            assert c.api.memory('SRAM',0x400,257)==scene['lut']
        else:refresh_start=run('fc_scene_refresh' if scene else 'fc_hud_refresh')
        if options.allocate:
            allocated_state=run('fc_allocation_done')
            assert allocated_state['regs'][24]==len(slot_order)
            if options.linked_module:assert c.api.memory('SRAM',sym['s240_busy'],1)==b'\1'
        if options.compose:
            blend_start=run('FullColorTileBlend');blend_end=run('fc_tile_blend_done')
            blend_cycles=blend_end['cycle']-blend_start['cycle']
        if options.piece_frame:
            piece_done=run('fc_piece_job_done')
            assert piece_done['regs'][24]==len(extra_tiles)
        build_start=run('fc_hud_build');build_end=run('fc_hud_initial_ready')
        refresh_cycles=build_end['cycle']-refresh_start['cycle']
        hud_cycles=build_end['cycle']-build_start['cycle']
        idle=run('fc_idle')
        render_entry='FullColorRender' if options.linked_module else 'fc_frame_entry'
        entry=run(render_entry);frames=[];foreground_samples=[];piece_observations=[];head_stack_samples=[]
        for fine_y in range(8):
            trace_phase=fine_y
            if options.live_pose:piece_observations.append(dict(pose=poses[piece_case],map_index=quad,touched_cells=len(extra_tiles)))
            c.put('s240_yfine',fine_y)
            c.put('s240_fine',fine_y)
            if c.api.memory('SRAM',0x501,240)!=hud:
                failure=dict(passed=False,reason='Foreground refresh did not rebuild HUD before next visible frame',
                    failed_fine_y=fine_y,initial_refresh_cycles=refresh_cycles,completed_frames=len(frames),
                    scope='40 aligned overlays from original terrain backgrounds; host-generated draw commands, no gameplay')
                (OUT/(linked_result if options.linked_module else 'result-extra-hero.json' if options.extra_hero else 'result-full-hero.json' if options.full_hero else 'result-live-pose.json' if options.live_pose else 'result-piece-frame.json' if options.piece_frame else 'result-reuse.json' if options.reuse else 'result-jobs.json')).write_text(json.dumps(failure,indent=2)+'\n')
                raise AssertionError(failure)
            entry_timer=timer()
            assert entry_timer==514,entry_timer
            if options.windows:
                assert c.api.memory('SRAM',0x100,744)==b''.join(rows[:24])
                assert c.api.memory('SRAM',sym['s240_last_map'],31)==rows[24]
            first=run('hsync_pulse');first_timer=timer()
            assert first_timer==47,first_timer
            c.api.command('STEP_INTO')
            second=run('hsync_pulse')
            assert second['cycle']-first['cycle']==1820 and timer()==47
            selected=run(f'fc{fine_y}_line_begin')
            assert selected['regs'][20]+256*selected['regs'][21]==c.sym[f'fc{fine_y}_runtime']//2
            terrain_base=ls['fc_terrain'] if options.linked_module else 0x4000
            assert selected['regs'][30]+256*selected['regs'][31]==((terrain_base+fine_y*512+(rows[0][0]-64)*4) if rows[0][0]>=64 else 0x600+fine_y*256+rows[0][0]*4)
            assert selected['regs'][1]==184
            if fine_y:
                head=run('FullColorHeadDecode')
                assert selected['sp']-head['sp']==2,(selected['sp'],head['sp'])
                head_stack_samples.append(dict(fine_x=fine_y,stack_pointer=head['sp'],added_bytes=2))
            end=run('fc_frame_exit');end_timer=timer()
            returned=run('fc_idle')
            assert all(returned['regs'][i]==idle['regs'][i] for i in (*range(2,18),28,29))
            assert returned['sp']==idle['sp']
            assert c.api.memory('SRAM',sym['sync_flags'],1)[0]&2==(2 if fine_y%2==0 else 0)
            assert c.api.memory('SRAM',sym['sync_pulse'],1)==bytes([23])
            prefetched=fine_y*4
            assert c.api.memory('SRAM',0x561,32)==rows[23]+b'\0'
            assert c.api.memory('SRAM',0x521,32)==rows[24][:prefetched]+rows[22][prefetched:]+b'\0'
            assert c.api.memory('SRAM',0x400,257)==(scene['lut'] if scene else bytes(i*17 for i in seq))
            if scene:
                for slot in range(scene['ram_patterns']):
                    for row in range(8):
                        assert c.api.memory('SRAM',0x600+row*256+slot*4,4)==scene['spi'][(slot_order[slot] if options.allocate else slot)*32+row*4:(slot_order[slot] if options.allocate else slot)*32+row*4+4]
                if options.piece_frame:
                    for q,tile in enumerate(extra_tiles.values()):
                        for row in range(8):
                            assert c.api.memory('SRAM',0x600+row*256+(scene['ram_patterns']+q)*4,4)==tile[row*4:row*4+4]
                if options.full_hero:
                    for row in range(8):
                        assert c.api.memory('SRAM',0x600+row*256+(scene['ram_patterns']+9)*4,4)==backgrounds[0][row*4:row*4+4]
                # Force a genuine cold refill before the next visible frame;
                # unchanged tiles must not let an unfinished upload pass.
                c.write('SRAM',0x600,bytes([0xa5])*2048)
            if options.piece_frame:
                piece_case=(fine_y+1)%len(offsets)
                quad=quads[piece_case]
                piece_offset=offsets[piece_case];piece_visible=piece_modes[piece_case]
                if options.live_pose:target,piece_raw=hero_piece(poses[piece_case])
                extra_tiles=prepare_piece(*piece_offset,visible=piece_visible)
                if not options.live_pose:stage_spi(command_base,piece_raw if piece_visible else bytes(40))
            if options.windows:
                scene=scenes[(fine_y+1)%2];rows=scene['rows']
                if options.world_map:assert scene['world_map']==scenes[0]['world_map']
                else:stage_spi(SPI_LAYOUT['FC_CAMERA_PACKET_BASE'],packet(rows))
                if options.allocate:rows,slot_order=allocated(scene)
                c.write('SRAM',0x100,bytes([165])*744);c.write('SRAM',sym['s240_last_map'],bytes([165])*31)
            stage_position()
            # Change real state before the foreground consumes frame-ready.
            health,treasure,keys,bombs=[(0,0,0,0),(65535,65535,255,255),(9,99,1,9),(10000,1000,10,10),
                (9999,999,9,9),(100,10,2,3),(42,7,4,5),(1234,567,3,2)][fine_y]
            c.put('player_health',health,2);c.put('player_treasure',treasure,2)
            c.put('player_keys',keys);c.put('player_bombs',bombs)
            digits=lambda value,count:[int(v) for v in f'{value:0{count}d}'[-count:]]
            glyphs=bytes([13]+digits(health,4)+[12,10,12,keys%10,12,14,12,bombs%10,12,11]+digits(treasure,3)+[12]*12)
            hud=bytes(font[g*8+row] for row in range(8) for g in glyphs)
            if options.piece_frame:
                modal_rebuild=options.linked_module and fine_y==3
                if modal_rebuild:
                    c.put('s240_busy',1);c.put('gauntlet_ready',1)
                    c.write('SRAM',0x400,bytes([165])*257)
                view_before=stage_view(piece_case&1) if options.game_view else None
                foreground_start=run('FullColorSceneInit' if modal_rebuild else 'DrawPlayerView' if options.game_view else 'fc_scene_refresh')
                if modal_rebuild and options.hud_letter_stress:
                    # Replace formatter output immediately before the real
                    # builder, combining the modal cold palette with the
                    # slowest possible all-alphabet HUD in one frame.
                    run('fc_hud_build')
                    c.write('SRAM',sym['s240_hud_map'],bytes([20])*31)
                    hud=bytes(font[20*8+row] for row in range(8) for _ in range(30))
                foreground_done=run('fc_idle')
                if options.game_view:
                    assert (read_context(),c.api.memory('SRAM',sym['other'],37))==view_before,'View entry changed player context'
                    assert c.api.memory('SRAM',sym['view_player'],1)==bytes([piece_case&1])
                    assert all(foreground_done['regs'][i]==foreground_start['regs'][i] for i in (*range(2,18),28,29))
                    assert foreground_done['sp']==foreground_start['sp']+2
                    view_checks.append(dict(side=piece_case&1,context_bytes_each=37,modal=modal_rebuild))
                if options.linked_module:
                    assert c.api.memory('SRAM',sym['s240_busy'],1)==b'\0'
                    assert c.api.memory('SRAM',0x400,257)==scene['lut']
                foreground_samples.append(dict(next_piece=piece_case,touched_cells=len(extra_tiles),
                    elapsed_cycles=(foreground_done['cycle']-foreground_start['cycle'])&0xffffffff))
                if modal_rebuild:foreground_samples[-1]['modal_palette_rebuild']=True
                if modal_rebuild and options.hud_letter_stress:foreground_samples[-1]['all_letter_hud']=True
            # Original kernel performs pre/equalizing/post-EQ and VSYNC work.
            next_entry=run(render_entry)
            if options.piece_frame:
                foreground_samples[-1]['ready_to_next_entry_cycles']=next_entry['cycle']-foreground_done['cycle']
            period=next_entry['cycle']-entry['cycle']
            if period!=262*1820:
                failure=dict(passed=False,reason='Missed field deadline',phase=fine_y,period_cycles=period,initial_refresh_cycles=refresh_cycles,foreground_samples=foreground_samples,completed_frames=len(frames),first_frame_pixels_verified=True)
                (OUT/(linked_result if options.linked_module else 'result-extra-hero.json' if options.extra_hero else 'result-full-hero.json')).write_text(json.dumps(failure,indent=2)+'\n')
                raise AssertionError(failure)
            assert c.api.memory('SRAM',sym['vsync_counter'],2)==(fine_y+1).to_bytes(2,'little')
            frames.append(dict(fine_x=fine_y,fine_y=fine_y,entry_timer=entry_timer,first_hsync_timer=first_timer,
                end_timer=end_timer,period_cycles=period))
            entry=next_entry
        result=dict(passed=True,frames=frames,callee_saved_registers_preserved=True,hud_rebuild_cycles=hud_cycles,hud_refresh_cycles=refresh_cycles,vsync_counter=8,
            scope='Actual kernel Timer1 ISR and VSYNC with runtime fine X/Y; automatic foreground HUD rebuild, real HUD formatter/font, synthetic world cache, no gameplay',
            normal_uze_sha256=hashlib.sha256(original).hexdigest())
        if scene:
            result['scope']='Actual kernel Timer1 ISR and VSYNC; foreground SPI uploads and real HUD, captured level terrain with one alternate elf pose, no gameplay'
            result['scene']=dict(level=9,flash_patterns=scene['flash_patterns'],ram_patterns=scene['ram_patterns'],camera=scene['camera'],scope='Real native terrain with one alternate elf pose; no enemies or gameplay')
        if options.crowded:
            result['scope']='Actual kernel Timer1 ISR and VSYNC; foreground cold SPI refills and real HUD, captured crowded mixed-art level-9 view, no gameplay'
            result['scene']['scope']='Captured level-9 mixed-art view with two heroes and 12 mapped enemies; static snapshot, host-composited'
        if options.windows:
            result['scope']='Actual kernel Timer1 ISR/VSYNC; foreground descriptor, tile and HUD rebuilds; host stages alternating crowded camera windows'
            result['scene']['scope']='Two adjacent camera windows over the captured mixed-art crowded level-9 scene; host composition, no gameplay'
            result['camera_windows']=[s['camera'] for s in scenes]
            result['descriptor_bytes_per_refresh']=775
            result['world_map']=options.world_map
            if options.world_map:result['world_pattern_encoding']='render-ready-flash-v2'
        if options.resolve:result['descriptor_resolution']='AVR in-place pattern-ID lookup through fixed flash dictionary; slot allocation and composition remain host-built'
        if options.compose:result['tile_blend_cycles']=blend_cycles
        if options.compose:result['composition']='AVR aligned 8x8 transparent/remapped blend restores one pattern from deliberately altered background; remaining patterns host-composited'
        if options.jobs:
            result.pop('tile_blend_cycles',None)
            result['composition']='AVR command list blends all catalog RAM patterns from native terrain backgrounds; host generates aligned commands and palette/opacity data'
        if options.piece_frame:
            result['projection_cases']=projection_cases
            result['foreground_elapsed_with_interrupts']=foreground_samples
        if options.piece_frame:result['unaligned_piece']=dict(offsets=offsets,visible=piece_modes,map_indices=quads,position_source='live player_px/player_py and camera globals, projected on AVR',touched_cells=[len(prepare_piece(*xy,visible=visible)) for xy,visible in zip(offsets,piece_modes)],max_ram_slots=scene['ram_patterns']+max(len(prepare_piece(*xy,visible=visible)) for xy,visible in zip(offsets,piece_modes)))
        if options.live_pose:
            result['live_pose']=piece_observations
            result['art_source']='AVR selects elf class/pose from live globals, reads 16x16 SPI frame and converts top-left 8x8 piece; fixture atlas at SPI zero'
            result['unaligned_piece'].pop('touched_cells',None)
        if options.full_hero:
            result['primary_hero_replaced']=not options.extra_hero
            result['streamed_overlay_commands']=scene['ram_patterns']
            result['clean_background_slot']=scene['ram_patterns']+9
            result['reserved_ram_slots']=scene['ram_patterns']+10
        if options.full_hero:result['art_source']='Captured primary-hero rectangle restored to native terrain; replacement complete live 16x16 elf, fetched once, four converted pieces sharing cache cells; one reserved clean background slot'
        if options.reuse:
            result['background_reuse']='Copy an already allocated equal native background within the current cold window, falling back to SPI otherwise'
            result['distinct_native_backgrounds']=len(set(backgrounds))
        if options.allocate:
            result['descriptor_resolution']='AVR first-use RAM slot allocation and on-demand upload; 128-byte metadata borrows HUD bitmap, cold refill each window'
            result['ram_slots_allocated']=len(slot_order)
        if options.linked_module:
            check_spi()
            result['production_spi_layout']=describe_spi_layout();result['full_spi_guards']=True
            result['debugger_asset_staging']=not options.sd_assets
            if options.sd_assets:
                result['sd_loads']=sd_loads;result['actual_resident_bl5']=True
                result['sd_saved_registers_poisoned']=True
                result['bundled_scene_bytes']=len(sd_scene_record);result['bundled_atlas_bytes']=len(sd_art_record)
                result['scope']='Resident BL5 loads every SPI art/map asset from the bundled cartridge, followed by actual-kernel crowded renderer fields; no gameplay simulation'
            result['fixture_logo_relocation']=fixture_logo_relocation
            result['linked_renderer_module_bytes']=len(linked_code)
            result['scroll_head_stack_samples']=head_stack_samples
            result['palette_init_cycles']=palette_init_cycles
            result['modal_palette_rebuild_cases']=1
            result['absent_aligned_jobs_checked']=scene['ram_patterns']
            result['hero_source_cases']=hero_source_cases
            result['monster_sources']=monster_source_result
            result['palette_source']='16-byte SPI world-grid trailer; AVR-built 257-byte pair LUT, retained across ordinary refreshes'
            result['scene_file_bytes']=len(world_scene)
            result['hud_font_link_address']=ls['fc_hud_font']
            result['hud_adapter_padding_cases']=hud_adapter_cases
            result['hud_glyph_cases']=len(hud_glyph_cycles)
            result['hud_glyph_row_cycles']=dict(min=min(v['cycles'] for v in hud_glyph_cycles),max=max(v['cycles'] for v in hud_glyph_cycles))
            result['all_letter_modal_rebuild_cases']=int(options.hud_letter_stress)
            if options.game_view:
                result['game_view_context_checks']=view_checks
                result['game_view_scope']='Production DrawPlayerView and PlayerSwap select live camera/elf/HUD; captured static enemies, no gameplay simulation. Modal initializer checked on primary view only.'
            if options.terrain_updates:
                result['terrain_updates']=dict(cases=terrain_cases,lookup_bytes=len(lookup),
                    cycles_min=min(v['cycles'] for v in terrain_cases),cycles_max=max(v['cycles'] for v in terrain_cases),
                    atomic_unavailable_pattern=True,visible_changed_patch=True,
                    scope='Production LevelRestorePart -> assembly terrain translation; native base refs/attributes staged by test, not pickup/monster simulation')
        result['probe_uze_sha256']=hashlib.sha256(rom).hexdigest()
        if options.full_hero and not options.linked_module and not options.extra_hero:
            (OUT/'link-source.uze').write_bytes(rom)
        (OUT/(linked_result if options.linked_module else 'result-extra-hero.json' if options.extra_hero else 'result-full-hero.json' if options.full_hero else 'result-live-pose.json' if options.live_pose else 'result-piece-frame.json' if options.piece_frame else 'result-reuse.json' if options.reuse else 'result-jobs.json' if options.jobs else 'result-compose.json' if options.compose else 'result-allocate.json' if options.allocate else 'result-resolve.json' if options.resolve else 'result-windows.json' if options.windows else 'result-crowded.json' if options.crowded else 'result-scene.json' if scene else 'result.json')).write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
    assert (ROOT/'default/GAUNT128.UZE').read_bytes()==original
if __name__=='__main__':main()






