#!/usr/bin/env python3
from pathlib import Path
import re,struct
R=Path(__file__).resolve().parents[1]
expected_music={'title.flac','prebattle.flac','ready.flac','battle0.flac','battle0-critical.flac','battle1.flac','battle1-critical.flac','draw.flac','trophy.flac','getready.flac','blownup.flac','pause.flac'}
assert {p.name for p in (R/'data/music').glob('*.flac')}==expected_music
assert not list((R/'data').glob('*.flac'))
b=(R/'data/MBADPCM.DAT').read_bytes(); assert b[:8]==b'MBADPCM4'
rate=struct.unpack_from('<H',b,8)[0]; assert rate==15180
menu_src,menu_bytes=struct.unpack_from('<II',b,12); game_src,game_bytes=struct.unpack_from('<II',b,20)
menu_used,game_used=struct.unpack_from('<II',b,28); common=struct.unpack_from('<I',b,36)[0]
assert menu_src==512 and game_src==menu_src+menu_bytes and game_src+game_bytes==len(b)
assert menu_bytes+game_bytes<=30*65536 and 0<common<menu_used and common<game_used
inc=(R/'data/adpcm_music.inc').read_text()
def m(name):
    x=re.search(r'^#define '+re.escape(name)+r' (\d+)(?:U|UL)?$',inc,re.M); assert x,name; return int(x.group(1))
assert m('MB_ADPCM_SAMPLE_RATE')==15180 and m('MB_ADPCM_SAMPLES_PER_FRAME')==253
assert m('MB_ADPCM_CRITICAL_SAMPLES')==60*15180
assert m('MB_ADPCM_BOMB_CRITICAL_TOTAL_SAMPLES')==60*15180
assert m('MB_ADPCM_EXTREME_CRITICAL_TOTAL_SAMPLES')==60*15180
# Runtime metadata stores pair counts directly; every segment must fit the
# mixer's 16-bit two-byte-pair counter.
for line in inc.splitlines():
    if '_SEGMENT_INIT ' not in line: continue
    for off,pairs,f0,f1 in re.findall(r'\{(\d+)UL,(\d+)U,0x([0-9A-F]+)U,0x([0-9A-F]+)U\}',line):
        assert 1<=int(pairs)<=65535
assert m('MB_ADPCM_TITLE_SEG_COUNT')>=1 and m('MB_ADPCM_TITLE_LOOP_FROM')==255
assert m('MB_ADPCM_BOMB_SEG_COUNT')>=4 and m('MB_ADPCM_BOMB_LOOP_FROM')>0
assert m('MB_ADPCM_EXTREME_SEG_COUNT')>=2 and m('MB_ADPCM_EXTREME_LOOP_FROM')==0
mk=(R/'default/Makefile').read_text(); ac=(R/'adpcm_audio.c').read_text(); asm=(R/'scanlineMixer/soundMixerSpiRamAdpcm.s').read_text(); vm=(R/'kernel/videoMode3/videoMode3core.s').read_text()
assert 'RAM_TILES_COUNT := 36' in mk
assert 'soundMixerSpiRamAdpcm.o' in mk and 'adpcmSoundMixer.o' not in mk
assert '-DAUDIO_OUT_HSYNC_CYCLES=224' in mk and '-DAUDIO_OUT_VSYNC_CYCLES=62' in mk
assert '-DCUSTOM_SOUND_MIXER=1' in mk and '--no-midi' in mk
assert '-DINCLUDE_DEFAULT_WAVES=0' in mk
assert 'MIDI_AUDIO_OBJECTS = uzeboxSoundEngine.o uzeboxSoundEngineCore.o musicstream.o' in mk
assert 'verify-adpcm-objects' in mk
for sym in ['MusicStreamInit','MusicStreamReadByte','ProcessMusic','TriggerNote','SetMixerWave','waves','steptable','tracks','patchPointers']:
    assert sym in mk
