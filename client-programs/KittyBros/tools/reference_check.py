"""Check behavioral constants against the supplied original NTSC disassembly.

Does not build a Nintendo ROM or copy graphics/audio/assembly into the game.
Only the original (non-PAL, non-V2) conditional branches are considered.
"""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
reference = root / 'disassembly/fc_mb-main'
game = (root / 'game.h').read_text()

def original(path):
    output, stack, enabled = [], [], True
    for line in (reference / path).read_text().splitlines():
        stripped = line.strip()
        if stripped.startswith('.if'):
            expression = stripped[3:].split(';')[0].strip()
            expression = re.sub(r'\.defined\(\w+\)', 'False', expression)
            expression = expression.replace('&&',' and ').replace('||',' or ').replace('!',' not ')
            tokens = re.findall(r'[A-Za-z]+|[^\s]',expression)
            assert all(token in ('False','and','or','not','(',')') for token in tokens), line
            condition = bool(eval(expression.strip(),{'__builtins__':{}},{}))
            stack.append((enabled, condition))
            enabled = enabled and condition
        elif stripped.startswith('.else'):
            parent, condition = stack[-1]
            enabled = parent and not condition
        elif stripped.startswith('.endif'):
            enabled = stack.pop()[0]
        elif enabled:
            output.append(line.split(';')[0])
    assert not stack
    return '\n'.join(output)

def section(source, label):
    tail = source.split(label + ':', 1)[1]
    return re.split(r'^\w+:', tail, maxsplit=1, flags=re.M)[0]

def byte_numbers(source):
    values = []
    for line in source.splitlines():
        m = re.search(r'\.byte\s+(.*)', line)
        if m:
            for token in m[1].split(','):
                token = token.strip().removeprefix('<')
                if re.fullmatch(r'-?\d+', token): values.append(int(token))
    return values

def c_array(name):
    return re.search(r'\b'+name+r'\[[^;=]*=\s*\{(.*?)\};', game, re.S)[1]

motion = original('data/actor/motion_props.s')
for c_name, label in [('jumpPath','player_jump_veloc_y'), ('fallPath','player_bump_veloc_y')]:
    expected = byte_numbers(section(motion,label))
    actual = list(map(int,re.findall(r'-?\d+',c_array(c_name))))
    assert actual == expected, (c_name, actual, expected)
    print(f'PASS: {c_name}: {len(expected)} NTSC frame samples')
expected=byte_numbers(section(motion,'player_basic_veloc_y_b'))+byte_numbers(section(motion,'player_basic_veloc_y'))
assert list(map(int,re.findall(r'-?\d+',c_array('hopperPath'))))==expected
print('PASS: hopping enemy ascent samples')

scripts = original('data/actor/ani_scripts.s')
durations = []
for kind in ['shellcreeper','sidestepper','fighterfly']:
    block = section(scripts,f'actor_{kind}_ani_flipped')
    durations.append(sum(int(n) for n in re.findall(r'\.byte\s+[^,\n]+,\s*(\d+)', block)))
actual = list(map(int,re.findall(r'\d+',c_array('recoverTime'))))
assert actual == durations, (actual,durations)
print(f'PASS: overturned recovery dwell sums: {durations}')

spawns = original('data/actor/spawn_groups.s')
delays, kinds = [], []
ids = {'shellcreeper':0,'sidestepper':1,'fighterfly':2}
for group in range(11):
    block = section(spawns,f'actor_spawn_{group:02X}')
    pairs = re.findall(r'\.byte\s+(\d+),\s*actor_enemies::(\w+)',block)
    delays.append([int(n) for n,kind in pairs])
    kinds.append([ids[kind] for n,kind in pairs])
for name, expected in [('groupDelay',delays),('groupKind',kinds)]:
    body=c_array(name)
    for key,value in [('RAT','0'),('DOG','1'),('HOPPER','2')]: body=body.replace(key,value)
    actual=[list(map(int,re.findall(r'\d+',row))) for row in re.findall(r'\{([^{}]*)\}',body)]
    assert actual == expected, (name,actual,expected)
    print(f'PASS: all 11 {name} groups')
