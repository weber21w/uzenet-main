#!/usr/bin/env python3
"""Validate MegaBomber's sole ADPCM release: 4-bit music / shared 2-bit aux / 4 MiB."""
from pathlib import Path
import re, struct, sys
ROOT=Path(__file__).resolve().parents[1]; DATA=ROOT/'data'
sys.path.insert(0,str(ROOT/'tools'))
from adpcm_assets import RATE,SOURCES,decode_pcm,trim_edges,align8

def need(c,m):
    if not c: raise SystemExit('FAIL: '+m)
def mi(text,name):
    m=re.search(r'^#define\s+'+re.escape(name)+r'\s+((?:0x[0-9A-Fa-f]+)|(?:[0-9]+))(?:U|UL)?\s*$',text,re.M)
    if not m: raise SystemExit('FAIL: missing numeric macro '+name)
    return int(m.group(1),0)

hdr=(DATA/'adpcm4_music.inc').read_text(); b=(DATA/'MB4ADPCM.DAT').read_bytes()
need(b[:8]==b'MB4ADPC8','asset magic is not MB4ADPC8')
need(mi(hdr,'MB_ADPCM4_FORMAT')==8,'format macro is not 8')
need(mi(hdr,'MB_ADPCM4_SAMPLE_RATE')==15180,'sample rate changed')
need(mi(hdr,'MB_ADPCM4_SPI_REQUIRED_BANKS')==64,'ADPCM release no longer requires 4 MiB / 64 banks')
need(len(b)==mi(hdr,'MB_ADPCM4_FILE_BYTES'),'file size disagrees with generated header')

rate=struct.unpack_from('<H',b,8)[0]
common_off,common_bytes=struct.unpack_from('<II',b,12)
menu_off,menu_bytes=struct.unpack_from('<II',b,20)
game_off,game_bytes=struct.unpack_from('<II',b,28)
common_used,menu_used,game_used=struct.unpack_from('<III',b,36)
need(rate==15180,'binary rate changed')
for n,v in [('MB_ADPCM4_COMMON_SOURCE_OFFSET',common_off),('MB_ADPCM4_COMMON_BYTES',common_bytes),
            ('MB_ADPCM4_MENU_SOURCE_OFFSET',menu_off),('MB_ADPCM4_MENU_BYTES',menu_bytes),
            ('MB_ADPCM4_GAME_SOURCE_OFFSET',game_off),('MB_ADPCM4_GAME_BYTES',game_bytes),
            ('MB_ADPCM4_COMMON_USED_BYTES',common_used),('MB_ADPCM4_MENU_USED_BYTES',menu_used),
            ('MB_ADPCM4_GAME_USED_BYTES',game_used)]: need(mi(hdr,n)==v,n+' disagrees with binary header')
need(common_off==512,'COMMON must follow one 512-byte header')
need(common_off+common_bytes==menu_off and menu_off+menu_bytes==game_off and game_off+game_bytes==len(b),'COMMON/MENU/GAME are not contiguous')
need(b[common_off+common_bytes-8:common_off+common_bytes]==b'MB4COM8!','COMMON tail signature missing')
need(b[menu_off+menu_bytes-8:menu_off+menu_bytes]==b'MB4MNU8!','MENU tail signature missing')
need(b[game_off+game_bytes-8:game_off+game_bytes]==b'MB4GAM8!','GAME tail signature missing')
resident=common_bytes+menu_bytes+game_bytes
need(resident==mi(hdr,'MB_ADPCM4_RESIDENT_BYTES'),'resident size macro mismatch')
need(0x20000+resident<=0x400000,'resident audio exceeds 4 MiB SPI RAM')

# Aux is stored once, before MENU. MENU and GAME now begin directly with music.
need(mi(hdr,'MB_ADPCM4_COMMON_AUDIO_BYTES')==common_used,'common aux accounting mismatch')
need(mi(hdr,'MB_ADPCM4_COMMON_AUDIO_BYTES')<menu_bytes and mi(hdr,'MB_ADPCM4_COMMON_AUDIO_BYTES')<game_bytes,'sanity: common aux size unreasonable')
need(b[common_off:common_off+2]==bytes((mi(hdr,'MB_ADPCM4_SFX_BELL_FIRST0'),mi(hdr,'MB_ADPCM4_SFX_BELL_FIRST1'))),'COMMON does not begin with Bell probe')
need(b[menu_off:menu_off+2]==bytes((mi(hdr,'MB_ADPCM4_MENU_FIRST0'),mi(hdr,'MB_ADPCM4_MENU_FIRST1'))),'MENU probe mismatch')
need(b[game_off:game_off+2]==bytes((mi(hdr,'MB_ADPCM4_GAME_FIRST0'),mi(hdr,'MB_ADPCM4_GAME_FIRST1'))),'GAME probe mismatch')
need(b[menu_off:menu_off+common_used] != b[common_off:common_off+common_used],'MENU still duplicates common SFX/voice bytes')
need(b[game_off:game_off+common_used] != b[common_off:common_off+common_used],'GAME still duplicates common SFX/voice bytes')

# Complete critical arrangements are resident and loop from their beginning.
for key,prefix in [('bomb_critical','BOMB_CRITICAL'),('extreme_critical','EXTREME_CRITICAL')]:
    source=align8(trim_edges(decode_pcm(DATA/'music'/SOURCES[key]),False),False)
    need(mi(hdr,'MB_ADPCM4_'+prefix+'_TOTAL_SAMPLES')==len(source),prefix+' is not the complete trimmed source')
    need(mi(hdr,'MB_ADPCM4_'+prefix+'_LOOP_FROM')==0,prefix+' should loop the full arrangement from its beginning')
    need(mi(hdr,'MB_ADPCM4_'+prefix+'_SEG_COUNT')>=4,prefix+' unexpectedly truncated')