ah=(R/'adpcm_audio.h').read_text()
asi=(R/'adpcm_song_ids.h').read_text()
aci=(R/'adpcm_cache_ids.h').read_text()
assert 'data/music_stream.inc' not in ah and 'data/music_stream.inc' not in ac
assert '#define TITLE_SONG_OFFSET   0U' in asi
assert '#define SETUP_SONG_OFFSET   TITLE_SONG_OFFSET' in asi
assert '#define STAGE_SONG_OFFSET   5U' in asi
assert 'static u8 current_song=MB_ADPCM_NO_SONG;' in ac
assert 'SD_AUDIO_ASSETS = $(if $(filter 1,$(ADPCM)),,MUSIC.DAT)' in mk
assert 'main.o: ../main.c $(GRAPHICS_STAMP) $(if $(filter 1,$(ADPCM4)),../data/adpcm4_music.inc' in mk and '../data/adpcm_music.inc' in mk
assert 'python3 ../tools/verify_map_uze_size.py $@' in mk
assert (R/'tools/verify_map_uze_size.py').exists()
assert 'MIDI_MAP_UZES = ' in mk and 'MBRMAP$(n).UZE' in mk
assert 'ADPCM_MAP_UZES = ' in mk and 'MBXMAP$(n).UZE' in mk
assert 'release-adpcm bundle-adpcm: ADPCM=1' in mk
assert 'release bundle-midi: ADPCM=0' in mk
assert 'for f in $(ADPCM_MAP_UZES)' in mk
assert not (R/'adpcmSoundMixer.s').exists()
for bad in ['mix_buf','mix_bank','MIX_BANK_SIZE','mix_stream(']: assert bad not in ac
assert 'volatile u8 spiram_adpcm_music_fifo[2];' in ac and 'volatile u8 spiram_adpcm_sfx_fifo[2];' in ac
assert not (R/'scanlineMixer/spiRamAdpcmState.h').exists()
assert '.extern spiram_adpcm_music_fifo' in asm and '.extern spiram_adpcm_sfx_fifo' in asm
assert '.extern spiram_adpcm_state' not in asm and '.equ spiram_adpcm_music_fifo' not in asm
assert 'spiram_adpcm_music_boundary_pending' in ac and 'arm_following_segment_locked' in ac
assert 'SPIRAM_ADPCM_MUSIC_PHASE3_POST' in asm and 'spiram_adpcm_music_boundary_pending' in asm
# MegaBomber uses the non-scrolling Mode 3 renderer.  Its active path reads
# tile_table_lo/hi directly from SRAM; the GPIOR1/GPIOR2 tile-table cache is
# present only in the compile-time scrolling branch.  Retain Tower's proven
# three-GPIOR audio state instead of abusing the partially implemented EEARH.
assert '.equ MUSIC_PACKED_IO, _SFR_IO_ADDR(GPIOR0)' in asm
assert '.equ SFX_PACKED_IO,   _SFR_IO_ADDR(GPIOR1)' in asm
assert '.equ AUDIO_PHASE_IO,  _SFR_IO_ADDR(GPIOR2)' in asm
assert 'EEARL' not in asm and 'EEARH' not in asm
assert '#if SCROLLING != 0' in asm and 'requires Mode 3 SCROLLING=0' in asm
assert '#define SCROLLING 0' in (R/'kernel/videoMode3/videoMode3.def.h').read_text()
assert 'lds r16,tile_table_lo' in vm and 'lds r17,tile_table_hi' in vm
assert 'update_sound_buffer_2:' in asm and 'ldi  ZL, 19' in asm and 'AUDIO_OUT_VSYNC_CYCLES != 62' in asm
assert re.search(r'update_sound_buffer_fast:\n(?:.*\n){0,12}\s*ldi\s+ZL, 6\n1:\n\s*dec\s+ZL\n\s*brne\s+1b\n\s*nop\n\s*nop\n\s*ret',asm)
assert 'LEGACY_MAP_UZES = ' in mk and '@rm -f $(LEGACY_MAP_UZES)' in mk and '$(LEGACY_MAP_UZES)' in mk and 'MGBMIDI.DAT' in mk
assert 'spiram_adpcm_vblank_step' not in asm
assert '43 - 4 + CENTER_ADJUSTMENT - 6 - 27' in vm and 'ldi r16,73-10-RAM_TILES_COUNT' in vm
assert re.search(r'^unsigned char masterVolume=255u;',ac,re.M) and re.search(r'^bool playSong=false;',ac,re.M)
assert 'if(playSong&&!spiram_adpcm_music_active)playSong=false;' in ac
assert 'if(aux_protect_left)aux_protect_left--;' in ac
assert 'u16 pairs;' in ac and 'u32 samples;' not in ac
assert 'typedef struct{' in ac and 'u8 mf[2],mfv,mpt,mce,mlrp,ma,ml,mv,macc,mstate,mpos[3];' in ac
assert 'snap.mf[0]=spiram_adpcm_music_fifo[0]' in ac and 'spiram_adpcm_music_fifo[0]=snap.mf[0]' in ac
assert 'static u8 aux_protect_left;' in ac
# 36-tile title path: 9 glyphs + all 27 logo tiles in RAM, no EX flash tail.
ph=(R/'previewstream.h').read_text(); pc=(R/'previewstream.c').read_text(); gt=(R/'data/graphics/gui/guitiles.inc').read_text()
assert '#define TITLE_FONT_RAM_TILES 9U' in ph and '#define TITLE_LOGO_W 9U' in ph and '#define TITLE_LOGO_H 3U' in ph
assert 'TITLE_LOGO_BYTES' in pc and 'GUI_EX_TITLE_FLASH_START' not in pc+gt
assert 'MbAdpcmSuspendForSpi();' in pc and 'MbAdpcmResumeAfterSpi();' in pc
ainfo=(R/'gameinfo_adpcm.properties').read_text(); assert 'spiram=32' in ainfo
vr=(R/'tools/verify_release_pair.py').read_text(); assert "MBADPCM4" in vr
bi=(R/'tools/verify_bundle_identity.py').read_text(); assert 'executable does not match' in bi and 'embedded map' in bi
assert 'verify_bundle_identity.py MGABMBEX.UZE --maps-dir . --map-prefix MBXMAP' in mk
assert '@rm -f MBADPCM.DAT MGBADPCM.DAT MGABMBEX.UZE' in mk

