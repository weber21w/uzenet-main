"""Link a relocatable full-color renderer module with the audited scene data.

This resolves module code/data relocations, imports the existing kernel/game
symbols, and measures actual alignment. It does NOT link or run the complete
game, replace its frontend, or establish an all-level terrain-bank policy.
Run bench_full_color_frame.py --full-hero --world-map to generate the source fixture.
"""
import hashlib
import json
import subprocess
import struct
import argparse
from pathlib import Path

from generate_full_color_line import generate_all
from full_color_spi_layout import describe as describe_spi_layout,build_profile

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/full-color-256k/renderer-link'


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--live-monsters',action='store_true')
    parser.add_argument('--recolor-terrain',action='store_true')
    parser.add_argument('--texture-terrain',action='store_true')
    options=parser.parse_args()
    global OUT
    if options.live_monsters:OUT=ROOT/'build/full-color-256k/renderer-live'
    assert not options.recolor_terrain or options.live_monsters,'Recolor preview requires --live-monsters'
    if options.recolor_terrain:OUT=ROOT/'build/full-color-256k/renderer-recolor'
    assert not options.texture_terrain or options.live_monsters,'Texture preview requires --live-monsters'
    assert not(options.texture_terrain and options.recolor_terrain)
    if options.texture_terrain:OUT=ROOT/'build/full-color-256k/renderer-texture'
    OUT.mkdir(parents=True, exist_ok=True)
    symbols = {v[2]: int(v[0], 16) for line in (ROOT / 'default/Gauntlet.sym').read_text().splitlines()
               if len(v := line.split()) == 3}
    fixture = ROOT / 'build/full-color-256k/frame-probe'
    result = json.loads((fixture / 'result-full-hero.json').read_text())
    assert result['passed'] and result['primary_hero_replaced']
    assert result.get('world_map'), 'Regenerate source fixture with --full-hero --world-map'
    assert result.get('world_pattern_encoding')=='render-ready-flash-v2', \
        'Regenerate source fixture with --full-hero --world-map for FCM2 pattern IDs'
    flash_count, ram_count = result['scene']['flash_patterns'], result['scene']['ram_patterns']
    fixture_rom = (fixture / 'link-source.uze').read_bytes()
    assert hashlib.sha256(fixture_rom).hexdigest() == result['probe_uze_sha256'], \
        'Regenerate the source fixture with bench_full_color_frame.py --full-hero'
    rom = fixture_rom[512:]
    job_stream_bytes=sum(rom[0x6502:0x6500+ram_count*3:3])

    def avr(*args):
        return subprocess.check_output(['wsl', '--exec', *args], cwd=ROOT, text=True)

    def rel(path):
        return path.relative_to(ROOT).as_posix()

    # Exact bytes exercised by the native fixture. Linker symbols replace its
    # arbitrary ROM addresses. Only alias/pair pages and terrain require alignment.
    assets = [('terrain', 0x4000, 4096), ('hero_pair_remap', 0x6c00, 256),
              ('pair_decode', 0x6200, 256),
              ('pair_encode', 0x6300, 256), ('background_alias', 0x6900, ram_count),
              ('jobs', 0x6500, ram_count * 3), ('hud_font', 0x5000, 147)]
    live_floor=0
    single_background=None
    if options.live_monsters:
        from full_color_recolor import live_scene as make_live_scene
        live_scene=make_live_scene(recolor=options.recolor_terrain,texture=options.texture_terrain)
        from full_color_live_assets import build_live_assets
        live_assets=build_live_assets(live_scene)
        live_floor=live_assets['floor_index']
        available=[i for i,v in enumerate(live_assets['available']) if v!=255]
        admitted=live_assets['actor_backgrounds']
        assert all(index in available for index in admitted)
        if admitted==[live_floor]:single_background=live_floor
        from full_color_scene_asset import scene_record
        unused_commands=(fixture/'level9-overlays-fixture.dat').read_bytes()
        assert len(unused_commands)==job_stream_bytes
        live_payload=(live_assets['grid']+live_assets['palette']+live_assets['backgrounds']+
                      unused_commands+live_assets['lookup']+live_assets['monster_commands'])
        (OUT/'FCLEVEL.DAT').write_bytes(scene_record(live_payload,version=6,recolor=options.recolor_terrain,texture=options.texture_terrain))
        if options.recolor_terrain:(OUT/'terrain-recolor.json').write_text(json.dumps(live_scene['recolor_report'],indent=2)+'\n')
        if options.texture_terrain:(OUT/'terrain-texture.json').write_text(json.dumps(live_scene['texture_report'],indent=2)+'\n')
        assets=[(name,at,64 if name=='background_alias' else count) for name,at,count in assets if name!='jobs']
        if single_background is not None:assets=[item for item in assets if item[0]!='background_alias']
    source = []
    for name, address, length in assets:
        source += [f'.section .fc_{name},"a",@progbits', f'.global fc_{name}', f'fc_{name}:']
        if name=='hud_font':
            full_font=rom[address:address+376]
            assert len(full_font)==376 and all(full_font[i*8+7]==0 for i in range(47))
            data=b''.join(full_font[i*8:i*8+7] for i in (*range(20),46))
        elif (options.recolor_terrain or options.texture_terrain) and name=='terrain':data=live_scene['flash']
        elif (options.recolor_terrain or options.texture_terrain) and name=='hero_pair_remap':data=live_scene['hero_pair_remap']
        elif options.live_monsters and name=='background_alias':data=live_assets['available']
        else:data = rom[address:address + length]
        assert len(data) == length
        if name == 'jobs':
            # Streaming consumes the packet sequentially; offsets are unused.
            data = data[2::3]
        source += ['.byte ' + ','.join(map(str, data[i:i + 16])) for i in range(0, len(data), 16)]
    (OUT / 'assets.S').write_text('\n'.join(source) + '\n')
    refresh='''/* Renderer-only scheduling adapter, no gameplay/network calls. */
.section .text.FullColorSceneRefresh,"ax",@progbits
.global FullColorSceneInit,FullColorSceneRefresh,fc_scene_refresh,fc_allocation_done,fc_tile_blend_done,fc_piece_job_done
FullColorSceneInit:
    ldi r24,1
    sts fc_busy,r24
    call FullColorPaletteLoad
fc_scene_refresh:
FullColorSceneRefresh:
    ldi r24,1
    sts fc_busy,r24
    call FullColorWindowLoad
    call FullColorWindowAllocate
fc_allocation_done:
    call FullColorTileJobs
fc_tile_blend_done:
    call FullColorHeroJob
fc_piece_job_done:
    call FullColorHudRefresh
    sts fc_busy,r1
    ret
'''
    if options.live_monsters:
        refresh=refresh.replace('    call FullColorWindowAllocate\n','')
        refresh=refresh.replace('    call FullColorTileJobs\n','''    call FullColorLiveMonsters
    tst r25
    breq 1f
    lds r18,fc_missed
    inc r18
    sts fc_missed,r18
1:
''')
    (OUT/'refresh.S').write_text(refresh)
    generate_all(OUT / 'compact-all.S', runtime=True)
    definitions = {
        'FC_RUNTIME_ENTRY': 1, 'FC_PRODUCTION_SPI': 1, 'FC_FULL_HERO': 1, 'FC_LIVE_HERO': 1, 'FC_DISPATCH_CYCLES': 1024, 'FC_WORLD_MAP': 1,
        'FC_TIMED_ENTRY': 'fc_frame_timed_line', 'FC_TAIL_PADDING': 57,
        'FC_LAST_MAP': 's240_last_map', 'FC_LAST_ROW': 's240_last_map', 'FC_ENTRY_WAIT': 1327,
        'FC_FLASH_COUNT': flash_count, 'FC_RAM_PATTERN_COUNT': ram_count,
        'FC_BACKGROUND_GROUP_COUNT': ram_count, 'FC_BACKGROUND_ALIAS': 'fc_background_alias',
        'FC_JOB_STREAM_USED_BYTES':job_stream_bytes,
        'FC_PIECE_FIRST_SLOT': ram_count, 'FC_PIECE_SOURCE': '0x5a0', 'FC_PIECE_SLOTS': '0x5c8',
        'FC_HERO_PAIR_REMAP': 'fc_hero_pair_remap',
        'FC_FLASH_TILES': 'fc_terrain', 'FC_PAIR_DECODE': 'fc_pair_decode', 'FC_PAIR_ENCODE': 'fc_pair_encode',
        'FC_STREAMED_JOBS': 1, 'FC_SHARED_STREAM_BEGIN': 1, 'FC_JOB_LENGTHS_ONLY': 1, 'FC_JOB_REMAP': 'fc_jobs', 'FC_JOB_COUNT': ram_count,
        'FC_HUD_FONT': 'fc_hud_font', 'GAUNTLET_FULL_COLOR': 1, 'GAUNTLET_TAS_COMPAT': 0,
        'FC_HUD_SHARED_FONT':1,'FC_HUD_LETTERS':'error_font',
        'GAUNTLET_DIAGNOSTICS': 0, 'GAUNTLET_UZENET': 1, 'GAUNTLET_BL5': 1,
        'FC_HUD_PIXELS_ONLY': 1, 'FC_FRONT_PADDING': 24, 'FC_FRONT_ENTRY_WAIT': 1090,
        'FC_PAUSE_ENTRY_WAIT': 1082, 'FC_PRIME_FIXED_ZERO': 1,
        'GAUNTLET_STREAM': 1, 'GAUNTLET_PASSWORDS': 0,
    }
    flags = [f'-D{k}={v}' for k, v in definitions.items()]
    if options.live_monsters:
        definitions.update(FC_RAM_PATTERN_COUNT=64,FC_PIECE_FIRST_SLOT=54,FC_HERO_BACKGROUND_INDEX=live_floor,FC_PREBAKED_MONSTERS=1,FC_COMPACT_HERO=1)
        if options.recolor_terrain:definitions['FC_RECOLOR_TERRAIN']=1
        if options.texture_terrain:definitions['FC_TEXTURE_TERRAIN']=1
        if single_background is not None:
            definitions.update(FC_SINGLE_BACKGROUND_PATTERN=single_background,FC_PREPARED_HERO_BACKGROUND=1)
        flags=[f'-D{k}={v}' for k,v in definitions.items()]
    names = ['timed-line', 'hud-line', 'hud-handoff', 'world-loop', 'frame-entry',
             'color-tile-load', 'window-load', 'window-allocate', 'background-load',
             'tile-blend-mask', 'tile-jobs', 'tile-stream', 'piece-blend-pairs',
             'piece-project', 'piece-job', 'hero-source', 'hero-job', 'hud-build', 'hud-adapter',
             'front-pixels', 'front-line', 'front-frame', 'prime-rows', 'pause-convert', 'pause-frame',
             'service-frame', 'render-dispatch', 'palette-build', 'scene-load','terrain-stamp']
    sources = [ROOT / 'experiments/full-color' / f'{name}.S' for name in names]
    if options.live_monsters:
        sources.extend(ROOT/'experiments/full-color'/f'{name}.S' for name in ('live-monsters','monster-encoded-source','monster-aligned-blend'))
    # Compile the production view entry and its unchanged context swap. The
    # old swap's ROM address is displaced by this disposable module overlay.
    swap_source=(ROOT/'actor-probes.S').read_text()
    swap_source=swap_source[swap_source.index('.section .text.PlayerSwap,'):]
    (OUT/'player-swap.S').write_text(swap_source)
    swap_fields=[]
    for line in swap_source.split('.Lswap_fields:\n',1)[1].splitlines():
        if '.word ' in line:swap_fields.extend(line.split('.word ',1)[1].split(','))
    assert len(swap_fields)==26
    swap_table_bytes=len(swap_fields)*2
    sources += [ROOT / 'foreground.S', ROOT / 'menu.S', ROOT / 'frame-helpers.S',
                OUT/'player-swap.S', OUT / 'compact-all.S', OUT / 'refresh.S', OUT / 'assets.S']
    objects = []
    # Foreground calls may shorten, but raster and dispatch timing is fixed.
    # The same R_AVR_16_PM instruction wrapper seals the normal game kernel.
    fixed_calls={'timed-line','hud-line','hud-handoff','world-loop','frame-entry',
                 'front-pixels','front-line','front-frame','pause-frame','service-frame','render-dispatch'}
    for path in sources:
        obj = OUT / (path.stem + '.o')
        sealed=['-include','fixed-raster-calls.h'] if path.stem in fixed_calls else []
        avr('avr-gcc', '-mmcu=atmega644', '-c', '-include', 'avr/io.h',
            *sealed,'-I.', '-Iexperiments/full-color', *flags, rel(path), '-o', rel(obj))
        objects.append(rel(obj))

    # Use the actual indexed opener with the experimental thirteen-record
    # bound. Replace its normal counterpart once in the conditional estimate.
    bootfs=(ROOT/'bootfs.c').read_text()
    opener=bootfs[bootfs.index('FRESULT BootFsOpen('):bootfs.index('FRESULT pf_open(')]
    (OUT/'open.c').write_text('''#include "bootfs.h"
#include <avr/pgmspace.h>
#include <string.h>
extern FATFS *FatFs;
extern uint8_t Advance(void),BootFsInvoke(uint8_t);
#define Invoke(address) BootFsInvoke(((address)&255)/2)
'''+opener)
    avr('avr-gcc','-mmcu=atmega644','-c','-Os','-ffunction-sections','-fdata-sections',
        '-I.','-Ikernel',*flags,rel(OUT/'open.c'),'-o',rel(OUT/'open.o'))
    objects.append(rel(OUT/'open.o'))
    imports = {name: symbols[name] for name in ('player_keys', 'player_bombs', 'player_notice',
               'player_rank', 'player_health', 'player_treasure', 's240_hud_map', 's240_last_map',
               'SpiRamReadInto','hud_valid','s240_workspace','pf_mount','ReadExact','StreamAsset','error_font',
               'FatFs','Advance','BootFsInvoke','pf_lseek','memcmp_P','memcpy','gauntlet_spi_banks',
               'SpiRamReadU8','SpiRamWriteU8','ReadWorldRow','__prologue_saves__','__epilogue_restores__')}
    imports.update({alias: symbols[name] for alias, name in {
        'fc_yfine': 's240_yfine', 'fc_xfine': 's240_fine', 'fc_sync_flags': 'sync_flags',
        'fc_hsync_pulse': 'hsync_pulse', 'fc_actor_px': 'player_px', 'fc_actor_py': 'player_py',
        'fc_camera_x': 's240_x', 'fc_camera_y': 's240_y', 'fc_actor_class': 'player_class',
        'fc_actor_pose': 'player_pose'}.items()})
    for field in swap_fields:
        name=field.split('+')[0]
        imports[name]=symbols[name]
    imports.update({name:symbols[name] for name in ('other','view_player')})
    imports['fc_render_lines']=symbols['render_lines_count']
    imports.update({alias:symbols[name] for alias,name in {
        'fc_enabled':'s240_enabled','fc_busy':'s240_busy','fc_missed':'s240_missed',
        'fc_frames':'s240_frames','fc_speech_refill':'SpeechRefill'}.items()})
    imports.update({alias: symbols[name] for alias,name in {
        'fc_front_hsync_spi':'s240_hsync_spi','fc_front_address':'s240_address',
        'fc_front_map_rows':'s240_map_rows'}.items()})
    imports['s240_cache'] = 0x600
    # Keep this module separate from the game while proving all its internal
    # relocations. External functions/globals retain the current game addresses.
    layout = '''SECTIONS {
 .text 0xa000 : {
   *(.fc_terrain)
   *(.fc_hero_pair_remap)
   *(.fc_pair_decode)
   *(.fc_pair_encode)
   *(.fc_background_alias)
   *(.fc_jobs)
   *(.fc_hud_font)
   . = ALIGN(2);
   *hud-handoff.o(.text)
   KEEP(*world-loop.o(.text))
   *(.text) *(.text.*) *(.progmem*)
 }
 /DISCARD/ : { *(.comment) *(.note*) }
}
ASSERT((fc_terrain % 512) == 0, "Terrain row bank alignment")
ASSERT((fc_hero_pair_remap % 256) == 0, "Hero pair remap page alignment")
ASSERT((fc_pair_decode % 256) == 0, "Pair decoder page alignment")
ASSERT((fc_pair_encode % 256) == 0, "Pair encoder page alignment")
ASSERT((fc_background_alias % 256) == 0, "Background alias page alignment")
ASSERT(fc_hud_handoff_end == fc_world_loop, "HUD must fall directly into the counted world loop")
ASSERT((fc_hud_handoff % 2) == 0, "Instructions must follow assets on an even byte boundary")
ASSERT(SIZEOF(.text) < 61440, "Renderer alone exceeds application budget")
'''
    (OUT / 'renderer.ld').write_text(layout)
    if single_background is not None:
        layout='\n'.join(line for line in layout.splitlines() if not line.startswith('ASSERT((fc_background_alias'))+'\n'
        (OUT/'renderer.ld').write_text(layout)
    elf = OUT / 'renderer.elf'
    avr('avr-gcc', '-mmcu=atmega644', '-nostdlib', '-nostartfiles',
        '-Wl,--gc-sections', '-Wl,--relax', '-Wl,--no-undefined', '-Wl,-e,FullColorSceneInit', '-Wl,-u,fc_frame_entry',
        '-Wl,-u,FullColorFrontFrame',
        '-Wl,-u,FullColorPauseConvert','-Wl,-u,FullColorPauseFrame','-Wl,-u,PauseMenu',
        '-Wl,-u,FullColorRender',
        '-Wl,-u,FullColorSceneLoad','-Wl,-u,FullColorArtLoad',
        '-Wl,-u,DrawPlayerView',
        '-Wl,-u,LevelRestorePart',
        f'-Wl,-T,{rel(OUT / "renderer.ld")}', f'-Wl,-Map={rel(OUT / "renderer.map")}',
        *(f'-Wl,--defsym,{name}={value}' for name, value in imports.items()),
        *objects, '-o', rel(elf))
    nm = avr('avr-nm', '-S', rel(elf))
    function_sizes={v[3]:int(v[1],16) for line in nm.splitlines() if len(v:=line.split())==4}
    (OUT / 'renderer.sym').write_text(avr('avr-nm', '-n', rel(elf)))
    avr('avr-objcopy', '-O', 'binary', rel(elf), rel(OUT / 'renderer.bin'))
    # Old binutils retains undefined symbol-table entries from discarded
    # foreground sections. --no-undefined checks retained relocations at link.
    sizes = list(map(int, avr('avr-size', rel(elf)).splitlines()[1].split()[:3]))
    assert sizes[1:] == [0, 0], 'Renderer module must not allocate extra static SRAM'
    assert all(not 0xa000<=address<0xa000+sizes[0] for address in imports.values()), \
        'Fixture overlay displaces an imported dependency'
    placed = {}
    for line in nm.splitlines():
        v = line.split()
        if v and v[-1] in {f'fc_{a[0]}' for a in assets}:
            placed[v[-1]] = int(v[0], 16)
    assert len(placed) == len(assets)
    shared_names = ('HudDraw', 'HudInventoryText', 'Decimal', 'DecimalAscii', 'DivideByTen','PauseMenu','BootFsOpen',
                    'DrawPlayerView','PlayerViewSwap','PlayerSwap','LevelRestorePart')
    shared = {v[3]: int(v[1], 16) for line in nm.splitlines()
              if len(v := line.split()) == 4 and v[3] in shared_names}
    old_nm = avr('avr-nm', '-S', 'default/Gauntlet.elf')
    old_shared = {v[3]: int(v[1], 16) for line in old_nm.splitlines()
                  if len(v := line.split()) == 4 and v[3] in shared_names}
    assert set(shared) == set(old_shared)
    # PlayerSwap's size excludes its trailing pointer table. Verify the
    # baseline actually contains these bytes before crediting their removal.
    expected_swap_table=b''.join(struct.pack('<H',
        (symbols[field.split('+')[0]]+sum(int(part,0) for part in field.split('+')[1:]))&0xffff)
        for field in swap_fields)
    old_rom=(ROOT/'default/Gauntlet.bin').read_bytes()
    old_table=symbols['PlayerSwap']+old_shared['PlayerSwap']
    assert old_rom[old_table:old_table+swap_table_bytes]==expected_swap_table
    front_names=('FullColorFrontPixels','FullColorFrontLine','FullColorFrontFrame')
    front={v[3]:int(v[1],16) for line in nm.splitlines()
           if len(v:=line.split())==4 and v[3] in front_names}
    assert set(front)==set(front_names)
    pause_names=('FullColorPauseConvert','FullColorPauseFrame','PauseMenu')
    pause={v[3]:int(v[1],16) for line in nm.splitlines()
           if len(v:=line.split())==4 and v[3] in pause_names}
    assert set(pause)==set(pause_names)
    baseline_sizes = list(map(int, avr('avr-size', 'default/Gauntlet.elf').splitlines()[1].split()[:3]))
    baseline = sum(baseline_sizes[:2])
    old_span = symbols['__vector_13'] - symbols['s240_render']
    measured = dict(
        build_profile=build_profile(),
        scope='Linked renderer module and one scene; NOT a complete game link or flash-fit proof',
        live_monsters=options.live_monsters,
        single_background_specialization=single_background,
        encodable_native_backgrounds=available if options.live_monsters else None,
        admitted_actor_backgrounds=admitted if options.live_monsters else None,
        module_flash_bytes=sizes[0], static_sram_added=0,
        fixture_flash_origin=0xa000,
        production_spi_layout=describe_spi_layout(),lower_128k_reserved=True,
        shared_scroll_head_bytes=function_sizes['FullColorHeadDecode'],scroll_head_stack_bytes=2,
        dispatch_cycles=1024,dispatch_bytes=int(avr('avr-size',rel(OUT/'render-dispatch.o')).splitlines()[1].split()[0]),
        frontend_raster_bytes=front, frontend_raster_total=sum(front.values()),
        service_raster_bytes=int(avr('avr-size',rel(OUT/'service-frame.o')).splitlines()[1].split()[0]),
        palette_adapter_bytes=sum(function_sizes[n] for n in ('FullColorPaletteBuild','FullColorPaletteLoad')),
        palette_adapter_object_bytes=int(avr('avr-size',rel(OUT/'palette-build.o')).splitlines()[1].split()[0]),
        scene_loader_object_bytes=int(avr('avr-size',rel(OUT/'scene-load.o')).splitlines()[1].split()[0]),
        scene_loader_bytes=sum(function_sizes[n] for n in ('FullColorSceneLoad','FullColorArtLoad','FullColorAssetLoad'))+(56 if options.live_monsters else 50),
        scene_loader_body_bytes=sum(function_sizes[n] for n in ('FullColorSceneLoad','FullColorArtLoad','FullColorAssetLoad')),
        scene_loader_descriptor_bytes=56 if options.live_monsters else 50,scene_overlay_bytes=job_stream_bytes,
        terrain_stamp_bytes=function_sizes['FullColorTerrainStamp'],
        monster_source_adapter_bytes=function_sizes.get('FullColorMonsterSource',0),
        encoded_monster_source_bytes=function_sizes.get('FullColorMonsterEncodedSource',0),
        aligned_monster_blend_bytes=function_sizes.get('FullColorMonsterBlend',0),
        composite_monster_copy_entry_bytes=function_sizes.get('FullColorMonsterCopy',0),
        scene_format='FCT6' if options.texture_terrain else 'FCR6' if options.recolor_terrain else 'FCM6' if options.live_monsters else 'FCM4',
        recolored_terrain=options.recolor_terrain,
        textured_terrain=options.texture_terrain,
        prebaked_monster_spi_bytes=7680 if options.live_monsters else 0,
        live_monster_bytes={name:function_sizes[name] for name in ('FullColorLiveMonsters','FullColorMonsterDraw') if name in function_sizes},
        hud_builder_bytes=function_sizes['fc_hud_build'],hud_font_bytes=147,shared_alphabet_bytes=130,
        foreground_link_relaxation=True,raster_calls_fixed_width=True,
        pause_adapter_bytes=pause,
        asset_bytes=sum(a[2] if a[0]!='jobs' else a[2]//3 for a in assets), asset_addresses=placed,
        linked_hud_and_formatter_bytes=shared, replaced_existing_hud_and_formatter_bytes=old_shared,
        view_bridge_bytes={name:function_sizes[name] for name in ('DrawPlayerView','PlayerViewSwap','PlayerSwap')},
        replaced_existing_swap_table_bytes=swap_table_bytes,
        reused_existing_codec_bytes=512,
        incremental_module_bytes=sizes[0] - sum(old_shared.values()) - swap_table_bytes - 512,
        baseline_flash=baseline, legacy_raster_span=old_span,
        conditional_replace_legacy_span=baseline - old_span + sizes[0] - sum(old_shared.values()) - swap_table_bytes - 512,
        caveats=['Legacy frontend/raster callers still require conversion before the old span can be removed.',
                 'BL5 scene loading is included; game transition callers and other full-color asset loaders still require integration.',
                 'The module contains the production opener compiled for thirteen assets, replacing the normal opener in the estimate.',
                 'The production view entry and full context swap replace their baseline functions and verified 52-byte pointer table once.',
                 'The conditional estimate reuses the existing 512-byte pair codec and replaces the HUD draw/formatter functions once.',
                 'Compact HUD reuses the existing 130-byte alphabet outside the replaced raster span; that alphabet is not subtracted from the baseline.',
                 'External kernel/global addresses imported from existing ELF; whole-game relocation remains untested.',
                 'All-level terrain bank selection, complete actor coverage/clipping and gameplay/network timing remain open.',
                 'Terrain restoration returns an unavailable-pattern status atomically; playable game callers must handle it and prove bank coverage for all dynamic states.',
                 'World-only speech refill is timed and tested; modal callers still own SpeechPause and foreground layout publication.'])
    (OUT / 'result.json').write_text(json.dumps(measured, indent=2) + '\n')
    print(json.dumps(measured, indent=2))


if __name__ == '__main__':
    main()
