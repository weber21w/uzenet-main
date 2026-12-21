"""Native MKINIT/MKBKGD/MKREPELL stage-space rules (PS1, SCF_X=80)."""
import struct
from source_combat import check_executable

SCREEN_RIGHT=319
LEFT_PADDING=46
RIGHT_PADDING=38
MAX_SEPARATION=243
SCROLL_SPEEDS=(0x10000,0x20000,0x28000,0x30000,0x40000,0x60000,0x70000,0x80000,0xa0000)


def stage_record(arena):
    return dict(initial=arena.world,left=arena.left,right=arena.right,
                player_left=arena.left+LEFT_PADDING,player_right=arena.right+SCREEN_RIGHT-RIGHT_PADDING)


def camera_step(camera,positions,velocities,left,right):
    """One scroller wake plus MKINIT's subsequent worldtlx += scrollx."""
    lo,hi=sorted(positions);gap=hi-lo;center=lo+(gap>>1);screen=(camera>>16)+SCREEN_RIGHT//2
    direction=0
    if gap>>16<=100:
        if abs((center>>16)-screen)>75:direction=-1 if screen>(lo>>16) else 1
    elif lo>>16<(camera>>16)+32:direction=-1
    elif hi>>16>(camera>>16)+SCREEN_RIGHT-32:direction=1
    if direction<0 and camera>>16<=left:direction=0
    if direction>0 and camera>>16>=right:direction=0
    speed=max(map(abs,velocities))
    speed=next((v for v in SCROLL_SPEEDS if v>=speed),SCROLL_SPEEDS[-1]) if speed else 0x28000
    return camera+direction*speed


def distance_cap(positions,velocities):
    """MKREPELL stuff_a6a7, including no-repell and vertical crossover paths.

    Positions/velocities are native 16.16. Integer error is shared between
    fighters without touching their fractions; the three-pixel tolerance
    does not permit either outward velocity.
    """
    p,q=positions;v,w=velocities;right=q>=p
    gap=abs((q>>16)-(p>>16))
    if gap>MAX_SEPARATION:
        if v and ((v<0)==right):v=0
        if w and ((w>0)==right):w=0
        error=gap-MAX_SEPARATION
        if error>3:
            correction=(error>>1)*65536*(1 if right else -1)
            p+=correction;q-=correction
    return [p,q],[v,w]


def export_limits(out,arenas):
    records=[stage_record(a) for a in arenas]
    header=['/* Original signed native stage/camera bounds; MKINIT pads 46/38. */',
            '#pragma once','typedef struct __attribute__((packed)){s16 initial,left,right;} PsxWorld;',
            'static const PsxWorld psx_world[11] PROGMEM={'+','.join('{%d,%d,%d}'%(r['initial'],r['left'],r['right']) for r in records)+'};']
    (out/'psx_world_assets.h').write_text('\n'.join(header)+'\n')
    return records