# All maps now use the compact logical->physical sprite frame map.  MAP1/2/4
# append their four minecart frames after the 70 shared unique records instead
# of carrying all 100 shared logical records verbatim.
fr=(R/'data/graphics/frames.inc').read_text(); rm=(R/'rendermisc.h').read_text(); rs=(R/'tools/rebuild_sprites.py').read_text()
assert 'const unsigned char FrameMap[] PROGMEM' in fr
assert 'SHARED_UNIQUE_FRAMES+0,SHARED_UNIQUE_FRAMES+1,SHARED_UNIQUE_FRAMES+2,SHARED_UNIQUE_FRAMES+3' in fr
assert '#if MAP < 4' not in fr
assert 'f=pgm_read_byte(&FrameMap[f]);' in rm and '#if MAP >= 4' not in rm
assert 'Every map uses the compact shared physical frame table' in rs
# Cache IDs must live in a neutral header because adpcm_audio.c must not include
# adpcm_audio.h (the public header remaps WaitVsync).
assert '#define MB_ADPCM_CACHE_MENU 0x01U' in aci and '#define MB_ADPCM_CACHE_GAME 0x02U' in aci
assert '#include "adpcm_cache_ids.h"' in ac and '#include "adpcm_cache_ids.h"' in ah
assert '#define MB_ADPCM_CACHE_MENU' not in ah and '#define MB_ADPCM_CACHE_GAME' not in ah
# MENU and GAME now occupy non-overlapping SPI-RAM ranges and remain cached.
assert '#define ADPCM_GAME_SPI_BASE (ADPCM_MENU_SPI_BASE+(u32)MB_ADPCM_MENU_BYTES)' in ac
assert 'static u8 cached_sets;' in ac and 'MbAdpcmCacheMask(void)' in ac
assert 'if(!(cached_sets&bit))' in ac and 'BootFsLoadAdpcmSet(source,bytes,base)' in ac
bf=(R/'bootfs.c').read_text(); bh=(R/'bootfs.h').read_text(); eng=(R/'engine.h').read_text(); gui=(R/'gui.h').read_text()
assert '#define MB_RESUME_LEN  15U' in bf and 'MB_RESUME_VER' not in bf
assert 'r[9]=adpcm_cache;' in bf and '*adpcm_cache=BootFsValidateResumeCache(r[9]);' in bf
assert 'r[10]=spi_banks;' in bf and 'spi_banks=r[10];' in bf
assert 'MbAdpcmCacheMask()' in gui and 'resume_adpcm_cache' in eng
assert 'BootFsBundleAssetsReady()?MB_RESUME_CACHE_ASSETS:0' in gui and 'MbAdpcmCacheMask()' in gui
assert 'PreviewStreamInit();' in eng and 'MbAdpcmInit(resume_adpcm_cache,(u8)(resume==MB_RESUME_GAME));' in eng
assert 'MB_RESUME_CACHE_ASSETS' in bh and 'resume_adpcm_cache=BootFsAdoptResumeCache(resume_adpcm_cache)' in eng
assert 'preserve_spiram' in bf and 'if(preserve_spiram)' in bf
assert 'SpiRamInitGetSize()' in bf and 'spi_banks=SpiRamInitGetSize();' in bf
assert 'u8 BootFsAdpcmCapacityReady(void)' in bf
assert 'u8 BootFsVerifyAdpcmSet(u32 source_offset,u32 bytes,u32 spi_base)' in bf
assert 'u8 BootFsLoadAdpcmSet(u32 source_offset,u32 bytes,u32 spi_base)' in bf
assert 'addr=spi_base+dst;' in bf
assert 'MBASSET5' in (R/'tools/build_trophy.py').read_text()
assert "menu[-8:]=b'MBMENU5!'" in (R/'tools/build_adpcm_music.py').read_text()
assert "game[-8:]=b'MBGAME5!'" in (R/'tools/build_adpcm_music.py').read_text()
assert 'BootFsAssetCachePresent()' in bf and 'BootFsVerifyAdpcmSet' in bf
assert 'BootFsValidateResumeCache' in bf and 'BootFsCacheProbes' not in bf and 'MB_CACHE_LAYOUT_ID' not in bf
assert '#define MB_RESUME_ADDR 0xFFDDU' in bf and 'MB_CACHE_PROBE_COUNT' not in bf
assert 'if(!BootFsAdpcmCapacityReady())' in ac
assert 'if(cached_sets&bit)' in ac and 'BootFsVerifyAdpcmSet(source,bytes,base)' in ac
assert 'CompPrintNum(x,y,code);' in gui and 'PSTR("ERROR")' not in gui and 'NEED 2MB SPI RAM' not in gui and 'AUDIO VERIFY ERROR' not in gui
assert (R/'data/TROPHY.DAT').read_bytes()[2496:2504]==b'MBASSET5'
assert b[menu_src+menu_bytes-8:menu_src+menu_bytes]==b'MBMENU5!'
assert b[game_src+game_bytes-8:game_src+game_bytes]==b'MBGAME5!'
# Pass139 restores only a safe black-screen render suppression path. Unlike
# pass117 it never changes Mode 3 geometry: count==0 skips VMODE_FUNC entirely,
# any nonzero count keeps the fixed compile-time raster.
assert 'BootFsLoadStartupAssetsAndAdpcmMenu' not in bf and 'BootFsLoadStartupAssetsAndAdpcmMenu' not in eng
assert 'BootFsFastRenderBegin' in bf and 'SetRenderingParameters(FIRST_RENDER_LINE,0)' in bf
vc=(R/'kernel/uzeboxCore.c').read_text(); vh=(R/'kernel/uzebox.h').read_text(); ve=(R/'kernel/uzeboxVideoEngineCore.s').read_text()
assert '#define SetRenderingParameters(firstScanlineToRender,scanlinesToRender)' in vh
assert '.global render_lines_count' in ve and '.global first_render_line' not in ve
assert 'breq render_end' in ve and 'ldi r16,7' in vm
assert 'if(render_lines_count)' in (R/'kernel/videoMode3/videoMode3.c').read_text()
# Thrown bombs must start/land on the same 16x16 metatile grid as planted bombs.
logic=(R/'logic.h').read_text()
assert 'static void AlignBombGrid(u8 *x,u8 *y,u8 dir)' in logic
assert 'AlignBombGrid(&x,&y,state);' in logic and 'AlignBombGrid(&sx,&sy,dir);' in logic
assert 'bomb_y[i]++;//HACK,WHY??!!' not in logic and 'bomb_y[i]--;//HACK,WHY??!!' not in logic
inp=(R/'input.h').read_text(); ren=(R/'render.h').read_text(); gd=(R/'gamedefines.h').read_text()
assert 'static u8 __attribute__((noinline)) GetCarriedBomb(u8 p)' in gd
assert 'if(GetCarriedBomb(i) != 255)' in inp and 'player_state[i]=(u8)(UP<<dir);' in inp
assert 'player_state[p] = dir;' in logic
assert 'DrawCarriedBombSprite' in ren and 'BOMBSTARTFRAME+frame' in ren

