"""List where the port's NES slot table first disagrees with the NES, per stretch."""
import json,sys
from compare_forced_random import *
lib=E.build();f=sys.argv[1];limit=int(sys.argv[2]) if len(sys.argv)>2 else 25
pads=[q[0]&~48 for q in json.loads(Path(f).read_text())]
states,plan=port(pads,lib);nes=capture(plan);old=None;shown=0
for k in range(1,min(len(states),len(nes))):
    g=Game.from_buffer_copy(states[k]);m=nes[k]
    if m[0x3b] or g.boss_timer or g.boss_phase or g.player.state==2 or m[0x18]!=5:break
    used=[v if v and (v&128 or v>=12 or (v>=8 and g.bullets[v+2].active) or (v<8 and g.enemies[v-1].state)) else 0 for v in g.slots]
    d=tuple(i for i in range(16) if bool(used[i])!=bool(m[0x4b8+i]))
    if d!=old and d:
        print(k,'cam',g.camera,'bridge',list(g.bridge_started),list(g.bridge_age),[(i,'port',used[i],'nes type',m[0x528+i],'r',m[0x4b8+i],'x',m[0x33e+i],'y',m[0x324+i]) if m[0x4b8+i] else (i,'port',used[i],'nes free') for i in d]);shown+=1
        if shown>=limit:break
    old=d
