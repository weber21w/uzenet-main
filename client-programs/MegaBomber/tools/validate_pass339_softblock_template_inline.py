#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
logic=(R/'logic.h').read_text()
bot=(R/'bot.h').read_text()
mk=(R/'default'/'Makefile').read_text()

# Every arena owns one 15x11 maximum template.  RANDOM_OPENINGS is stage data;
# unspecified maps use the conventional 24 openings.
custom={4:16,9:16,11:12,21:0}
for i in range(29):
    p=R/f'data/graphics/map{i}/map.inc'
    text=p.read_text()
    m=re.search(r'const char GameMaps\[\] PROGMEM\s*=\s*\{(.*?)\};',text,re.S)
    assert m, f'MAP{i}: GameMaps missing'
    body=re.sub(r'/\*.*?\*/|//[^\n]*','',m.group(1),flags=re.S)
    toks=[t.strip() for t in body.replace('\n','').split(',') if t.strip()]
    assert len(toks)==165, (i,len(toks))
    om=re.search(r'#define RANDOM_OPENINGS\s+(\d+)',text)
    if i in custom:
        assert om and int(om.group(1))==custom[i], (i,om.group(1) if om else None)
    else:
        assert not om, f'MAP{i}: should use shared default opening count'
    # Any stage which requests openings must contain enough ordinary B cells;
    # MAP4 also converts four BH/BV covered rails to BLOCK_START before this pass.
    openings=custom.get(i,24)
    candidates=toks.count('B')
    if i==4:
        candidates+=toks.count('BH')+toks.count('BV')
    assert candidates>=openings, (i,candidates,openings)

assert '#define RANDOM_OPENINGS 24' in logic
assert '#if RANDOM_OPENINGS > 0' in logic
assert '#if MAP != 9 && MAP != 11 && MAP != 21' not in logic
assert 'for(u8 i=0;i<RANDOM_OPENINGS;i++)' in logic

# Deterministic trap egress is part of template construction, not a second
# post-random block-removal algorithm.
random_pos=logic.index('#if RANDOM_OPENINGS > 0')
trap7=logic.index('for(u8 i=0;i<MAP6_TRAP_COUNT;i++)\n      Map6TrapEnsureEscape(i);')
trap26=logic.index('for(u8 i=0;i<ANCIENT_TRAP_COUNT;i++)\n      AncientTrapEnsureEscape(i);')
assert trap7<random_pos and trap26<random_pos
post=logic[random_pos:logic.index('#elif MAP == 2',random_pos)]
assert 'Map6TrapEnsureEscape' not in post and 'AncientTrapEnsureEscape' not in post

# RING OF FIRE's 28 authored ring cells are fixed open cells in the maximum
# template; random removal is restricted to actual B candidates.
ring=(R/'data/graphics/map11/map.inc').read_text()
body=re.search(r'GameMaps\[\] PROGMEM\s*=\s*\{(.*?)\};',ring,re.S).group(1)
toks=[t.strip() for t in re.sub(r'/\*.*?\*/|//[^\n]*','',body,flags=re.S).replace('\n','').split(',') if t.strip()]
grid=[toks[y*15:(y+1)*15] for y in range(11)]
for y in range(2,9):
    for x in range(3,12):
        if y in (2,8) or x in (3,11):
            assert grid[y][x]=='F', (x,y,grid[y][x])

# The common bot coordinate step had fourteen source call sites and was the
# clearest unnecessary forced duplication candidate.  Keep one outlined copy.
assert 'static __attribute__((noinline,noclone)) bool BotStep' in bot
assert 'static inline bool BotStep' not in bot

# Large minecart routines no longer force inlining; -Os/LTO may choose whichever
# representation is smaller for the MAP4 build.
for name in ('MinecartTryEnter','MinecartTriggerRestingBombs','MinecartUpdateOne',
             'MinecartAnimateOneWall','MinecartRenderOne','MinecartDebrisRender'):
    line=next(x for x in logic.splitlines() if name+'(' in x and x.lstrip().startswith('static'))
    assert 'always_inline' not in line, (name,line)
assert 'always_inline' not in logic

assert 'python3 ../tools/validate_pass339_softblock_template_inline.py' in mk
print('PASS: all 29 arenas use a 15x11 maximum template followed by one shared random-softblock removal stage')
print('PASS: HIDE SEEK BOOM removes 16, RING OF FIRE removes 12, MANIC MINECART removes 16, and DECKED OUT correctly removes zero')
print('PASS: deterministic trap egress is carved before random removal, not as a second placement algorithm')
print('PASS: BotStep is outlined and large minecart helpers no longer force inlining')
