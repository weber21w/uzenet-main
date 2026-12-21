#!/usr/bin/env python3
from pathlib import Path

R=Path(__file__).resolve().parents[1]
g=(R/'gui.h').read_text()
l=(R/'logic.h').read_text()
mk=(R/'default'/'Makefile').read_text()

# Preview navigation SFX must be emitted before the blocking fade/load path.
ms=g[g.index('void MapSelectMenu(){'):g.index('void UzeNetMenu(){')]
nav=ms[ms.index('if(pressed&(BTN_LEFT|BTN_RIGHT)){'):ms.index('}else if(pressed&BTN_B){')]
assert nav.index('EX_SFX(MB_SFX_CURSOR);') < nav.index('FadeOut(1,true);') < nav.index('MapSelectLoad(next)')

# Confirmation keeps the pregame cue and flashes only the existing name row.
j=g[g.index('static void MapSelectPregameJingle'):g.index('static u8 MapSelectLoad')]
for tok in ('StartSong(PREGAME_SONG_OFFSET);','name_hidden^=1U','flash_tick>=8U','saved[PREVIEW_STAGE_META_BYTES-1U]'):
    assert tok in j, tok
assert 'Always leave the selected name visible' in j
assert 'PreviewStageName()[0]=0;' in g  # direct network setup path cannot reuse stale preview metadata
load=g[g.index('static u8 MapSelectLoad'):g.index('static bool StartMapChoice')]
assert 'for(u8 i=0;i<PREVIEW_STAGE_META_BYTES;i++)' not in load

# RING OF FIRE restoration follows its own anchor, independent of arena-origin assumptions.
ring=l[l.index('static inline u8 Map10OilBase'):l.index('#if MAP == 12')]
assert 'Map10RingSubTileBase' in ring
assert '*by=(u8)(RING_T_Y+' in ring
assert 'ARENA_START_Y+((((u8)(y-ARENA_START_Y))>>1)<<1)' not in ring
assert 'Map10RingSubTileBase((u8)(x+xx),(u8)(y+yy),&bx,&by)' in ring

# Model the C anchor rule: every authored 2x2 oil metatile maps back to its
# original ring anchor, including the bottom/right halves.
L,RX,T,B=6,22,4,16
def oil_base(x,y):
    if x==L and y==T: return 'tl'
    if x==RX and y==T: return 'tr'
    if x==L and y==B: return 'bl'
    if x==RX and y==B: return 'br'
    if y in (T,B) and L<x<RX: return 'h'
    if x in (L,RX) and T<y<B: return 'v'
    return None

def subtile_base(x,y):
    if x<L or x>RX+1 or y<T or y>B+1: return None
    bx=x & ~1
    by=T+(((y-T)>>1)<<1)
    return (bx,by) if oil_base(bx,by) else None
anchors=[(L,T),(RX,T),(L,B),(RX,B)]
anchors += [(x,T) for x in range(L+2,RX,2)] + [(x,B) for x in range(L+2,RX,2)]
anchors += [(L,y) for y in range(T+2,B,2)] + [(RX,y) for y in range(T+2,B,2)]
for ax,ay in anchors:
    for dy in (0,1):
        for dx in (0,1):
            assert subtile_base(ax+dx,ay+dy)==(ax,ay), (ax,ay,dx,dy,subtile_base(ax+dx,ay+dy))
for p in ((5,4),(8,7),(14,9),(24,17),(6,3),(22,18)):
    assert subtile_base(*p) is None, p

# Result trophy still originates at the top-right. Later passes may change the
# exact flight physics, so this historical check owns only that presentation rule.
assert 'u8 x=224U;' in g
assert 'ResultTrophyPixelFrame' in g

assert 'python3 ../tools/validate_pass333_preview_ring_trophy.py' in mk
print('PASS: preview SFX precedes fade, selected name flashes with pregame cue, oil ring restores against its authored anchor, and trophy still enters from the top-right')
