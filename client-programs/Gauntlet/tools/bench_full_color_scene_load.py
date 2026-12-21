"""Real BL5 -> bundled FCM4/FCM6 scene/FCA1 atlas -> SPI, including errors.

Patches only disposable firmware; reuses default/cuzebox.exe. The test never
writes the scene payload through the debugger (only destination sentinels).
"""
import argparse,hashlib,json,re,struct,subprocess,zlib
from emulator_calls import Calls,ROOT,OUT as FIRMWARE
from full_color_scene_asset import append_scene,append_art,scene_record,art_record,fixture_payloads,SCENE_BYTES,SCENE_NAME,ART_NAME
from full_color_spi_layout import VALUES as LAYOUT
from uze_assets import find

OUT=ROOT/'build/full-color-256k/scene-load-probe'


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--live-monsters',action='store_true')
    parser.add_argument('--recolor-terrain',action='store_true')
    parser.add_argument('--texture-terrain',action='store_true')
    options=parser.parse_args()
    global OUT
    if options.live_monsters:OUT=ROOT/'build/full-color-256k/scene-load-live-probe'
    assert not options.recolor_terrain or options.live_monsters,'Recolor preview requires --live-monsters'
    if options.recolor_terrain:OUT=ROOT/'build/full-color-256k/scene-load-recolor-probe'
    assert not options.texture_terrain or options.live_monsters,'Texture preview requires --live-monsters'
    assert not(options.texture_terrain and options.recolor_terrain)
    if options.texture_terrain:OUT=ROOT/'build/full-color-256k/scene-load-texture-probe'
    OUT.mkdir(parents=True,exist_ok=True)
    symbols=(FIRMWARE/'Gauntlet.sym').read_text()
    sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    def avr(*args):return subprocess.check_output(['wsl','--exec',*args],cwd=ROOT,text=True)
    stem=OUT.relative_to(ROOT).as_posix()+'/'
    world,backgrounds,commands,lookup=fixture_payloads(ROOT/'build/full-color-256k/frame-probe')
    monster_commands=b''
    if options.live_monsters:
        from full_color_recolor import live_scene
        from full_color_live_assets import build_live_assets
        live=build_live_assets(live_scene(recolor=options.recolor_terrain,texture=options.texture_terrain))
        world=live['grid']+live['palette'];backgrounds=live['backgrounds'];lookup=live['lookup']
        monster_commands=live['monster_commands']
    atlas=(ROOT/'build/full-color-256k/ATLAS4.DAT').read_bytes()
    imports={k:sym[k] for k in ('pf_mount','ReadExact','StreamAsset','s240_workspace',
        'FatFs','Advance','BootFsInvoke','pf_lseek','memcmp_P','memcpy','SpiRamReadInto','gauntlet_spi_banks')}
    imports['fc_busy']=sym['s240_busy']
    imports.update({a:sym[b] for a,b in {
        'fc_camera_x':'s240_x','fc_camera_y':'s240_y','fc_xfine':'s240_fine','fc_yfine':'s240_yfine'}.items()})
    # Compile the production indexed opener with the experimental catalog
    # bound. The normal copy accepts eleven records; full color adds the
    # scene and atlas by changing that compile-time comparison constant.
    source=(ROOT/'bootfs.c').read_text()
    opener=source[source.index('FRESULT BootFsOpen('):source.index('FRESULT pf_open(')]
    (OUT/'open.c').write_text('''#include "bootfs.h"
#include <avr/pgmspace.h>
#include <string.h>
extern FATFS *FatFs;
extern uint8_t Advance(void),BootFsInvoke(uint8_t);
#define Invoke(address) BootFsInvoke(((address)&255)/2)
'''+opener)
    avr('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles',f'-Wl,-Ttext={sym["Dragon"]:#x}',
        '-Os','-ffunction-sections','-fdata-sections','-I.','-Ikernel','-DGAUNTLET_FULL_COLOR=1',
        '-DFC_PRODUCTION_SPI=1',f'-DFC_RAM_PATTERN_COUNT={len(backgrounds)//32}',
        f'-DFC_PREBAKED_MONSTERS={int(options.live_monsters)}',
        f'-DFC_RECOLOR_TERRAIN={int(options.recolor_terrain)}',
        f'-DFC_TEXTURE_TERRAIN={int(options.texture_terrain)}',
        f'-DFC_JOB_STREAM_USED_BYTES={len(commands)}',
        f'-DFC_LAST_ROW={sym["s240_last_map"]&65535}',f'-DFC_PAIR_DECODE={sym["pair_decode"]}',
        '-Wl,-e,FullColorSceneLoad',*(f'-Wl,--defsym,{a}={b}' for a,b in imports.items()),
        'experiments/full-color/scene-load.S','experiments/full-color/world-map-load.S',
        'experiments/full-color/palette-build.S',stem+'open.c','-o',stem+'probe.elf')
    avr('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin')
    # Dragon and Lobber are unused in this cold-loader fixture. Preserve the
    # following SPI/game helpers and all original BL5/CRC/kernel dependencies.
    code=(OUT/'probe.bin').read_bytes();assert len(code)<=sym['SpiWriteByte1']-sym['Dragon']
    assert not any(sym['Dragon']<=value<sym['Dragon']+len(code) for value in imports.values())
    linked=avr('avr-nm',stem+'probe.elf')
    sizes={v[3]:int(v[1],16) for line in avr('avr-nm','-S',stem+'probe.elf').splitlines()
           if len(v:=line.split())==4}
    original=(FIRMWARE/'GAUNT128.UZE').read_bytes();base=bytearray(original)
    base[512+sym['Dragon']:512+sym['Dragon']+len(code)]=code
    size=struct.unpack_from('<I',base,8)[0]
    struct.pack_into('<I',base,334,zlib.crc32(base[512:512+size]))
    payload=world+backgrounds+commands+lookup+monster_commands
    def make_record(payload):return scene_record(payload,version=6 if options.live_monsters else 4,recolor=options.recolor_terrain,texture=options.texture_terrain)
    record=make_record(payload)
    (OUT/SCENE_NAME).write_bytes(record)
    art=art_record(atlas);(OUT/ART_NAME).write_bytes(art)
    codec=(ROOT/'player_codec.h').read_text()
    sequence=list(map(int,re.search(r'pair_sequence\[257\].*?=\{([^}]+)',codec)[1].split(',')))
    synthetic=bytes((i*37+(i>>8))&255 for i in range(len(payload)))
    cases=[('level9',record,0,payload),('all-byte-values',make_record(synthetic),0,synthetic),
           ('bad-magic',b'BAD!'+record[4:],3,None),
           ('bad-length',record[:4]+struct.pack('<H',len(payload)-1)+record[6:],3,None),
           ('short-header',record[:7],3,None),
           ('short-payload',record[:-1],4,None),
           ('bad-crc',record[:6]+bytes([record[6]^1])+record[7:],5,None),
           ('short-backgrounds',record[:8+SCENE_BYTES+len(backgrounds)-1],4,None),
           ('missing-asset',None,3,None)]
    cases=[(name,'FullColorSceneLoad',data,error,expected) for name,data,error,expected in cases]
    cases += [('atlas','FullColorArtLoad',art,0,atlas),
              ('atlas-short','FullColorArtLoad',art[:-1],4,None),
              ('atlas-high-length','FullColorArtLoad',art[:6]+bytes([art[6]^1])+art[7:],3,None),
              ('atlas-bad-crc','FullColorArtLoad',art[:8]+bytes([art[8]^1])+art[9:],5,None),
              ('atlas-missing','FullColorArtLoad',None,3,None),
              ('ram-128k','FullColorArtLoad',art,6,None)]
    if options.live_monsters:
        cases=[case for case in cases if case[0] in ('level9','all-byte-values','short-payload','bad-crc','ram-128k')]
    rows=[]
    for label,loader,data,error,expected in cases:
        folder=OUT/label;folder.mkdir(exist_ok=True)
        is_art=loader=='FullColorArtLoad'
        image=append_scene(base,record) if is_art else bytes(base)
        if data is not None:image=append_art(image,data) if is_art else append_scene(image,data)
        if data is not None:
            _,offset,count=find(image,ART_NAME if is_art else SCENE_NAME)
            assert image[offset:offset+count]==data
        (folder/'GAUNT128.UZE').write_bytes(image)
        (folder/'Gauntlet.sym').write_text(symbols+'\n'+linked)
        with Calls(folder,folder/'emulator',spiram_pages_mode=3 if error==6 else 4) as c:
            banks=c.call('SpiRamInitGetSize')[0]
            assert banks==(2 if error==6 else 4)
            c.put('gauntlet_spi_banks',banks)
            c.put('s240_enabled',0);c.put('s240_busy',0)
            initial=bytes((i*19+(i>>11)+83)&255 for i in range(banks*65536))
            c.write('SPIRAM',0,initial)
            result,cycles=c.call(loader)
            assert result==error,(label,result,error)
            assert c.api.memory('SRAM',sym['s240_busy'],1)==b'\1',(label,'published incomplete scene')
            actual=c.api.memory('SPIRAM',0,len(initial))
            segments=[(LAYOUT['FC_ATLAS_BASE'],len(atlas))] if is_art else [
                (LAYOUT['FC_WORLD_GRID_BASE'],SCENE_BYTES),
                (LAYOUT['FC_BACKGROUNDS_BASE'],len(backgrounds)),
                (LAYOUT['FC_JOB_STREAM_BASE'],len(commands)),
                (LAYOUT['FC_TERRAIN_LOOKUP_BASE'],len(lookup))]
            if options.live_monsters and not is_art:segments.append((LAYOUT['FC_MONSTER_COMMAND_BASE'],len(monster_commands)))
            guarded=bytearray(actual);wanted=bytearray(initial);offset=0
            for address,count in segments:
                guarded[address:address+count]=initial[address:address+count]
                if expected is not None:wanted[address:address+count]=expected[offset:offset+count]
                offset+=count
            assert guarded==initial,(label,'SPI guards')
            if expected is not None:assert actual==wanted,(label,'payload')
            if error in (2,3,6):assert actual==initial,(label,'write before header/capacity validation')
            # Feed actual SD bytes into the camera/palette adapters. No host
            # write to the SPI scene range supplies any of these outputs.
            if expected is not None and not is_art:
                grid,palette=expected[:3840],expected[3840:SCENE_BYTES]
                for x,y in ((32,280),(39,287),(503,471),(511,479)):
                    c.put('s240_x',x,2);c.put('s240_y',y,2)
                    c.call('FullColorMapWindow')
                    window=bytes(grid[min(59,(y>>3)+row)*64+(((x>>3)+col)&63)] for row in range(25) for col in range(31))
                    assert c.api.memory('SRAM',0x100,744)==window[:744],(label,x,y,'SD camera window')
                    assert c.api.memory('SRAM',sym['s240_last_map'],31)==window[744:]
                    c.call('FullColorPaletteLoad')
                    assert c.api.memory('SRAM',0x400,257)==bytes(palette[i] for i in sequence),(label,'SD palette')
                # Repeat a load after the renderer has borrowed its workspace.
                for address,count in segments:c.write('SPIRAM',address,bytes(count))
                assert c.call('FullColorSceneLoad')[0]==0
                assert c.api.memory('SPIRAM',0,len(initial))==wanted
            rows.append(dict(case=label,status=result,cycles=cycles,minimum_stack_guard=c.minimum_guard))
        print(label,'passed',flush=True)
    assert (FIRMWARE/'GAUNT128.UZE').read_bytes()==original
    result=dict(passed=True,cases=rows,code_bytes=len(code),static_sram_added=0,payload_bytes=len(payload),atlas_bytes=len(atlas),
        scene_file_bytes=len(record),scene_loader_bytes=sum(sizes[n] for n in ('FullColorSceneLoad','FullColorArtLoad','FullColorAssetLoad'))+(56 if options.live_monsters else 50),
        prebaked_monster_bytes=len(monster_commands),
        recolored_terrain=options.recolor_terrain,
        textured_terrain=options.texture_terrain,
        bundle_growth_bytes=len(append_art(append_scene(base,record),art))-len(base),
        actual_resident_bl5=True,debugger_scene_staging=False,full_spi_guards=True,
        sd_camera_window_cases=8,sd_palette_cases=8,
        normal_uze_sha256=hashlib.sha256(original).hexdigest(),
        scope='Native bundled atlas and scatter-loaded scene; gameplay transition callers and full-color game loop remain separate')
    (OUT/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))


if __name__=='__main__':main()