print(f'PASS: MBADPCM4 @ {rate} Hz; MENU={menu_bytes}, GAME={game_bytes}, GAME free={30*65536-game_bytes} bytes on 2 MiB')
print('PASS: 36 RAM tiles restored; EX has no decoded PCM frame buffer')

# Later Tower/Vexed hardware-tested startup: 0x66 is four predictor-neutral
# 2-bit symbols and phase zero guarantees all four are consumed before FIFO0.
assert 'GPIOR0=0x66u;' in ac
assert 'finish_mixer_update(g,0u,1u);' in ac
assert 'void MbAdpcmQuiesceForPreview(void)' not in ac
assert 'MbAdpcmQuiesceForPreview();' not in gui
# Pass135: byte 0 of a scanline SPI pair must be saved before the second
# decoder runs, because SPIRAM_ADPCM_DECODE uses r19 as scratch.
read_actual=asm.split('.macro SPIRAM_ADPCM_READ_ACTUAL POS',1)[1].split('.endm',1)[0]
assert read_actual.index('in   r19, SPDR_IO') < read_actual.index('sts  spiram_adpcm_spi_fetch0, r19') < read_actual.index('SPIRAM_ADPCM_DECODE SFX_PACKED_IO')
preview=(R/'previewstream.c').read_text()
assert 'MbAdpcmSuspendForSpi();' in preview and 'MbAdpcmResumeAfterSpi();' in preview
assert 'SpiRamSeqReadStart(0,base);' not in preview
assert 'PreviewSpiRead(base,hdr,8u);' in preview
assert '#define PREVIEW_SPI_AUDIO_CHUNK 32U' in preview
assert 'PREVIEW_W*PREVIEW_H' in preview and 'u8 *tmp=ram_tiles+((u16)count*64U);' in preview
assert 'jmp MbAdpcmVsyncService' in asm and 'void MbAdpcmVsyncService(void)' in ac
assert 'void MbAdpcmWaitVsync(int count){while(count--){WaitVsync(1);MbAdpcmService();}}' in ac

