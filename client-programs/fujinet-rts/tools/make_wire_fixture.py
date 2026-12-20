"""Produce real server-core frames for host and 48K Atari decoder checks."""
from pathlib import Path
import json,struct,subprocess
ROOT=Path(__file__).resolve().parents[1]
def f(k,data):return struct.pack('<HBB',len(data),k,0)+data
p=subprocess.Popen([str(ROOT/'build/rts-worker.exe')],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
def rpc(op,*args):
    data=bytes([op,*args]);p.stdin.write(data+bytes(12-len(data)));p.stdin.flush();r=p.stdout.read(16561);assert len(r)==16561 and r[0];return r[1:177],r[177:]
try:
    s,w=rpc(0,1,0);rpc(1,3,0);s,w=rpc(2);stream=f(2,bytes([5,0,128,128,16,14,64,0,1,0]))
    def window(x,y):return b''.join(w[(y+j)*128+x:(y+j)*128+x+32] for j in range(32))
    def maps(x,y,token):
        block=window(x,y)
        return b''.join(f(3,bytes([i,1,0,x,y,token])+block[i*64:(i+1)*64]) for i in range(16))
    stream+=maps(0,0,0)+f(4,s)
    rpc(3,0,1,0,5,10);s,w=rpc(4)
    stream+=f(10,bytes([32,24,1]))
    stream+=f(3,bytes([0,1,0,0,0,0])+window(0,0)[:64]) # Delayed old cache: ignore.
    stream+=maps(32,24,1)
    rpc(3,0,1,0,127,127)
    for step in range(640):
        s,w=rpc(4)
        if s[20:22]==bytes([127,127]):break
    assert s[20:22]==bytes([127,127]), 'Starter region must connect to the larger world'
    rpc(3,0,1,0,127,126);rpc(4);s,w=rpc(4)
    assert s[20:22]==bytes([127,126])
    rpc(3,0,3,0,125,126)
    for step in range(16):s,w=rpc(4)
    assert s[124:126]==bytes([125,126]) and s[127]>0, 'Far-world house did not complete'
    stream+=f(10,bytes([96,96,2]))+maps(96,96,2)+f(4,s)
    far_state=s
    s=subprocess.check_output([str(ROOT/'build/roster-fixture.exe')]);assert len(s)==176
    roster_state=s
    s=subprocess.check_output([str(ROOT/'build/roster-fixture.exe'),'--queues']);assert len(s)==176
    naval_state=subprocess.check_output([str(ROOT/'build/roster-fixture.exe'),'naval']);assert len(naval_state)==176
    stream+=f(4,roster_state)+f(4,naval_state)+f(4,s)
    s=subprocess.check_output([str(ROOT/'build/roster-fixture.exe'),'qnav']);assert len(s)==176
    stream+=f(4,s)
    # Oversize frame must fail before any payload can overrun the decoder.
    stream+=b'\xff\x7f'
    def arr(n,b):return 'const unsigned char '+n+'['+str(len(b))+']={'+','.join(map(str,b))+'};\n'
    (ROOT/'build/wire-fixture.bin').write_bytes(stream)
    (ROOT/'build/wire_fixture.h').write_text(arr('wireFixture',stream)+arr('stateFixture',s)+arr('rosterFixture',roster_state)+arr('stateFrameFixture',f(4,s)))
    (ROOT/'build/wire-expected.json').write_text(json.dumps({'world_sum':sum(window(96,96))&65535,'frames':58,'invalid_lengths':1,'state':list(s),'roster_state':list(roster_state),'far_state':list(far_state),'naval_state':list(naval_state),'roster_types':12,'buildings':14,'queues_per_team':2,'live_units':16,'bytes':len(stream),'cache_origin':[96,96],'view_token':2,'stale_maps_ignored':1},indent=2)+'\n')
finally:p.stdin.close();p.stdout.close();p.wait()
print(len(stream),'TCP bytes, map + 2 snapshots + deliberate oversize header')
