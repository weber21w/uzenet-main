"""Build one internal course image. Use campaign.py for the deployable UZE."""
import hashlib,json,re,shutil,subprocess,sys,os
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];MANAGER=len(sys.argv)>1 and sys.argv[1]=='manager';COURSE=0 if MANAGER else int(sys.argv[1]) if len(sys.argv)>1 else 0;USE_LTO=COURSE in (1,2,3,5);OUT=ROOT/('build/manager'if MANAGER else f'build/course-{COURSE}')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    OUT.mkdir(parents=True,exist_ok=True)
    from network_compat import generate as compatibility
    compatibility()
    from local_catalog import generate
    generate(ROOT,-1 if MANAGER else COURSE,OUT/'bound_catalog.h')
    from pack_masks import generate as masks
    masks(ROOT,COURSE)
    OUT.mkdir(parents=True,exist_ok=True);assets=ROOT/f'assets/course-{COURSE}';slots=(51 if COURSE==3 else 46) if not MANAGER and COURSE in(2,3)else 39
    pair_bytes=int(re.search(r'^#define DIRECT_PAIR_BYTES (\d+)',(assets/'config.h').read_text(),re.M)[1])
    if MANAGER:
        sizes=[];crcs=[]
        for c in range(6):
            cfg=(ROOT/f'assets/course-{c}/config.h').read_text()
            sizes.append(int(re.search(r'DIRECT_SPI_BYTES (\d+)',cfg)[1])if c else 0)
            crcs.append(int(re.search(r'DIRECT_SPI_CRC (0x[0-9a-fA-F]+|[0-9]+)',cfg)[1],0)if c else 0)
        (OUT/'manager_assets.h').write_text('static const uint16_t manager_sizes[6] PROGMEM={'+','.join(map(str,sizes))+'};\nstatic const uint32_t manager_crcs[6] PROGMEM={'+','.join(str(v)+'UL'for v in crcs)+'};\n')
    subprocess.run(['c++','-O3',str(ROOT/'tools/packrom/packrom.cpp'),'-o',str(OUT/'packrom')],check=True)
    kernel=ROOT/'kernel';sources=ROOT/'src'
    # Four-channel audio retains the 66/135/54-cycle sync paths.
    mixer=sources/'mixer.s'
    aliases='.global mm_frame_work\n.set mm_frame_work,vram+0\n.global mm_overlay_work\n.set mm_overlay_work,vram+136\n'
    aliases+='\n.global direct_pair_lut\n.set direct_pair_lut,0x800900\n.global direct_pair_encode\n.set direct_pair_encode,0x800a00\n.global direct_pair_keys\n.set direct_pair_keys,0x800b00\n'
    if slots>=46:
        aliases=aliases[:aliases.index('\n.global direct_pair_lut')]
        aliases+='\n.global direct_pair_lut\n.set direct_pair_lut,0x800a00\n.global direct_pair_encode\n.set direct_pair_encode,0x800b00\n.global direct_pair_keys\n.set direct_pair_keys,0x800980\n'
        aliases+='\n.global direct_original_low\n.set direct_original_low,0x800384\n.global direct_original_high\n.set direct_original_high,0x800960\n.global direct_pose_limits\n.set direct_pose_limits,0x800972\n'
    if slots==51:
        aliases=aliases[:aliases.index('\n.global direct_pair_keys')]
        aliases+='\n.global direct_original_low\n.set direct_original_low,0x800384\n.global direct_original_high\n.set direct_original_high,0x800c00\n.global direct_pose_limits\n.set direct_pose_limits,0x800c17\n'
        aliases+='\n.global direct_tile_refs\n.set direct_tile_refs,0x80034c\n.global direct_shared_merges\n.set direct_shared_merges,0x80037f\n.global direct_cow_copies\n.set direct_cow_copies,0x800380\n'
        aliases+='\n.global direct_tile_heads\n.set direct_tile_heads,0x800c4e\n.global direct_shadow_ids\n.set direct_shadow_ids,0x800314\n'
    if slots==39:aliases+='\n.global direct_dirty_cells\n.set direct_dirty_cells,0x8008a0\n'
    (OUT/'mixer_aliases.S').write_text(aliases)
    link=(kernel/'uzebox_linkscript.x').read_text();link=link.replace('LENGTH = 128K','LENGTH = 60K').replace('ORIGIN = 0x800060, LENGTH = 0xffa0','ORIGIN = 0x800100, LENGTH = 4K')
    assert link.count('    *(.uze_data_origin)')==1;link=link.replace('    *(.uze_data_origin)','')
    # Put the aligned UART ring first; avoid a second alignment hole inside BSS.
    link=link.replace('    *(.bss)\n','    *(.bss.net_rx)\n    *(.bss)\n')
    if slots==51:link=link.replace('    *(.bss.net_rx)\n','    *(.bss.mm_zero_gap)\n    *(.bss.net_rx)\n')
    at=link.index('  .data\t');link=link[:at]+'''  .noinit (NOLOAD) :
  { PROVIDE (__noinit_start = .); KEEP(*(.uze_data_origin)) *(.noinit*) PROVIDE (__noinit_end = .); } > data
'''+link[at:]
    at=link.index('  /* Global data not cleared after reset.  */');end=link.index('  .eeprom',at);link=link[:at]+'  _end = .;\n  PROVIDE (__heap_start = .);\n'+link[end:]
    link+='\nASSERT(__data_load_end<=61440,"Direct renderer exceeds application flash")\nASSERT(_end<=0x801000,"Direct renderer must retain256 stack bytes")\n'
    if slots==51:
        link+='\nASSERT(ram_tiles==0x8003a0,"51 tile base")\nASSERT(ABSOLUTE(ram_tiles) + 51*32==ABSOLUTE(direct_pair_lut),"51 tiles before colors")\nASSERT(ABSOLUTE(__data_start)==0x800c20,"original IDs before application")\nASSERT(direct_original_high + 23==direct_pose_limits,"51 original IDs")\nASSERT(direct_pose_limits + 8<=0x800c20,"spring limits")\n'
        link+='\nASSERT(ABSOLUTE(vram) + 532 == ABSOLUTE(direct_shadow_ids),"shadow after visible map")\nASSERT(ABSOLUTE(direct_shadow_ids) + 51 <= ABSOLUTE(direct_tile_refs),"shadow before tile references")\nASSERT(ABSOLUTE(direct_tile_refs) >= ABSOLUTE(vram) + 588,"tile refs after visible map")\nASSERT(direct_cow_copies < direct_original_low,"tile metadata before originals")\nASSERT(ABSOLUTE(mm_world_rng_work) + 2 <= ABSOLUTE(direct_tile_heads),"hash heads after RNG scratch pointer")\nASSERT(ABSOLUTE(direct_tile_heads) + 16 <= ABSOLUTE(net_rx),"hash heads before aligned RX ring")\n'
    elif slots==46:
        link+='\nASSERT(ram_tiles==0x8003a0,"46 tile base")\nASSERT(ram_tiles + 46*32==direct_original_high,"46 tiles before originals")\nASSERT(ABSOLUTE(__data_start)==0x800c00,"application start")\n'
    (OUT/'application.x').write_text(link)
    from view_config import height
    view_height=height(COURSE,MANAGER);view_line=(264-view_height)//2
    if COURSE==3 and not MANAGER:
        visible_bytes=int(re.search(r'DIRECT_VRAM_BYTES (\d+)',(assets/'config.h').read_text())[1])
        assert 28*((view_height+6)//8+1)<=visible_bytes,'Aerial viewport exceeds its fixed visible-map allocation'

    defs=['-DDIRECT_VIEW_HEIGHT='+str(view_height),'-DDIRECT_VIEW_LINE='+str(view_line),'-DMM_MOTION_COORD24=1','-DVRAM_TILES_V='+str(23 if slots>=46 else 25),'-DVIDEO_MODE=3','-DSCROLLING=0','-DVRAM_TILES_H=28','-DSCREEN_TILES_V='+str((view_height+7)//8),'-DFIRST_RENDER_LINE='+str(view_line),'-DRAM_TILES_COUNT='+str(slots),'-DMAX_SPRITES=0','-DSPRITES_AUTO_PROCESS=0','-DRTLIST_ENABLE=0','-DRT_ALIGNED=1','-DINTRO_LOGO=0','-DSOUND_MIXER=3','-DCUSTOM_SOUND_MIXER=1','-DNO_CHANNELS=1','-DMM_WORLD_LOCAL_LIVE=1','-DMM_AUDIO_SPI=1','-DMM_AUDIO_STAGED=1','-DMM_AUDIO_RESIDENT=1','-DMM_AUDIO_GAME_HOOKS=1','-DMM_COMPACT_SURFACE_OPS=1','-DENABLE_MIXER=0','-DAUDIO_OUT_HSYNC_CYCLES=135','-DAUDIO_OUT_VSYNC_CYCLES=66','-DNO_EEPROM_FORMAT=1','-DUART=0','-DCONTROLLERS_VSYNC_READ=1']
    flags=['-mmcu=atmega644','-DF_CPU=28636360UL','-Os','-Werror=implicit-function-declaration','-std=gnu99','-ffunction-sections','-fdata-sections','-mcall-prologues','-fno-strict-aliasing',*defs,'-I'+str(OUT),'-I'+str(kernel),'-I'+str(ROOT/'generated'),'-I'+str(ROOT/'simulation'),'-I'+str(assets),'-I'+str(ROOT/'assets'),'-DDIRECT_COURSE='+str(COURSE)]
    flags+=['-DMM_MANAGER_APP=1'if MANAGER else '-DMM_RUNTIME_APP=1']
    flags+=['-I'+str(ROOT/'network'),'-I'+str(sources),'-DROLLBACK_WINDOW=0']
    if not MANAGER:
        flags+=['-DMM_CAMPAIGN_NET=1']
        flags=[v.replace('AUDIO_OUT_HSYNC_CYCLES=135','AUDIO_OUT_HSYNC_CYCLES=175')for v in flags]
    if slots==51:flags+=['-DMM_WORLD_ZERO_CACHE_BSS=1']
    if USE_LTO:flags+=['-flto']
    import importlib.util
    mode_source=kernel/'videoMode3/videoMode3core.s'
    spec=importlib.util.spec_from_file_location('packed_kernel',sources/'kernel.py');module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module);mode=module.generate(mode_source,view_height)
    custom_mode=OUT/'videoMode3_scroll.s';custom_mode.write_text(mode)
    if slots>=46:custom_mode.write_text(custom_mode.read_text().replace('.balign 64','.balign 32'))
    video=(kernel/'uzeboxVideoEngineCore.s').read_text();assert video.count('#include VMODE_ASM_SOURCE')==1
    video=video.replace('#include VMODE_ASM_SOURCE','#include "'+str(custom_mode)+'"')
    custom_video=OUT/'uzeboxVideoEngineCore_scroll.s';custom_video.write_text(video)
    units=[('renderer' ,sources/'renderer.c','c'),('copy_tile',sources/'copy_tile.S','assembler-with-cpp'),('assets',assets/'assets.c','c'),('tiles',assets/'tiles.S','assembler-with-cpp'),('core',kernel/'uzeboxCore.c','c'),('videoc',kernel/'uzeboxVideoEngine.c','c'),('video',custom_video,'assembler-with-cpp'),('mixer',mixer,'assembler-with-cpp'),('mixer_aliases',OUT/'mixer_aliases.S','assembler')]
    units += [('packed_tiles',sources/'packed_tiles.c','c'),('packed_reset',sources/'packed_reset.S','assembler-with-cpp'),('packed_blit',sources/'packed_blit.S','assembler-with-cpp'),('audio_native',sources/'audio_native.c','c'),('apu_synth',sources/'apu_synth.c','c'),('audio_assets',ROOT/'generated/audio_assets.c','c'),('audio',sources/'audio.c','c'),('apu_divide',sources/'apu_timer_divide.S','assembler-with-cpp')]
    # Native simulation and the single-UZE cold loader share these headers.
    simdir=ROOT/'simulation'
    boot_sources=ROOT/'storage'
    simnames=['motion','player_motion','sim','spi_terrain','campaign_rules','respawn','world','world_history','actor_spawn','actor_spring','springs','actor_black','actor_black_motion','actor_black_defeat','actor_black_control','actor_contact','player_contact','actor_hazard40','actor_player_contact','actor_transition','actor_npc35_controller','native_rng_schedule','actor_silly','silly_commit','actor_enemy','player_enemy']
    units += [('sim_'+n,simdir/(n+'.c'),'c') for n in simnames]
    units += [('presentation',sources/'presentation.c','c'),('shatter_cells',sources/'shatter_cells.c','c')]
    if COURSE in (3,5):units += [('cache_rows',sources/'cache_rows.S','assembler-with-cpp')]
    if COURSE==3 and not MANAGER:units += [('tile_share',sources/'tile_share.c','c'),('tile_share_hash',sources/'tile_share_hash.S','assembler-with-cpp')]
    if COURSE in (1,5):units += [('black_effects',sources/'black_effects.c','c')]
    if COURSE in (3,5):units += [('background_effects',sources/'background_effects.c','c')]
    if COURSE==3:units += [(n,sources/(n+'.c'),'c') for n in ('spring_art','spring_cells','spring_sort')]
    units += [('simulation',sources/'simulation.c','c'),('scene',sources/'scene.c','c'),('scene_fast',sources/'scene_fast.S','assembler-with-cpp'),('spiram',ROOT/'asm/spiram.s','assembler')]
    simflags=['-Os','-include',str(sources/'prototypes.h'),'-DMM_SIM_CAMPAIGN=1','-DMM_TERRAIN_TYPED=1','-DMM_SIM_WORLD=1','-DMM_WORLD_BLACK=1','-DMM_NATIVE_PLAYER_CONTACTS=1','-DMM_MARKER_CACHE=1','-DMM_WORLD_HAZARD40=1','-DMM_TERRAIN_READY=1','-DMM_BACKGROUND_TILES=1','-DMM_NATIVE_RNG=1','-DMM_UNIFIED_BACKGROUND=1','-DMM_WORLD_EXTERNAL=1','-DMM_WORLD_VERSIONED=1','-DMM_WORLD_LOCAL_LIVE=1','-DMM_WORLD_CORE_COPY8=1','-DMM_SPI_HISTORY=1','-DMM_WORLD_SHARED_WORK=1','-DMM_WORLD_BANNERS=1','-I'+str(simdir),'-I'+str(ROOT/'generated/campaign'),'-I'+str(ROOT/'generated'),'-I'+str(ROOT/'assets/terrain')]
    units += [('boot',sources/'boot.c','c'),('boot_ui',sources/'boot_ui.c','c'),('campaign',sources/'campaign.c','c'),('archive',boot_sources/'archive.c','c'),('storage',boot_sources/'storage.c','c'),('boot_world_data',boot_sources/'world_data.c','c'),('spi_verify',ROOT/'asm/spi_verify.s','assembler')]
    coldflags=['-Os','-DMM_STORAGE_BOOT5=1','-DMM_QUAD_OVERLAY=1','-DMM_MARKER_BACKGROUND=1','-DMM_MARKER_STAGE=1','-DMM_WORLD_BANNER_ART=1','-DMM_BANNER_PLANAR_ART=1','-DMM_BOUNDED_QUAD_ROWS=1','-DMM_BANNER_FLAT_ART=1','-DMM_BANNER_COVERAGE=1','-DMM_ACTOR_PAIR_ART=1','-DMM_HAZARD40_ART=1']
    units += [('core_copy',simdir/'core_copy.S','assembler-with-cpp'),('world_patch_asm',simdir/'world_patch.S','assembler-with-cpp'),('native_rng_asm',simdir/'native_rng.S','assembler-with-cpp'),('crc_asm',simdir/'archive_crc32.S','assembler-with-cpp')]
    if slots>=46:units += [('restore_map',sources/'restore_map.S','assembler-with-cpp')]
    if MANAGER:
        units=[(n,sources/'manager_main.c'if n=='renderer'else sources/'manager_tiles.S'if n=='tiles'else p,l)for n,p,l in units]
    if not MANAGER:
        units += [('net',ROOT/'network/net.c','c'),('uart',ROOT/'network/uart.c','c'),('un_minimal_avr',ROOT/'network/un_minimal_avr.S','assembler-with-cpp'),('online',sources/'online.c','c')]
    objects=[]
    with (OUT/'build.log').open('w') as log:
        for name,source,language in units:
            obj=OUT/(name+'.o');deps=['-MMD','-MF',str(OUT/(name+'.d'))] if language in ('c','assembler-with-cpp') else [];cmd=['avr-gcc',*flags,*deps,'-x',language,'-c',*(['-DUN_MINIMAL_BAUD_SWITCH=0','-DUN_MINIMAL_SNAPSHOT_RX=0'] if name in ('net','un_minimal_avr') else []),*(['-DMM_CAMPAIGN_LOCAL=1'] if name=='sim_spi_terrain' and COURSE in (1,2,3,4,5) else []),*(simflags+coldflags if name in ('boot','archive','storage','campaign') else simflags if name.startswith('sim_') or name in ('renderer','net','uart','online','simulation','scene','boot_world_data','boot_ui','audio','spring_cells','background_effects') else ['-O2'] if name in ('renderer','packed_tiles') else []),str(source),'-o',str(obj)];cmd[-3:-3]=['-Os'] if name in ('sim_actor_black','sim_actor_black_motion','sim_actor_black_control','sim_actor_npc35_controller','sim_actor_spawn','sim_actor_transition','boot_ui','scene') else [];cmd[-3:-3]=['-fno-lto'] if name in ('spring_art','spring_cells','spring_sort','black_effects','shatter_cells') else [];cmd[-3:-3]=['-O2'] if name in ('renderer','sim_motion','sim_player_motion','sim_spi_terrain','sim_actor_silly') or (COURSE!=3 and name=='scene') else [];cmd[-3:-3]=['-frandom-seed='+name] if USE_LTO else [];subprocess.run(cmd,stdout=log,stderr=subprocess.STDOUT,check=True);objects.append(obj)
            if name in ('video','mixer','spiram','spi_verify'):
                subprocess.run(['python3',str(ROOT/'tools/protect_calls.py'),str(obj)],stdout=log,stderr=subprocess.STDOUT,check=True)
        elf=OUT/'MarbleMadness.elf';data_start=0xc20 if slots==51 else 0xc00
        cmd=['avr-gcc','-Os','-mmcu=atmega644','-Wl,--relax,--gc-sections,-Map='+str(OUT/'MarbleMadness.map'),'--section-start=.data=0x800'+format(data_start,'03x'),'-T'+str(OUT/'application.x'),'-Wl,--defsym=mm_frame_work=vram,--defsym=mm_overlay_work=vram+136',*[str(p) for p in objects],'-o',str(elf)]
        if MANAGER:cmd+=['-Wl,--defsym=direct_background_lower=direct_font_tiles,--defsym=direct_background_upper=direct_font_tiles,--defsym=direct_background_tiles=direct_font_tiles']
        if USE_LTO:
            cmd+=['-flto','-fuse-linker-plugin']
            # GCC5 LTO drops file-level .set aliases emitted in C units.
            # Define the public ISR aliases at link time against the retained hot block.
            for i,field in enumerate(('PhaseLo','PhaseHi','StepLo','StepHi','Amp','DutyLimit')):
                for channel in (1,2):
                    cmd+=['-Wl,--defsym=ApuPulse'+str(channel)+field+'=mm_apu_pulse_hot+'+str((channel-1)*6+i)]
        # --section-start belongs to the linker, not the compiler driver.
        at=next(i for i,arg in enumerate(cmd) if arg.startswith('--section-start='));cmd[at]='-Wl,'+cmd[at]
        subprocess.run(cmd,stdout=log,stderr=subprocess.STDOUT,check=True)
    subprocess.run(['avr-objcopy','-O','ihex','-R','.eeprom',str(elf),str(OUT/'MarbleMadness.hex')],check=True)
    (OUT/'assets').mkdir(exist_ok=True);shutil.copyfile(ROOT/'assets/MMASSETS.DAT',OUT/'assets/MMASSETS.DAT')
    course_name=('Practice','Beginner','Intermediate','Aerial','Silly','Ultimate')[COURSE]
    (OUT/'icon.raw').write_bytes((ROOT/'icon.raw').read_bytes())
    (OUT/'gameinfo.properties').write_text(f'name=Marble Madness {course_name}\ndesc=Two-player campaign course {COURSE+1}\nauthor=Marble Madness port\nyear=2026\nspiram=2\nicon=icon.raw\ndependency=assets/MMASSETS.DAT\n')
    subprocess.run([str(OUT/'packrom'),str(OUT/'MarbleMadness.hex'),str(OUT/'MarbleMadness.uze'),str(OUT/'gameinfo.properties')],cwd=OUT,check=True,capture_output=True)
    nm=subprocess.check_output(['avr-nm',str(elf)],text=True);syms={p[2]:int(p[0],16)&0xffff for row in nm.splitlines() if len(p:=row.split())==3}
    paths=[assets/'config.h',*list((ROOT/'generated').rglob('*.h')),*list((ROOT/'generated').rglob('*.inc')),*list((ROOT/'assets/terrain').glob('*.h')),Path(__file__),sources/'renderer.c',sources/'copy_tile.S',*[p for _,p,_ in units],OUT/'application.x',OUT/'gameinfo.properties',OUT/'assets/MMASSETS.DAT',kernel/'defines.h',kernel/'videoMode3/videoMode3.def.h',kernel/'videoMode3/videoMode3core.s',sources/'prototypes.h',sources/'kernel.py',*simdir.glob('*.h'),*simdir.glob('*.inc'),OUT/'bound_catalog.h',ROOT/'tools/local_catalog.py',ROOT/'tools/pack_masks.py',ROOT/'tools/view_config.py',assets/'assets_source.c',assets/'config_source.h',custom_mode,custom_video,mode_source,kernel/'uzeboxVideoEngineCore.s']
    result=dict(built=True,scope=__doc__,course=COURSE,elf=str(elf.relative_to(ROOT)),rom=str((OUT/'MarbleMadness.uze').relative_to(ROOT)),program_bytes=syms['__data_load_end'],static_sram_bytes=syms['_end']-256,ram_tile_slots=slots,width=224,height=view_height,reserved_core_bytes=0,reserved_audio_bytes=254,ram_tile_bytes=32,audio_resident=True,local_actor_updates_no_history=True,silent_hsync_mixer_uart_disabled=False,simulation_delay_loop_count=0,live_game_simulation=True,live_simulation_component_linked=True,archive_loader_connected=True,live_pose_adapter_connected=True,camera_min=0,camera_max=(448,1128,896,800,936,664)[COURSE],scrolling_connected=True,fine_scroll_rows=(23 if slots>=46 else 25),online_supported=not MANAGER,online_hardware_qualified=False,promoted=False,source_sha256={str(p.relative_to(ROOT)) if p.is_relative_to(ROOT) else str(p):sha(p) for p in paths},artifact_sha256={str(p.relative_to(ROOT)):sha(p) for p in OUT.glob('MarbleMadness.*')})
    (OUT/'results.json').write_text(json.dumps(result,indent=2)+'\n');print('BUILT direct RAM tiles',result['program_bytes'],'flash',result['static_sram_bytes'],'SRAM',slots,'tiles',flush=True)
if __name__=='__main__':main()