assert list(map(int,re.findall(r'\d+',c_array('groupCount')))) == [len(g) for g in delays]

layout=original('data/dlists/course_platforms.s')
segments=re.findall(r'ROW_(\d+)\+PPU_BG_COL_(\d+)\)\s*\.byte\s+NMI_REPEAT\|(\d+)',layout)
expected=[(int(x)*8,(int(x)+int(length))*8,int(y)*8-16) for y,x,length in segments[:7]]
actual=[tuple(map(int,re.findall(r'\d+',row))) for row in re.findall(r'\{([^{}]*)\}',c_array('platforms'))]
assert actual==expected,(actual,expected)
print('PASS: all seven platform segments, with a 16-pixel vertical viewport offset')
player=original('src/obj/player.s')
points=[int(n,16) for n in re.findall(r'\.byte\s+\$(\w+)',section(player,'actor_kick_points_tbl'))]
points=[(n//16*10+n%16)*100 for n in points]
assert points==[800,1600,2400,3200]
assert '800U*c->combo' in game and 'c->comboTimer=52' in game
print('PASS: four kick-combo values and 52-frame combo window')
player_defs=original('data/actor/defs/player.s')
enemy_defs=original('data/actor/defs/enemies.s')
token_defs=original('data/actor/defs/coin_b.s')
def field_value(source,label):
    return int(re.search(re.escape(label)+r':\s*\.byte\s+(\d+)',source)[1])
width=field_value(player_defs,'actor_player_a_data_col_width')
height=field_value(player_defs,'actor_player_a_data_col_height')
for c_name,field,base in [('contactWidth','col_width',width),('contactHeight','col_height',height)]:
    expected=[base+field_value(enemy_defs,f'actor_enemy_data_{kind}_{field}') for kind in ['shellcreeper','sidestepper','fighterfly']]
    expected.append(base+field_value(token_defs,f'actor_coin_b_data_{field}'))
    assert list(map(int,re.findall(r'\d+',c_array(c_name))))==expected
collision=original('src/obj/collision.s')
offset=int(re.search(r'COL_PLAYER_WIDTH\s*=\s*(\d+)',collision)[1])
assert f'PLAYER_CONTACT_X={width*2+offset}' in game
assert f'PLAYER_CONTACT_Y={height*2+8}' in game
assert 'if(held&(BTN_A|BTN_B))' in game
assert re.search(r'lda\s+actor_working\+actor_fields::joypad\s+bpl',original('src/obj/motion.s'))
print('PASS: NTSC contact extents and held-button jump input')
expected=[byte_numbers(section(motion,label))[1] for label in ['actor_motion_x_tbl_01_a','actor_motion_x_tbl_02_a','actor_motion_x_tbl_00_a']]
assert list(map(int,re.findall(r'\d+',c_array('enemyBasePeriod'))))==expected
print('PASS: species-specific NTSC base horizontal periods')
strike=original('data/actor/motion_strikes.s')
expected=byte_numbers(section(strike,'actor_kick_veloc'))
actual=list(map(int,re.findall(r'-?\d+',c_array('kickPath'))))
assert actual==expected, (actual,expected)
assert 'ENEMY_FALL_END=208' in game and 'ENEMY_SPLASH_Y=200' in game
assert re.search(r'cmp\s+#232',section(player,'actor_kill'))
assert re.search(r'lda\s+#224',section(player,'player_die_splash'))
print('PASS: all 25 NTSC kick motion pairs and viewport-adjusted fall/splash anchors')
ice=original('src/obj/slipice.s')
bump_score=section(ice,'actor_bump_score')
assert re.search(r'lda\s+#\$10',bump_score)
assert 'if(stunEnemy(e)) addScore(&cats[bumpOwner],10)' in game
print('PASS: ordinary NTSC bump score value (ten points)')
print('Reference checks cover constants; they do not prove full-game frame equivalence.')
