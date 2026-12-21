#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
g=(R/'gui.h').read_text()
p=(R/'previewstream.c').read_text()
h=(R/'previewstream.h').read_text()
a=(R/'adpcm4_audio.c').read_text()
inc=(R/'data/adpcm4_music.inc').read_text()
readme=(R/'data/music/README.txt').read_text()
mk=(R/'default/Makefile').read_text()

# The supplied match-won cue is still resident and explicitly loops.
assert 'winner.flac          match-winner loop derived from supplied 10b The Winner!.mp3' in readme
assert 'track_winner=TRACKDEF(winner,WINNER)' in a
assert 'MATCHWIN_SONG_OFFSET)t=&track_winner' in a
assert re.search(r'#define MB_ADPCM4_WINNER_LOOP_FROM\s+0U',inc)
assert 'StartSong(MATCHWIN_SONG_OFFSET);' in g

# Fireworks are gone from active result code and no scratch tile is generated.
for tok in ('MatchFireworkIndex','match_burstpos','RESULT_FIREWORK_RAM_FIRST','RESULT_FIREWORK_RAM_TILES'):
    assert tok not in g+h+p, tok
assert "{'M','A','T','C','H','W','I','N'}" in p

# Both the initial match lift and continuous loop are silent.
bounce=g[g.index('static void BounceMatchTrophy'):g.index('static u8 BounceMatchTrophyIndex')]
assert 'EX_SFX' not in bounce
assert 'WaitVsync(3);' in bounce and 'WaitVsync(2);' in bounce
assert 'BounceMatchTrophyIndex' in g
assert 'u8 trophy_loop_wait = 12U;' in g
assert 'u8 trophy_loop_index = 0U;' in g
loop=g[g.index('/* While the dedicated match-win theme loops'):g.index('WaitVsync(1);',g.index('/* While the dedicated match-win theme loops'))]
assert 'matchdone && !round_draw' in loop
assert '--trophy_loop_wait==0U' in loop
assert 'BounceMatchTrophyIndex(trophy_loop_index)' in loop
assert 'trophy_loop_index=0U' in loop and 'trophy_loop_index++' in loop

# Ordinary single-round behavior remains on the old trophy cue/flash branch.
assert 'StartSong(round_draw?DRAW_SONG_OFFSET:TROPHY_SONG_OFFSET);' in g
assert 'if(result_ok && !(matchdone && !round_draw))' in g
assert 'DrawWinnerLabel(10,ly);' in g
assert 'EX_SFX(MB_SFX_SELECT);' in g

assert 'python3 ../tools/validate_pass334_match_trophy_loop.py' in mk
print('PASS: fireworks removed, match-won music retained, silent trophies loop during match victory, ordinary round victory unchanged')
