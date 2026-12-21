#!/usr/bin/env python3
"""Pass302 regression: cheaper bot facing/bounds + shared Mode-1 BASE/title."""
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]

def read(name): return (ROOT/name).read_text()

def require(cond,msg):
    if not cond: raise AssertionError(msg)

bot=read('bot.h')
eng=read('engine.h')
mk=read('default/Makefile')
intro=read('default/Makefile.intro')
bundle=read('bundle.h')
bootc=read('bootfs.c')
bootasm=read('kernel/bootlib_min.s')
gui=read('gui.h')
prev=read('previewstream.c')
music=read('musicstream.c')

for name,text in [('bot.h',bot),('engine.h',eng)]:
    m=re.search(r'static inline u8 BotFacingDir\(u8 state\)\{(.*?)\n\}',text,re.S)
    require(m, f'{name}: missing BotFacingDir')
    body=m.group(1)
    require('state&DOWN' not in body, f'{name}: redundant DOWN test returned')
    require('if(state&UP)' in body and 'if(state&LEFT)' in body and 'if(state&RIGHT)' in body,
            f'{name}: facing priority changed')
    require('return BOT_DIR_DOWN;' in body, f'{name}: DOWN default missing')

    m=re.search(r'static(?:\s+__attribute__\(\([^)]*\)\))?\s+(?:inline\s+)?bool BotMapAligned\(u8 x,u8 y\)\{(.*?)\n\}',text,re.S)
    require(m, f'{name}: missing BotMapAligned')
    body=m.group(1)
    require('u8 ay=(u8)(y-ARENA_START_Y);' in body, f'{name}: unsigned Y fold missing')
    require('x<=ARENA_END_X' in body and 'ay<ARENA_H*2U' in body,
            f'{name}: arena safety bounds missing')
    require('!((x|ay)&1U)' in body, f'{name}: parity checks not folded')
    require('y<ARENA_START_Y' not in body and 'y>ARENA_END_Y' not in body,
            f'{name}: old separate Y bounds returned')

# Do not regress BotStep's unsigned-wrap-safe field bounds.  Pass339 replaced
# four directional edge branches with one wrapped step plus two final bounds
# checks; it no longer reads the map itself.
m=re.search(r'static __attribute__\(\(noinline,noclone\)\) bool BotStep\(u8 cx,u8 cy,u8 dir,u8 \*nx,u8 \*ny\)\{(.*?)\n\}',bot,re.S)
require(m, 'outlined BotStep missing')
step=m.group(1)
require('if(dir&2) cx=(u8)(cx+((dir&1)?1:255));' in step,
        'horizontal wrapped BotStep update missing')
require('else      cy=(u8)(cy+((dir&1)?1:255));' in step,
        'vertical wrapped BotStep update missing')
require('if(cx>=ARENA_W || cy>=ARENA_H) return false;' in step,
        'BotStep final field bounds missing')

# Both editions must now be children of a dedicated BASE/title record.
require('-DMEGABOMBER_BASE_PARENT=1' in mk, 'gameplay builds are not marked BASE-parented')
require('bundle-midi: maps intro-midi' in mk, 'MIDI release does not build dedicated BASE')
require('$(MAKE) -f Makefile.intro ADPCM=0 all' in mk, 'MIDI BASE build missing')
require('cp MBINTRO.UZE mbintro_patch.uze' in mk, 'MIDI final UZE is not based on MBINTRO')
require('--map-prefix MBRMAP --intro-parent' in mk, 'MIDI bundle does not embed MAP0..28')
require('--map-prefix MB4MAP --intro-parent' in mk, 'EX bundle does not embed MAP0..28')
require('-DMEGABOMBER_BASE_PARENT=1 -DMEGABOMBER_INTRO=1' in intro,
        'Mode-1 BASE compile flags missing')
require('UZE = MBINTRO.UZE' in intro and 'UZE = MB4INTRO.UZE' in intro,
        'shared BASE makefile does not emit both parent names')
require('#ifdef MEGABOMBER_BASE_PARENT\n#define MB_BUNDLE_MAP_RECORD_BASE     1U' in bundle,
        'gameplay map record base is not shifted behind BASE')

# Cold FAT/SD ownership belongs to BASE only; gameplay is attach-only.
require('#ifdef MEGABOMBER_INTRO' in bootc, 'cold BootFS owner guard missing')
require('#ifdef MEGABOMBER_INTRO' in bootasm, 'cold bootlib owner guard missing')
require('#if MAP == 0 && !defined(MEGABOMBER_BASE_PARENT)' in music,
        'legacy MIDI MAP0 music cold path still active for dedicated BASE')
require('#if MAP == 0 && !defined(MEGABOMBER_BASE_PARENT) && !defined(MEGABOMBER_ADPCM)' in prev,
        'legacy MAP0 preview/title cold path still active')
require('#if !defined(MEGABOMBER_BASE_PARENT)' in gui,
        'legacy gameplay title menu not excluded from BASE-parented build')

print('PASS: pass302 cheaper bot bounds/facing and shared Mode-1 BASE/title are intact')
