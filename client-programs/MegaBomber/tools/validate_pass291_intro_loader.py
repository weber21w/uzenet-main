#!/usr/bin/env python3
"""Validate pass291's dedicated ADPCM INTRO/cold-loader split."""
from pathlib import Path
import re

R=Path(__file__).resolve().parents[1]

def need(cond,msg):
    if not cond:
        raise SystemExit('FAIL: '+msg)

bundle=(R/'bundle.h').read_text()
boot=(R/'bootfs.c').read_text()
booth=(R/'bootfs.h').read_text()
bl=(R/'kernel'/'bootlib_min.s').read_text()
backend=(R/'adpcm4_audio.c').read_text()
engine=(R/'engine.h').read_text()
preview=(R/'previewstream.c').read_text()
intro=(R/'intro_main.c').read_text()
intromk=(R/'default'/'Makefile.intro').read_text()
mk=(R/'default'/'Makefile').read_text()
verify=(R/'tools'/'verify_bundle_identity.py').read_text()
builder=(R/'tools'/'build_uze_bundle.py').read_text()
tiles=(R/'data'/'intro_tiles.inc').read_text()

# Storage layout: both editions insert the dedicated BASE ahead of all gameplay records.
need('#ifdef MEGABOMBER_BASE_PARENT' in bundle,'dedicated BASE record guard missing')
need('#define MB_BUNDLE_MAP_RECORD_BASE     1U' in bundle,'ADPCM map base is not record 1')
need('#define MB_BUNDLE_MAP_RECORD_BASE     0U' in bundle,'legacy/debug record base fallback missing')
need('MB_BUNDLE_TOTAL_ROM_RECORDS' in bundle and 'MB_BUNDLE_ASSET_SECTOR' in bundle,'asset offset is not derived from total ROM records')
need('--intro-parent' in builder and 'first_map = 0 if a.intro_parent else 1' in builder,'bundle builder does not embed MAP0..28 behind INTRO')
need('--intro-parent' in verify and 'first=0 if a.intro_parent else 1' in verify,'bundle verifier does not understand INTRO parent')

# Only the dedicated BASE/INTRO ROM may own cold initialization/bulk reads.
need('#ifdef MEGABOMBER_INTRO' in boot and '#ifdef MEGABOMBER_INTRO' in booth and '#ifdef MEGABOMBER_INTRO' in bl,'cold-loader ownership guard is inconsistent')
need('u8 BootFsIntroLoadBegin(void)' in boot and 'u8 BootFsIntroLoadStep(void)' in boot and 'BootFsIntroLoadBegin(void);' in booth and 'BootFsIntroLoadStep(void);' in booth,'INTRO incremental-preload API missing')
need('MB_BUNDLE_ASSET_SECTORS+1U+audio_sectors' in boot,'INTRO does not account for assets + ADPCM header + all audio')
need('MB_AUDIO_COMMON_BYTES+(u32)MB_AUDIO_MENU_BYTES+(u32)MB_AUDIO_GAME_BYTES' in boot,'INTRO is not loading all resident audio')
need("ram_tiles[0]!='M'" in boot and "ram_tiles[7]!='8'" in boot,'ADPCM file header magic is not checked')
need('bundle_assets_ready=1' in boot,'asset cache is not marked ready after full preload')
need('sector=(u16)(record*MB_BUNDLE_ROM_SECTORS)' in boot and 'MB_BUNDLE_MAP_RECORD_BASE+target_map' in boot,'chainload map offset ignores INTRO record')

# Gameplay ADPCM is attach-only: no fallback bulk load in MAP0 or child maps.
need('BootFsLoadAdpcmSet(' not in backend,'ADPCM gameplay backend still invokes bulk SD loader')
need('Pass291: every ADPCM gameplay ROM is attach-only' in backend,'attach-only backend marker missing')
need('Child ROMs trust the title loader' in backend and 'MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME|' in backend,'gameplay does not trust/reconstruct the resident music cache')
need('if(!resume) FatalLoadBaseRom();' in engine and 'resume_adpcm_cache|=(MB_RESUME_CACHE_ASSETS|MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME);' in engine,'ADPCM gameplay does not use the trusted INTRO handoff')
need('BootFsSpiRamBanks()<MB_ADPCM4_SPI_REQUIRED_BANKS' not in engine,'gameplay still rechecks SPI capacity after INTRO')
need('#if MAP == 0 && !defined(MEGABOMBER_BASE_PARENT) && !defined(MEGABOMBER_ADPCM)' in preview and 'Dedicated-BASE releases make every gameplay ROM attach-only' in preview,'preview cache is not BASE-preload / gameplay-attach-only')

