#!/usr/bin/env python3
from pathlib import Path
import sys

root = Path(sys.argv[1] if len(sys.argv) > 1 else '..').resolve()
make = (root/'default/Makefile').read_text()
source = (root/'ASTROSTACK.c').read_text()
audio = (root/'audioEx/astro_ex_audio.c').read_text()
header_ex = (root/'audioEx/astro_ex_audio.h').read_text()
cfg = (root/'data/sd-resource-gen.cfg').read_text()
mixer = (root/'customMixer/soundMixerSpiRamAdpcm.s').read_text()
header = (root/'AstroPile.h').read_text()
padtool = (root/'tools/prepare_ex_pcm.py').read_text()

raws = {
    'intro': (root/'data/pcm/intro.raw', 60893),
    'title': (root/'data/pcm/title.raw', 458507),
    'play0': (root/'resources/play0.raw', 424839),
    'play1': (root/'resources/play1.raw', 495744),
    'score': (root/'data/pcm/score.raw', 13509),
    'menu-click': (root/'data/pcm/menu-click.raw', 645),
    'menu-blip': (root/'data/pcm/menu-blip.raw', 1876),
}
errors=[]
def need(c,m):
    if not c: errors.append(m)

for name,(path,size) in raws.items():
    need(path.exists() and path.stat().st_size==size,
         f'{path.relative_to(root)} must exist and be exactly {size} bytes')
need(all((root/'data/inc'/f'da-logo-f{i}.inc').exists() for i in range(7)),
     'all seven TOR D3thAdd3r logo frames must be present')
need('VARIANT=BASE' in make and 'VARIANT=EX' in make and
     'GAME = ASTROSTACK' in make and 'GAME = ASTROEX' in make,
     'Makefile must retain BASE/EX dual-ROM builds')
need('-DMUSIC_ENGINE=MIDI' in make and '-DASTROSTACK_ENABLE_AUDIO=1' in make,
     'BASE must retain MIDI/patch audio')
need('-DSOUND_MIXER=MIXER_TYPE_CUSTOM' in make and 'soundMixerSpiRamAdpcm.o' in make,
     'EX must select the kernel custom mixer type and custom scanline mixer')
need('-DAUDIO_OUT_HSYNC_CYCLES=224' in make and '-DAUDIO_OUT_VSYNC_CYCLES=82' in make,
     'EX must declare the custom mixer actual cycle costs')
need('-DSOUND_MIXER=0' not in make,
     'EX must not select MIXER_TYPE_VSYNC (0), which makes Initialize reference mix_buf/mix_pos/mix_bank')
need('uzeboxVideoEngine.o' in make and 'uzeboxVideoEngineEx.o' not in make and
     'astro_spiram_restore.o' not in make and '-DRTLIST_ENABLE=0' not in make,
     'EX must use stock Mode 3 SRAM restore bookkeeping')
need(make.count('-DRAM_TILES_COUNT=16 -DMAX_SPRITES=8') >= 2,
     'BASE and EX must retain the proven 16 RAM-tile / 8-sprite budget')
need('-DUART=2' in make and 'network_sound.s' in make,
     'BASE and EX must use UART=2 with cycle-neutral PA7 mixer hooks')

cfg_entries=[f'../data/generated_pcm/{n}.raw,0,0,6,NULL,' for n in
             ('intro','title','play0','play1','score','menu-click','menu-blip')]
need(all(e in cfg for e in cfg_entries),
     'all EX PCM assets must be padded then converted with dconvert transform 6')
need('(-len(data)) & 7' in padtool and 'data[-1:] * pad' in padtool,
     'PCM preprocessor must repeat the last sample to an 8-sample boundary')
need('PADDED_PCM_STAMP' in make and 'prepare_ex_pcm.py --project ..' in make,
     'EX DAT build must generate padded PCM before dconvert')

need('.space MIX_BUF_SIZE' not in mixer and '.global mix_buf' not in mixer,
     'custom mixer must not allocate the old PCM mix buffer')
need('SPIRAM_ADPCM_SEEK_ACTUAL' in mixer and 'SPIRAM_ADPCM_READ_ACTUAL' in mixer and
     'SPIRAM_ADPCM_COMMIT_PAIR' in mixer and 'SPIRAM_ADPCM_DECODE_HEAD' in mixer,
     'custom mixer must interleave SPI seek/read with scanline ADPCM decoding')
need('volatile u8 spiram_adpcm_music_fifo[2]' in audio and
     'volatile u8 spiram_adpcm_sfx_fifo[2]' in audio,
     'EX must use exactly two queued music bytes plus two queued SFX bytes')
need('spiram_adpcm_music_fifo_valid' in audio and 'spiram_adpcm_sfx_fifo_valid' in audio and
     'spiram_adpcm_music_pair_terminal' in audio and 'spiram_adpcm_sfx_pair_terminal' in audio,
     'pair-valid and terminal flags must replace shifting FIFO counts/end masks')
