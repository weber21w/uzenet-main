"""Find a two-controller Jungle completion input sequence using bounded beam search.
Run from the Contra project after tools/build_jungle.py. Host-only tooling.
"""
import sys,ctypes as C,json,time
from pathlib import Path
sys.path.insert(0,'tools');from gameplay_types import Game
lib=C.CDLL(str(Path('build/jungle/gameplay-host.so').resolve()));g=Game.in_dll(lib,'jungle_game');addr=C.addressof(g);size=C.sizeof(g)
lib.JungleGameTickPair.argtypes=[C.c_uint8,C.c_uint8]
lib.JungleGameStart(2)
for _ in range(120):lib.JungleGameTickPair(0,0)
beam=[(0,bytes(g),[])];best=0
for block in range(700):
 cand=[];seen=set()
 for _,state,route in beam:
  for action in range(12):
   C.memmove(addr,state,size)
   pads=[]
   for t in range(12):
    base=1 if action<8 else 8 if action<10 else 4
    fire=64 if t%6<3 else 0
    jump=128 if t==0 else 0
    a=base|fire|(jump if action&1 else 0);b=base|fire|(jump if action&2 else 0)
    lib.JungleGameTickPair(a,b);pads.append([a,b])
   dead=g.deaths
   hp=sum(max(0,e.vy) for e in g.enemies if e.state==1 and e.attributes&176==176)
   score=g.player.x+g.player2.x-dead*150-g.player.state*100-g.player2.state*100+g.boss_phase*60
   if g.camera>=2992:score+=(32-hp)*3
   # A successful two-player route must preserve both seats through the exit.
   if g.player.state==2 or g.player2.state==2:continue
   if g.boss_phase==9:
    output=[pair for chunk in route+[pads] for pair in chunk];Path('build/jungle/jungle-coop-route.json').write_text(json.dumps(output));print('DONE',len(output),'deaths',dead,flush=True);sys.exit(0)
   key=(g.player.x//4,g.player.y//8,g.player2.x//4,g.player2.y//8,g.player.jump,g.player2.jump,g.boss_phase,hp)
   if key in seen:continue
   seen.add(key);cand.append((score,bytes(g),route+[pads]))
 if not cand:print('ALL DEAD',block);break
 cand.sort(key=lambda a:a[0],reverse=True);beam=cand[:128]
 if block%10==0:
  C.memmove(addr,beam[0][1],size);print(block,beam[0][0],g.camera,(g.player.x,g.player.y,g.player.state),(g.player2.x,g.player2.y,g.player2.state),'boss',g.boss_phase,'deaths',g.deaths,flush=True)