# Prove the neutral lead against the generated LUT instead of only checking text.
lut=[]
for line in (R/'scanlineMixer/generated/spiram_adpcm_lut.inc').read_text().splitlines():
    if '.byte' in line:
        lut.extend(int(v.strip(),0) for v in line.split('.byte',1)[1].split(';',1)[0].split(',') if v.strip())
state,accum,packed=0,128,0x66
for _ in range(4):
    code=packed&3; packed >>= 2
    delta=lut[state*8+code*2]
    if delta>=128: delta-=256
    state=lut[state*8+code*2+1]
    accum=(accum+delta)&0xff
assert (state,accum)==(0,128)

print('PASS: non-scrolling Mode 3 leaves GPIOR0/1/2 available; Tower register allocation restored')
print('PASS: direct Tower-style scanline music+aux mixer, 253 samples/frame, 62-cycle vertical timing stub')

# packrom 1.5+ detects UZE patch mode with a case-sensitive ".uze" substring.
# Final release rules must therefore patch from lowercase temporary aliases, not
# directly from the uppercase MBRMAP/MBXMAP filenames.
mk=(R/'default/Makefile').read_text()
assert 'cp MBXMAP0.UZE mbxmap0_patch.uze' in mk
assert 'packrom mbxmap0_patch.uze MGABMBEX.UZE' in mk
assert 'cp MBRMAP0.UZE mbrmap0_patch.uze' in mk
assert 'packrom mbrmap0_patch.uze MGABMBER.UZE' in mk
assert 'mbrmap0_patch.uze'.casefold() != 'MBRMAP0.UZE'.casefold()
assert 'mbxmap0_patch.uze'.casefold() != 'MBXMAP0.UZE'.casefold()
assert 'packrom MBXMAP0.UZE MGABMBEX.UZE' not in mk
assert 'packrom MBRMAP0.UZE MGABMBER.UZE' not in mk

print('PASS: long tracks are segmented within the 16-bit pair limit and Critical totals remain exactly 60 seconds')

assert '$(filter-out -flto,$(CFLAGS)) -c  $<' in mk, 'uzeboxCore startup TU must be built without LTO'