need('spiram_adpcm_music_fifo_count' not in audio and 'spiram_adpcm_sfx_fifo_count' not in audio,
     'old shifting FIFO counters must be gone')
need('GPIOR2 = 4;' in audio,
     'music must begin on scheduler phase 4 for the four-byte queue cadence')
need('MIX_BUF_SIZE' not in audio and 'astro_mix_buf' not in audio,
     'EX C backend must not retain the old frame PCM bank')
need('build_ex_defines.py' not in make and '-I"generated_ex"' not in make,
     'obsolete generated-defines timing override must be removed')

need('AstroExPlayScore(volume)' in source,
     'EX scoring must route to score.raw')
need('AS_RequestFx(AS_EX_SFX_MENU_CLICK,AS_SFX_PRIO_MENU' in source and
     'AS_RequestFxNow(AS_EX_SFX_MENU_BLIP,AS_SFX_PRIO_SELECT' in source,
     'menu move must use TOR click and select must use TOR blip')
need('AS_ConsumePadEdges();' in source,
     'UzeNet return must consume the START/B edge')
need(source.count('FadeOut(0,1);') >= 4,
     'EX audio loads must remain hidden by immediate FadeOut')
need('AstroExStartIntro()' in source and 'AS_D3thIntro()' in source and
     'AstroExStartTitle()' in source,
     'TOR intro and sampled title routing must remain present')
need('AstroExStartGame(g_as_game_track)' in source and
     'g_as_game_track = 0;' in source and 'g_as_game_track ^= 1U;' in source,
     'game rounds must retain play0/play1 alternation')
need(('SetTileTable(tiles)' in source or 'SetTileTable((const char *)tiles)' in source) and 'SetTileTable(rom_tiles)' in source,
     'D3thAdd3r flash tile table must be restored after the intro')

source_counts={
 'ASTRO_EX_INTRO_SOURCE_SAMPLES':60893,
 'ASTRO_EX_TITLE_SOURCE_SAMPLES':458507,
 'ASTRO_EX_GAME0_SOURCE_SAMPLES':424839,
 'ASTRO_EX_GAME1_SOURCE_SAMPLES':495744,
 'ASTRO_EX_SCORE_SOURCE_SAMPLES':13509,
 'ASTRO_EX_MENU_CLICK_SOURCE_SAMPLES':645,
 'ASTRO_EX_MENU_BLIP_SOURCE_SAMPLES':1876,
}
for macro,count in source_counts.items():
    need(macro in audio and f'{count}UL' in audio,
         f'{macro} must match its raw source length')
need('#define ASTRO_EX_PAD8(n)' in audio and '_PLAY_SAMPLES' in audio,
     'EX byte counts must be based on the padded 8-sample playback lengths')
need('ASTRO_EX_MUSIC_ADDR      0x00000UL' in audio and
     'ASTRO_EX_SCORE_ADDR      0x1F000UL' in audio,
     'shared music slot and resident tail addresses changed unexpectedly')
need('AstroExStartMusicCommon(ASTRO_EX_MUSIC_INTRO,0)' in audio and
     'AstroExStartMusicCommon(ASTRO_EX_MUSIC_TITLE,1)' in audio and
     'track ? ASTRO_EX_MUSIC_GAME1 : ASTRO_EX_MUSIC_GAME0' in audio,
     'shared long-form slot routing must remain intro/title/play0/play1')

if errors:
    for e in errors: print('ERROR:',e)
    raise SystemExit(1)

padded={name:(size+7)&~7 for name,(_,size) in raws.items()}
encoded={name:padded[name]//4 for name in raws}
for name,count in encoded.items():
    if count & 1:
        raise SystemExit(f'ERROR: padded {name} still has an odd packed-byte count')
music_slot=0x1F000
for name in ('intro','title','play0','play1'):
    if encoded[name] > music_slot:
        raise SystemExit(f'ERROR: {name} no longer fits shared music slot')
resident_end=0x1F000+encoded['score']+encoded['menu-click']+encoded['menu-blip']
if resident_end>0x20000:
    raise SystemExit('ERROR: resident EX samples overflow 128 KiB SPI RAM')

print('Astrostack TOR-logo / dual-audio validation passed:')
print('- BASE MIDI/patch path retained; EX uses direct scanline SPI-ADPCM')
print('- EX queue = 2 music + 2 SFX packed bytes; no 524-byte PCM bank')
for name in raws:
    print(f'- {name}: {raws[name][1]} -> {padded[name]} padded samples -> {encoded[name]} packed bytes')
print(f'- resident tail ends at 0x{resident_end-1:05X}; {0x20000-resident_end} SPI-RAM bytes remain')
