"""Controlled native Atari combat fixtures; orders go through the OS keyboard buffer."""
from pathlib import Path
import json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
symbols={n:int(a,16) for a,n in re.findall(r'al ([0-9A-Fa-f]+) \._(\w+)',(ROOT/'build/RTS.lbl').read_text())}
commands=[]
def addr(n,offset=0):return f'${symbols[n]+offset:04X}'
def wait(e):commands.append(f'.autotest_wait "{e}"')
def write(n,v,offset=0):commands.append(f'eb {addr(n,offset)} {v:02X}')
def key(raw):commands.append(f'eb 2FC {raw:02X}');wait('db $2FC = $FF')
def cursor(x,y):write('cx',x);write('cy',y);write('dirty',1)
def dump(name):commands.append(f'.writemem "{ROOT}/build/{name}.bin" 0 L$C000')
def shot(name):
    wait(f'(db {addr("frame")} & $0F) = 8');wait(f'(db {addr("frame")} & $0F) = $0A')
    commands.append(f'.autotest_saveimage "{ROOT}/build/{name}.png"')
def reset():
    key(0x28)
    # The OS consumes the key before startGame finishes. Wait two game loops.
    wait(f'(db {addr("frame")} & $0F) = 8');wait(f'(db {addr("frame")} & $0F) = $0A')
    wait(f'db {addr("battle",108)} = 0');wait(f'dw {addr("wood")} = $78')
def isolate(a,b,ax,ay,bx,by,hp=None):
    # Test setup only: retire unrelated units and place participants on clear land.
    for i in range(11):
        write('battle',0,i);write('battle',255,11+i);write('battle',0,22+i);write('units',0,i*8+4)
    maxima={0:12,1:12,2:12,3:20,4:14,5:28,6:40,7:20,8:14,9:28,10:40}
    write('battle',maxima[a],a)
    if b is not None:write('battle',maxima[b] if hp is None else hp,b);write('units',bx,b*8);write('units',by,b*8+1)
    write('units',ax,a*8);write('units',ay,a*8+1);write('selected',a);cursor(ax,ay)

commands.append(f'.logopen "{ROOT}/build/combat-emulator.log"')
wait(f'(db $9500 = $70) and (db {addr("frame")} = $52)')
# Archer shoots from four tiles away; the approaching guard dies before reaching it.
isolate(4,7,8,10,12,10,hp=6);cursor(12,10);key(0x21)
wait(f'db {addr("battle",7)} < 6');dump('combat-range');shot('combat-archer')
wait(f'db {addr("battle",7)} = 0');wait(f'db {addr("units",4*8+4)} = 0');dump('combat-ranged-kill')
# A pikeman defeats a knight in melee with its cavalry bonus.
reset();isolate(3,9,8,10,9,10);cursor(9,10);key(0x21)
wait(f'db {addr("battle",9)} < $1C');shot('combat-melee');wait(f'db {addr("battle",9)} = 0');dump('combat-pike-win')
# Ram attacks a real registered fort through the explicit Attack command.
reset();isolate(6,None,25,7,0,0);write('battle',20,73);write('vx',12);cursor(25,7);key(0x3F);wait(f'db {addr("command")} = 4');cursor(26,7);key(0x21)
wait(f'db {addr("battle",73)} = $0A');dump('combat-siege-hit');shot('combat-siege')
wait(f'db {addr("battle",108)} = 1');shot('combat-victory');dump('combat-victory')
# Enemy guard acquires and kills the last friendly military unit without a player order.
reset();isolate(4,9,8,10,9,10);write('battle',3,4)
wait(f'db {addr("battle",108)} = 2');shot('combat-defeat');dump('combat-defeat')
# Restart restores the map, army, economy, health, and intact fort.
reset();shot('combat-restart');dump('combat-restart')
commands.extend(['.logclose','.autotest_exit'])
batch=ROOT/'build/combat.atdbg';batch.write_text('\n'.join(commands)+'\n')
args=[str(ROOT/'.tools/altirra/Altirra64.exe'),'/portabletemp','/baseline','/autotest','/hardware','800','/memsize','48K','/kernel','lle','/ntsc','/nobasic','/run',str(ROOT/'build/RTS.xex'),'/debugcmd',f'.batch "{batch}"']
info=subprocess.STARTUPINFO();info.dwFlags=1;info.wShowWindow=0;p=subprocess.Popen(args,startupinfo=info)
try:p.wait(100)
except subprocess.TimeoutExpired:p.terminate();p.wait();raise
def memory(name):return (ROOT/'build'/(name+'.bin')).read_bytes()
def health(r,i):return r[symbols['battle']+i]
r=memory('combat-range');assert health(r,4)==14 and health(r,7)==3
r=memory('combat-ranged-kill');assert health(r,4)==14 and health(r,7)==0;assert r[symbols['units']+4*8+4]==0
r=memory('combat-pike-win');assert health(r,3)>0 and health(r,9)==0
r=memory('combat-siege-hit');assert r[symbols['battle']+73]==10;assert list(r[symbols['units']+6*8:symbols['units']+6*8+2])==[25,7]
r=memory('combat-victory');assert r[symbols['battle']+108]==1
assert all(r[symbols['world']+y*32+x]==3 for y in (6,7) for x in (26,27,28))
r=memory('combat-defeat');assert r[symbols['battle']+108]==2 and health(r,4)==0
r=memory('combat-restart');assert r[symbols['battle']+108]==0 and r[symbols['battle']+73]==60
assert [health(r,i) for i in range(11)]==[12,12,12,20,14,28,40,20,14,28,40]
assert int.from_bytes(r[symbols['wood']:symbols['wood']+2],'little')==120
names=['combat-archer','combat-melee','combat-siege','combat-victory','combat-defeat','combat-restart']
for name in names:assert (ROOT/'build'/(name+'.png')).stat().st_mtime >= (ROOT/'build/RTS.xex').stat().st_mtime
(ROOT/'build/combat-validation.json').write_text(json.dumps({'native':'PASS','target':'Atari 800 / 48K / NTSC','fixtures':'Participants repositioned and selected health reduced using debugger; player attack orders use normal keyboard input.','checks':['ranged hit and kill without melee damage','pikeman vs knight','ram siege','fort destruction and victory','enemy guard acquisition and army defeat','restart'],'screenshots':names},indent=2)+'\n')
print('Native Atari combat: ranged damage/kill, melee cavalry counter, siege, fort destruction, guard AI, victory/defeat and restart: PASS')