need(mi(hdr,'MB_ADPCM4_EXTREME_CRITICAL_TOTAL_SAMPLES')>100*RATE,'battle1-critical is still a short excerpt')
need('CRITICAL_LOOP_SAMPLES' not in (ROOT/'tools/build_adpcm4_music.py').read_text(),'obsolete 14-second critical truncation remains')

# Decoder-table ABI remains unchanged.
music_lut=(ROOT/'scanlineMixer/generated/spiram_adpcm4_music_lut.inc').read_text()
aux_lut=(ROOT/'scanlineMixer/generated/spiram_adpcm4_aux_lut.inc').read_text()
need('states: 16; bytes: 512' in music_lut,'music LUT dimensions changed')
need('minimized states: 90; bytes: 720' in aux_lut,'aux LUT dimensions changed')

backend=(ROOT/'adpcm4_audio.c').read_text(); boot=(ROOT/'bootfs.c').read_text(); gui=(ROOT/'gui.h').read_text(); mk=(ROOT/'default/Makefile').read_text()
intro=(ROOT/'intro_main.c').read_text(); intromk=(ROOT/'default/Makefile.intro').read_text(); bundle=(ROOT/'bundle.h').read_text()
need('ADPCM4_COMMON_SPI_BASE' in backend and 'ADPCM4_COMMON_SPI_BASE+d->offset+2u' in backend,'aux no longer uses fixed shared COMMON base')
need('Pass291: every ADPCM gameplay ROM is attach-only' in backend,'gameplay ADPCM backend is not attach-only')
need('BootFsLoadAdpcmSet(' not in backend,'gameplay ADPCM backend still calls the SD bulk loader')
need('(cached_sets&(MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME))!=(MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME)' in backend,'gameplay init does not require both preloaded music regions')
need('MbAdpcmSelectMatch' in backend and 'performs no SD I/O' in backend,'match selection must use the resident GAME cache without a second load')
need('BootFsIntroLoadBegin' in boot and 'BootFsIntroLoadStep' in boot and 'MbIntroLoadProgress' in boot,'dedicated INTRO incremental preload path missing')
need('MB_BUNDLE_ASSET_SECTORS+1U+audio_sectors' in boot,'INTRO progress does not cover assets + ADPCM header + all audio')
need('MB_AUDIO_COMMON_BYTES+(u32)MB_AUDIO_MENU_BYTES+(u32)MB_AUDIO_GAME_BYTES' in boot,'INTRO does not preload COMMON+MENU+GAME contiguously')
need('spi_banks<MB_ADPCM4_SPI_REQUIRED_BANKS' in boot,'runtime does not enforce 4 MiB ADPCM capacity')
need('MB_AUDIO_COMMON_BYTES' in boot and 'MB_AUDIO_GAME_FIRST0' in boot,'COMMON/MENU/GAME cache probes missing')
need('MB4INTRO' in intro and 'BootFsIntroLoadBegin()' in intro and 'BootFsIntroLoadStep()' in intro and 'BootFsBootBundle(0)' in intro,'INTRO ROM does not incrementally preload then chainload MAP0')
need('MEGABOMBER_INTRO=1' in intromk and 'MegaBomberIntro.elf' in intromk,'dedicated INTRO build missing')
need('--intro-parent' in mk and 'MB4INTRO.UZE' in mk,'ADPCM release is not packaged with INTRO as parent')
need('MB_BUNDLE_MAP_RECORD_BASE     1U' in bundle,'ADPCM/INTRO map record base is not shifted past the intro parent')
need('soundMixerSpiRamAdpcm.o' not in mk and 'adpcm_audio.o' not in mk,'removed 2-bit runtime backend still present in Makefile')
need('MBADPCM.DAT' not in mk and 'MGABMBEX.UZE' not in mk and 'MBXMAP' not in mk,'removed 2-bit release products remain in Makefile')
need('release-adpcm: bundle-adpcm4' in mk,'release-adpcm is not an alias to the surviving 4-bit edition')
need('spiram=64' in (ROOT/'gameinfo_adpcm4.properties').read_text(),'ADPCM UZE metadata does not require 64 banks')
need('spiram=2' in (ROOT/'gameinfo_midi.properties').read_text(),'MIDI UZE metadata does not advertise the 128K baseline')

print('PASS: 4 MiB ADPCM4 layout, full critical tracks, shared aux cache and INTRO-owned full preload are consistent')
print(f'  COMMON {common_bytes} + MENU {menu_bytes} + GAME {game_bytes} = {resident} bytes resident')
print(f'  INTRO audio copy: {resident} bytes after the one-sector ADPCM header; gameplay bulk copy: 0 bytes')
print(f'  battle0-critical: {mi(hdr,"MB_ADPCM4_BOMB_CRITICAL_TOTAL_SAMPLES")/RATE:.2f} s')
print(f'  battle1-critical: {mi(hdr,"MB_ADPCM4_EXTREME_CRITICAL_TOTAL_SAMPLES")/RATE:.2f} s')
print(f'  SPI end: 0x{0x20000+resident:06X}; free in 4 MiB: {0x400000-(0x20000+resident)} bytes')
