"""Recover the supplied freeze-blast animation and verify its UMK3 producer."""
import hashlib
from pathlib import Path
from source_combat import check_executable

SOURCE=Path(__file__).resolve().parents[1]/'build/reference/umk3/src'
FRAMES=(9276,9300,9320,9340,9360,9380,9400,9420,9440,9460,9480,9500)
HOLD=3

def recover(exe,fighter):
    check_executable(exe)
    assert tuple(fighter.animation(66))==FRAMES
    fx=(SOURCE/'MKFX.C').read_text()
    body=fx.split('void freeze_blast(void)',1)[1].split('void blood_explode(void)',1)[0]
    for text in ('leftmost_mpart(obj)','highest_mpart(obj)','rightmost_mpart(obj)',
                 'lowest_mpart(obj)','obj->oxpos.u.intpos=xcenter;',
                 'obj->oypos.u.intpos=ycenter;','obj->ozval=FRONT_Z+2;',
                 'mframew(3);','delete_proj_and_die(obj);'):
        assert text in body,text
    return dict(animation_index=66,raw_frames=list(FRAMES),hold_fields=HOLD,
        lifetime_fields=len(FRAMES)*HOLD,
        center='left/top plus half multipart width/height, at effect process entry',
        depth='FRONT_Z+2',source_sha256={n:hashlib.sha256((SOURCE/n).read_bytes()).hexdigest()
            for n in ('MKFX.C','MKPROP.C','MKREACT.C')},
        executable_sha256=hashlib.sha256(exe).hexdigest(),
        scope='Supplied MK3 art; UMK3 freeze_blast twelve pictures, three-field holds and fixed multipart center. Rendering and process scheduling require separate game-ROM checks.')
