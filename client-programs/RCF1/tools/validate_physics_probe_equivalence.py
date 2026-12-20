"""Byte-compare the reduced wall probes with the previous physics on all tracks."""
from pathlib import Path
import re,shutil,subprocess,tempfile
r=Path(__file__).resolve().parents[1]
s=(r/'car_physics.c').read_text()
start=s.index('    /* Half-step deltas')
end=s.index('    /* A zero target overlap',start)
s=s[:start]+'''    uint32_t nx=((uint32_t)c->x<<8|c->x_frac)+(int32_t)ddx;
    uint32_t ny=((uint32_t)c->y<<8|c->y_frac)+(int32_t)ddy;
    uint16_t px=(uint16_t)(nx>>8),py=(uint16_t)(ny>>8);
'''+s[end:]
s=s.replace('if(ddx && move_ok(px,c->y,lx,ly,base))','if(move_ok(px,c->y,lx,ly,base) && ddx)').replace('if(ddy && move_ok(c->x,py,lx,ly,base))','if(move_ok(c->x,py,lx,ly,base) && ddy)')
start=s.index('    /* A zero target overlap')
end=s.index('    if(move_ok(px,c->y',start)
s=s[:start]+'''    uint8_t base=wall_count(c->x,c->y,lx,ly);
    uint8_t full=move_ok(px,py,lx,ly,base);
    if(full && wall_count(px,py,lx,ly)==0u){
        c->x=px; c->x_frac=(uint8_t)nx; c->y=py; c->y_frac=(uint8_t)ny;
        return;
    }
'''+s[end:]
names=('RcpCarInit','RcpCarUpdate','RcpCarNudge','RcpPolar','RcpAtan2','RcpTrackSurface')
s=''.join('#define '+name+' '+name+'Reference\n' for name in names)+s
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'reference.c').write_text(s)
 subprocess.run([shutil.which('gcc'),'-O2','-std=c99','-Wall','-Wextra','-Werror','-Itools/nes_equiv/shim','-I.','tools/physics_probe_equivalence_test.c','car_physics.c',str(p/'reference.c'),'assets/track_surface.c','-o',str(p/'test')],cwd=r,check=True)
 subprocess.run([str(p/'test')],cwd=r,check=True)
