#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gui.h').read_text(); p=(R/'previewstream.c').read_text(); h=(R/'previewstream.h').read_text()
# Keep shared result helpers compact on the nearly-full child ROMs.
for sig in ['DrawTrophyRam','MatchWinner','ClearResultLabel','DrawResultHead','RoundWinner']:
    assert f'__attribute__((noinline,noclone))' in g[g.rfind('\n',0,g.index(sig)-80):g.index(sig)+80]
assert 'MatchVictoryCeremony();' in g
assert 'StartSong(MATCHWIN_SONG_OFFSET);' in g
assert 'MbAdpcmTriggerSfx(MB_SFX_APPLAUSE,255,true);' in g
assert 'BounceMatchTrophy' in g and 'DrawMatchWinLabel' in g
# Pass334 removes the generated sparkle entirely; MATCH WIN needs eight glyphs.
assert '#define RESULT_MATCH_LABEL_RAM_TILES 8U' in h
assert 'RESULT_FIREWORK_RAM_TILES' not in h
assert "{'M','A','T','C','H','W','I','N'}" in p
assert 'MatchFireworkIndex' not in g
assert 'match_burstpos' not in g
# The indefinite celebration now uses a cheap u8 trophy-loop countdown.
assert 'u8 trophy_loop_wait = 12U;' in g
assert '--trophy_loop_wait==0U' in g
assert 'trophy_loop_wait=12U;' in g
assert 'result_time' not in g[g.index('void VictoryMenu()'):g.index('\n}',g.index('void VictoryMenu()'))+2]
assert 'RESULT_MATCH_HOLD_FRAMES' not in g
print('PASS: match ceremony/audio stay compact with fireworks removed and trophy-loop animation retained')
