#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]

# FUNGII JUMP terrain edits.
s=(R/'data/graphics/map8/map.inc').read_text()
body=re.search(r'const char GameMaps\[\].*?=\s*\{(.*?)\};',s,re.S).group(1)
toks=re.findall(r'\b(?:F|B|W|P)\b',body)
assert len(toks)==165
rows=[toks[y*15:(y+1)*15] for y in range(11)]
for x,y in ((6,4),(8,4),(6,6),(8,6)):
    assert rows[y][x]=='F',(x,y,rows[y][x])
for x,y in ((7,1),(7,9)):
    assert rows[y][x]=='W',(x,y,rows[y][x])
for y in range(11):
    for x in range(15):
        assert rows[y][x]==rows[10-y][14-x],(x,y)

logic=(R/'logic.h').read_text()
defs=(R/'gamedefines.h').read_text()
gui=(R/'gui.h').read_text()
engine=(R/'engine.h').read_text()
bot=(R/'bot.h').read_text()
un=(R/'uzenet.h').read_text()

# Top-edge hop clipping: no y=0 clamp, wrapped component rows are culled before render.
assert 'if(y<0) y=0;' not in logic
assert 'u8 before=spritecount;' in logic
assert 'sprites[si].y < (VRAM_TILES_V*8U)' in logic
assert 'sprites[out++]=sprites[si];' in logic

# CPU levels are exactly 1..3.  New levels map to former low/mid/high profiles.
assert 'u8 cpu_difficulty = 2;//CPU strength 1-3' in defs
assert 'else if(difficulty<3) difficulty++;' in gui
assert 'else if(difficulty<9) difficulty++;' not in gui
assert 'u8 resume_difficulty=2;' in engine
assert 'resume_difficulty=(resume_difficulty>=7)?3:2;' in engine
assert 'static const u8 bot_diff_params[4] PROGMEM' in bot
for t in ('0x72, /* 1: former easy tier */','0x34, /* 2: former middle/default tier */','0x0d  /* 3: former strong tier */'):
    assert t in bot
assert 'if(cpu_difficulty<3 || !(player_attrb[p]&GLOVE)' in bot
assert 'if(!(player_attrb[p]&BOOT) || cpu_difficulty<2)' in bot
assert 'r[8]<1 || r[8]>3' in un

# Fresh kicks now keep the pass266 grace through the next full 16x16 metatile.
assert '#define KICK_GRACE_MARK 2' in defs
assert logic.count('bomb_throw_mid[b] = KICK_GRACE_MARK;')==2
assert 'bool can_stun=(bomb_throw_mid[b]!=KICK_GRACE_MARK);' in logic
assert 'if(can_stun) StunPlayer(p);' in logic
assert 'if(bomb_throw_mid[i]==KICK_GRACE_MARK &&' in logic
assert 'bomb_throw_mid[i]=0;' in logic

print('PASS: FUNGII JUMP center walls/openings match pass266 request and remain 180-degree symmetric')
print('PASS: airborne FUNGII JUMP sprites keep signed Y and cull only wrapped top rows')
print('PASS: CPU setup/runtime/network difficulty is limited to three low/mid/high tiers')
print('PASS: kicked bombs retain the grace marker through the next full 16x16 metatile before impact can stun')
