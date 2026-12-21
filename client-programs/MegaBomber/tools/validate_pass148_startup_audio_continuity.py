from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gui.h').read_text()
l=(R/'logic.h').read_text()
a=(R/'adpcm_audio.c').read_text()
# Title->LOCAL must finish SELECT while black, retain the same EX menu stream,
# and only MIDI keeps the legacy explicit setup-song start.
start=g.index('if(cursorpos == 0){//Local')
end=g.index('}else{//UzeNet',start)
local=g[start:end]
assert 'no restart: TITLE/SETUP is one continuous ADPCM stream' in local
assert '#ifdef MEGABOMBER_ADPCM' in local and '#else' in local
assert local.index('#else') < local.index('StartSong(SETUP_SONG_OFFSET)')
assert 'FadeIn(' not in local
# First stage entry must settle the short black->arena fade before stream arm.
blk=l[l.index('if(gamestate & STARTMATCH)'):l.index('gamestate &= (u8)~BOT_THOUGHT;')]
assert 'FadeIn(1,true);' in blk
assert blk.index('FadeIn(1,true);') < blk.index('StartSong(STAGE_SONG_OFFSET);')
# EEPROM tracing by itself must no longer schedule delayed live SPI capture.
assert a.count('defined(MB_DEBUG_EEPROM) && defined(MB_DEBUG_LIVE_AUDIO)') >= 5
print('pass148 startup audio continuity validation: PASS')
