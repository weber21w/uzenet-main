"""Capture the real 6502 executable in portable Altirra, Atari 800/48K."""
from pathlib import Path
import re,subprocess
ROOT=Path(__file__).resolve().parents[1]
symbols={n:int(a,16) for a,n in re.findall(r'al ([0-9A-Fa-f]+) \._(\w+)',(ROOT/'build/RTS.lbl').read_text())}
commands=[f'.logopen "{ROOT}/build/altirra.log"',f'.autotest_wait "(db $9500 = $70) and (db ${symbols["frame"]:04X} = $52)"']
def wait(expr):commands.append(f'.autotest_wait "{expr}"')
def shot(name):
    # Let a full rendered frame catch up with the state change before capture.
    wait(f'(db {address("frame")} & $0F) = 8')
    wait(f'(db {address("frame")} & $0F) = $0A')
    commands.append(f'.autotest_saveimage "{ROOT}/build/{name}.png"')
def address(n):return f'${symbols[n]:04X}'
def write(n,value):commands.append(f'eb {address(n)} {value:02X}')
def key(raw):
    commands.append(f'eb 2FC {raw:02X}');wait('db $2FC = $FF')
    commands.append(f'.writemem "{ROOT}/build/debug-current.bin" 0 L$C000')
def cursor(x,y):write('cx',x);write('cy',y);write('dirty',1)
shot('atari-prototype')
# Feed keys through the Atari OS keyboard buffer, not through direct function calls.
cursor(7,6);key(0x21);wait(f'db {address("units")} = 7');shot('atari-move')
key(0x12);wait(f'db {address("command")} = 1');cursor(4,6);key(0x21);wait(f'dw {address("wood")} = $82');shot('atari-chop')
key(0x15);wait(f'db {address("command")} = 2');cursor(6,6);key(0x21);wait(f'dw {address("wood")} = $5A');shot('atari-build')
for slot,x,name in ((3,8,'pikeman'),(4,9,'archer'),(5,10,'knight'),(6,12,'ram')):
    cursor(x,10);key(0x21);wait(f'db {address("selected")} = {slot:X}')
    wait(f'db {address("command")} = 0');shot('atari-'+name)
    # Non-villagers must ignore work commands, and accept a move instead.
    key(0x12);key(0x15)
    commands.append(f'.autotest_assert "db {address("command")} = 0"')
    cursor(x,9);key(0x21);wait(f'db ${symbols["units"]+slot*8+1:04X} = 9')
    wait(f'db ${symbols["units"]+slot*8+4:04X} = 0')
shot('atari-army')
key(0x16);wait(f'db {address("command")} = 3')
key(0x1C);wait(f'db {address("modal")} = 1');shot('atari-help')
key(0x1C);wait(f'db {address("modal")} = 0');cursor(31,31);wait(f'(db {address("vx")} = $0C) and (db {address("vy")} = $15)');shot('atari-scroll')
cursor(31,9);wait(f'db {address("vy")} = 9');shot('atari-enemy')
commands.extend([f'.writemem "{ROOT}/build/ram.bin" 0 L$C000','.logclose','.autotest_exit'])
batch=ROOT/'build/capture.atdbg';batch.write_text('\n'.join(commands)+'\n')
args=[str(ROOT/'.tools/altirra/Altirra64.exe'),'/portabletemp','/baseline','/autotest','/hardware','800','/memsize','48K','/kernel','lle','/ntsc','/nobasic','/run',str(ROOT/'build/RTS.xex'),'/debugcmd',f'.batch "{batch}"']
info=subprocess.STARTUPINFO();info.dwFlags=1;info.wShowWindow=0
p=subprocess.Popen(args,startupinfo=info)
try:p.wait(90)
except subprocess.TimeoutExpired:p.terminate();p.wait();raise
assert (ROOT/'build/atari-prototype.png').is_file(),(ROOT/'build/altirra.log').read_text(errors='replace')
ram=(ROOT/'build/ram.bin').read_bytes();assert ram[0x9500]==0x70;assert ram[symbols['cx']]==31;assert int.from_bytes(ram[symbols['wood']:symbols['wood']+2],'little')==90
assert ram[symbols['world']+6*32+4]==2
assert [ram[symbols['world']+y*32+x] for y in (6,7) for x in (6,7)]==[7,8,9,10]
assert ram[symbols['vx']]==12 and ram[symbols['vy']]==9
assert ram[symbols['selected']]==6 and ram[symbols['command']]==3
for slot,x,kind in ((3,8,1),(4,9,2),(5,10,3),(6,12,4)):
    u=ram[symbols['units']+slot*8:symbols['units']+(slot+1)*8]
    assert list(u[:5])==[x,9,kind,0,0],(slot,list(u))
for name in ('atari-prototype','atari-move','atari-chop','atari-build','atari-help','atari-scroll','atari-enemy','atari-pikeman','atari-archer','atari-knight','atari-ram','atari-army'):assert (ROOT/'build'/(name+'.png')).is_file(),name
print('Atari 800 48K: villagers, all four military types selected/moved, military work commands rejected, Stop, chopping/building, help/back, scroll bounds, enemy palette and actual screenshots: PASS')
