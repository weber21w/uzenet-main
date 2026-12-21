#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
logic=(R/'logic.h').read_text()
gui=(R/'gui.h').read_text()
audio=(R/'adpcm_audio.c').read_text()
# No stage arm inside StartMatch: it must happen after the post-load VSync in Logic.
startmatch=logic.split('void StartMatch(){',1)[1].split('void LevelSpecial()',1)[0]
assert 'StartSong(STAGE_SONG_OFFSET);' not in startmatch
startbranch=logic.split('if(gamestate & STARTMATCH){',1)[1].split('gamestate &=',1)[0]
assert startbranch.index('WaitVsync(1);') < startbranch.index('StartSong(STAGE_SONG_OFFSET);')
# Pause is one-shot SFX only, never the loop-tagged ADPCM PAUSE track.
pause=gui.split('void InGameMenu(){',1)[1].split('void VictoryMenu',1)[0]
assert 'EX_SFX(MB_SFX_PAUSE);' in pause
assert 'StartSong(PAUSE_SONG_OFFSET);' not in pause
assert 'track_game_pause' not in audio and 'track_menu_pause' not in audio
# The non-looping pregame cue gets a short terminal-volume taper.
assert 'current_song==PREGAME_SONG_OFFSET' in audio
assert 'if(rem<32u) mv=0u;' in audio
assert 'else if(rem<64u)' in audio and 'else if(rem<96u)' in audio
print('PASS: stage music starts after the post-load VSync/raster restore')
print('PASS: pause uses one-shot SFX only; looping pause music path removed')
print('PASS: pregame one-shot has a short terminal fade to suppress cutoff click')
