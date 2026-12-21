#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
a=(R/'adpcm_audio.c').read_text()
g=(R/'gui.h').read_text()
l=(R/'logic.h').read_text()
i=(R/'data/adpcm_music.inc').read_text()

def val(name):
    m=re.search(rf'#define {name} (\d+)UL',i)
    assert m,name
    return int(m.group(1))
menu=val('MB_ADPCM_MENU_BYTES'); game=val('MB_ADPCM_GAME_BYTES')
end=0x20000+menu+game
assert end<=0x200000
assert 0x200000-end==548352,(end,0x200000-end)
assert 'load_set(ADPCM_SET_MENU) && load_set(ADPCM_SET_GAME)' in a
assert 'ONESHOT_FADE_PAIRS 256U' in a
assert 'spiram_adpcm_music_refill_pairs<ONESHOT_FADE_PAIRS' in a
assert 'ResumeSong();' in g
quitpos=g.index('if(cursorpos){',g.index('void InGameMenu'))
quitend=g.index('}else{',quitpos)
q=g[quitpos:quitend]
assert q.index('FadeOut(1,true);') < q.index('MbAdpcmPrepareMenu();') < q.index('StartSong(TITLE_SONG_OFFSET);')
assert 'static bool BombKickBlocked' in l
assert 'b == 255 || BombKickBlocked(b,dir)' in l
# Both public kick entry points must gate before setting movement / SFX.
assert l.count('b == 255 || BombKickBlocked(b,dir)')==2
print(f'PASS: 2 MiB resident MENU+GAME end={end} free={0x200000-end}; pause/quit/tail-fade/kick gates present')
