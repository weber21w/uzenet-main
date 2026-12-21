#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
g=(R/'gui.h').read_text(); a=(R/'adpcm4_audio.c').read_text(); ids=(R/'adpcm_song_ids.h').read_text(); sfx=(R/'adpcm_sfx_ids.h').read_text(); assets=(R/'tools/adpcm_assets.py').read_text(); b=(R/'tools/build_adpcm4_music.py').read_text(); h=(R/'data/adpcm4_music.inc').read_text()
assert '#define MATCHWIN_SONG_OFFSET 7U' in ids
assert 'MB_SFX_APPLAUSE' in sfx and "('APPLAUSE','applause.wav')" in assets
assert "'winner': 'winner.flac'" in assets
assert "mt['WINNER']=append_track(menu,[winner],0)" in b
assert 'track_winner=TRACKDEF(winner,WINNER)' in a and 'MATCHWIN_SONG_OFFSET)t=&track_winner' in a
assert 'current_song==MATCHWIN_SONG_OFFSET' not in a[a.index('song_needs_terminal_fade'):a.index('void MbAdpcmVsyncService')]
assert 'StartSong(MATCHWIN_SONG_OFFSET);' in g
assert 'MbAdpcmTriggerSfx(MB_SFX_APPLAUSE,255,true);' in g
assert 'SFXDEF(APPLAUSE,1500,8)' in a
assert 'ResultTrophyPixelFrame' in g and 'ResultTrophyBounceV' in g
assert 'MatchVictoryDismiss' in g and 'StartDown(p)' in g
assert 'RESULT_MATCH_HOLD_FRAMES' not in g
# Pass334 keeps the winner loop indefinite and uses trophy motion, not fireworks.
assert '--trophy_loop_wait==0U' in g and 'BounceMatchTrophyIndex(trophy_loop_index)' in g
assert 'MatchFireworkIndex' not in g
assert re.search(r'#define MB_ADPCM4_WINNER_LOOP_FROM\s+0U',h)
assert int(re.search(r'#define MB_ADPCM4_WINNER_TOTAL_SAMPLES\s+(\d+)UL',h).group(1)) > 20*15180
print('PASS: looping match-win audio, applause, and indefinite silent trophy bumps are present')