# Dedicated intro: small silent kernel, descriptive diagnostics, progress, handoff, MAP0 flash.
need('const char mb_intro_signature[] PROGMEM="MB4INTRO"' in intro,'INTRO signature missing')
for text in ['BOOTLOADER 5 REQUIRED','4 MB SPI RAM REQUIRED','ASSET READ FAILED','AUDIO CHECK FAILED']:
    need(text in intro,f'INTRO diagnostic missing: {text}')
need('BootFsInit()' in intro and 'BootFsIntroLoadBegin()' in intro and 'BootFsIntroLoadStep()' in intro,'INTRO does not initialize and incrementally preload storage')
need('BootFsResumeWrite(' in intro and 'MB_RESUME_TARGET_FRONTEND' in intro,'INTRO does not write MAP0 cache handoff')
need('BootFsBootBundle(0)' in intro,'INTRO does not chainload MAP0')
need('MbIntroLoadProgress' in intro and 'INTRO_BAR_W 12U' in intro and 'LOADING_MODE1_BAR_BASE' in intro,'INTRO progress presentation missing')
need('-DVIDEO_MODE=1' in intromk,'INTRO/BASE no longer uses the dedicated Mode-1 renderer')
need('-DMEGABOMBER_INTRO=1' in intromk,'INTRO build flag missing')
need('-DENABLE_MIXER=0' in intromk and '-DINCLUDE_DEFAULT_WAVES=0' in intromk,'INTRO is not using the compact silent mixer build')
adpcm_block=intromk.split('ifeq ($(ADPCM),1)',1)[1].split('\nelse',1)[0]
need('intro_uzeboxSoundEngine.o' not in adpcm_block,'EX BASE must not link the MIDI player')
need('intro_uzeboxSoundEngine.o' in intromk and 'intro_musicstream.o' in intromk,
     'MIDI BASE must link its resident title sequencer')
need('gameinfo_adpcm4_map.properties' in intromk,'INTRO temporary UZE must be dependency-free and require 64 banks')

# Release assembly: build intro separately, make it parent, place all gameplay UZEs in dependency.
need('intro-midi:' in mk and 'intro-adpcm4:' in mk and 'ADPCM=0 all' in mk and 'ADPCM=1 all' in mk,'dedicated BASE release build targets missing')
need('build_uze_bundle.py --output MGB4ADPC.DAT' in mk and '--intro-parent' in mk,'ADPCM dependency is not intro-parent layout')
need('cp MB4INTRO.UZE mb4intro_patch.uze' in mk,'final ADPCM parent is not MB4INTRO.UZE')
need('--intro-parent --parent-uze MB4INTRO.UZE' in mk,'final ADPCM identity verification does not use INTRO parent')

# Deterministic intro art: exactly 62 8x8 ROM tiles (blank + logo + compact font + bar pair).
need('#define INTRO_TILE_BAR_FULL 61U' in tiles,'intro tile indices changed unexpectedly')
# Count generated tile comments rather than parsing pixels.
need(len(re.findall(r'/\* tile \d+ \*/',tiles))==62,'intro tile bank is not 62 tiles')
need((R/'data'/'intro_tiles.inc').stat().st_size>0,'generated intro tile bank missing')

print('PASS: dedicated Mode-1 BASE owns cold SD/SPI loading; all gameplay MAP0/children are attach-only')
print('PASS: both bundle layouts are BASE + MAP0..28 + assets; EX additionally appends MB4ADPCM.DAT')
print('PASS: BASE uses deterministic loading art/progress/error screens; ADPCM edition can play resident title audio')
