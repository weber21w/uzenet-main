"""Run two real AVR ROMs through CUzeBox TCP serial as a local UzeLink cable."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import time
sys.dont_write_bytecode=True
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('emulator',type=Path)
p.add_argument('--frames',type=int,default=300)
args=p.parse_args()
exe=args.emulator.resolve()
sys.path.insert(0,str(exe.parent/'tools'))
from cuzebox_api import CUzeBoxApi
out=root/'build/cable-emulator'
out.mkdir(parents=True,exist_ok=True)
listing=(root/'default/KittyBros.lss').read_text()
main=re.search(r'^[0-9a-f]+ <main>:\n(.*?)(?=^[0-9a-f]+ <)',listing,re.M|re.S)[1]
instructions=list(re.finditer(r'^\s*([0-9a-f]+):\s+(?:[0-9a-f]{2} )+\s*(.*)$',main,re.M))
wait=next(i for i,m in enumerate(instructions) if '<WaitVsync>' in m[2])
start=int(instructions[wait+1][1],16)//2
render=[m for m in instructions if '<renderFrame>' in m[2]][-1]
tails={int(m[1],16)//2 for m in re.finditer(r'(?:rjmp|jmp).*?; 0x([0-9a-f]+) <main\+',main[render.start():]) if int(m[1],16)<start*2}
assert len(tails)==1,tails
end=tails.pop()
def port():
    with socket.socket() as s:
        s.bind(('127.0.0.1',0)); return s.getsockname()[1]
serial_port=port()
processes=[]; clients=[]; addresses=[{},{}]
def cmd(side,text):
    r=clients[side].command(text); assert r.get('ok'),(side,text,r); return r
def run(frames):
    for side in range(2): cmd(side,f'RUN_FRAMES {frames}')
    for c in clients: c.wait_run_complete(timeout=30)
def symbol(side,name):
    if name not in addresses[side]: addresses[side][name]=cmd(side,'READ_SYMBOL '+name)['addr']
    return addresses[side][name]
def read(side,name,size):
    return bytes(cmd(side,f'READ_MEM SRAM {symbol(side,name)} {size}')['values'])
def watermark_write(side,address,data):
    # CUzeBox's raw SRAM array uses CPU address & 0xfff; the top 256 SRAM
    # bytes (CPU 0x1000..0x10ff) are array indices 0..0xff, not CPU registers.
    at=0
    while at<len(data):
        index=(address+at)&0xfff
        size=min(32,len(data)-at,4096-index)
        r=cmd(side,f'WRITE_MEM SRAM {index} '+' '.join(map(str,data[at:at+size])))
        assert r['written']==size
        at+=size
def watermark_read(side,address,length):
    result=b''
    while len(result)<length:
        index=(address+len(result))&0xfff
        size=min(128,length-len(result),4096-index)
        result+=bytes(cmd(side,f'READ_MEM SRAM {index} {size}')['values'])
    return result
fields=dict(cats=112,enemies=88,ticks=2,spawnTimer=2,bonusTimer=2,bonusMask=2,
    wave=1,quota=1,spawned=1,defeated=1,bell=1,playerCount=1,phaseIndex=1,
    group=1,bonus=1,phaseDone=1,bumpOwner=1,frozenMask=1,campLevel=4,campTicks=4,
    ice=14,hazards=18,mode=1,paused=1,transition=2,previous=4)
histories=[{},{}]; matched=set(); reports=[]
watermarks=[None,None]
memory=json.loads((root/'default/mode13-memory.json').read_text())
try:
    for side in range(2):
        directory=out/str(side); directory.mkdir(exist_ok=True)
        (directory/'config.cfg').write_text('ApiServer=0\nFrameRateLimiter=0\n')
        api_port=port()
        processes.append(subprocess.Popen([str(exe),'--headless','--paused','--api-port',str(api_port)],cwd=directory,
            env=dict(os.environ,SDL_VIDEODRIVER='invalid-headless-test',SDL_AUDIODRIVER='invalid-headless-test'),
            stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,creationflags=subprocess.CREATE_NO_WINDOW))
        client=CUzeBoxApi(port=api_port); clients.append(client); client.wait_ready(15)
        cmd(side,f'LOAD_ROM WAIT {root/"default/KittyBros.uze"}')
        cmd(side,f'LOAD_SYMBOLS {root/"default/KittyBros.elf"}')
        cmd(side,'SERIAL_SET TCP_HOST 127.0.0.1')
        cmd(side,f'SERIAL_SET TCP_PORT {serial_port}')
        cmd(side,f'SERIAL_SET TCP_MODE {1 if side==0 else 0}')
        cmd(side,'SERIAL_SET ROUTE 5')
    run(360)
    for side in range(2): cmd(side,f'SCREENSHOT {out/str(side)/"title.bmp"}')
    for _ in range(2):
        for side in range(2): cmd(side,'SET_INPUT 0 32 2')
        run(4)
        for side in range(2): cmd(side,'CLEAR_INPUT 0')
        run(3)
    for side in range(2): cmd(side,'SET_INPUT 0 8 2')
    run(4)
    for side in range(2):
        cmd(side,'CLEAR_INPUT 0'); assert read(side,'mode',1)==bytes([6])
    run(3)
    cmd(1,'SET_INPUT 0 32 2'); run(4); cmd(1,'CLEAR_INPUT 0'); run(3)
    assert int.from_bytes(read(0,'transition',2),'little')==1
    assert int.from_bytes(read(1,'transition',2),'little')==2
    for side in range(2): cmd(side,'SET_INPUT 0 8 2')
    run(4)
    for side in range(2): cmd(side,'CLEAR_INPUT 0')
    # B is jump during gameplay but cancels the connection screen. Keep pads
    # neutral until both consoles have crossed the cable's startup barrier.
    for _ in range(60):
        run(4)
        if all(read(side,'playerCount',1)==bytes([4]) and read(side,'mode',1)==bytes([1]) for side in range(2)):
            break
    else:
        raise AssertionError([(read(side,'mode',1).hex(),cmd(side,'SERIAL_STATUS')) for side in range(2)])
    for iteration in range(args.frames*5+180):
        if iteration%60==0:
            for side in range(2):
                cmd(side,f'SET_INPUT 0 {129 if (iteration//60+side)%2 else 65} 60')
                cmd(side,f'SET_INPUT 1 {65 if (iteration//60+side)%2 else 129} 60')
        for side in range(2):
            cmd(side,'STEP_INTO'); cmd(side,f'RUN_TO {end}')
        for side in range(2):
            deadline=time.monotonic()+10
            while not cmd(side,'GET_STATE')['paused']:
                assert time.monotonic()<deadline
                time.sleep(.001)
            assert read(side,'mode',1)!=bytes([5]),(side,iteration,'link error')
            if read(side,'playerCount',1)!=bytes([4]) or read(side,'mode',1)!=bytes([1]): continue
            if watermarks[side] is None:
                regs=cmd(side,'READ_REGS')
                low=256+memory['static_sram']; high=regs['sp']-4
                assert low<high,(low,high)
                # Only currently unused SRAM, below the live foreground stack.
                pattern=bytes(((a*37)^0xa5)&255 for a in range(low,high))
                watermark_write(side,low,pattern)
                watermarks[side]=(low,pattern)
            link=read(side,'kittyTransport',4)
            frame=int.from_bytes(link[2:4],'little')
            state={name:read(side,name,size).hex() for name,size in fields.items()}
            digest=hashlib.sha256(json.dumps(state,sort_keys=True).encode()).hexdigest()
            if frame in histories[side]: assert histories[side][frame][0]==digest,(side,frame,'state changed without a grant')
            histories[side][frame]=(digest,state)
            if frame in histories[side^1]:
                other=histories[side^1][frame]
                assert other[0]==digest,(frame,{k:(v,other[1][k]) for k,v in state.items() if v!=other[1][k]})
                matched.add(frame)
        if len(matched)>=args.frames: break
        if iteration and iteration%60==0: print(f'paired AVR: {len(matched)} matched frames',flush=True)
    assert len(matched)>=args.frames,(len(matched),[max(h,default=-1) for h in histories])
    for side in range(2):
        cmd(side,f'SCREENSHOT {out/str(side)/"four-cat-play.bmp"}')
        low,pattern=watermarks[side]
        observed=watermark_read(side,low,len(pattern))
        untouched=next((i for i,(a,b) in enumerate(zip(pattern,observed)) if a!=b),len(pattern))
        reports.append(dict(serial=cmd(side,'SERIAL_STATUS'),last_frame=max(histories[side]),
                            observed_unused_sram_prefix=untouched))
    cat_positions=[{bytes.fromhex(v[1]['cats'])[i*28:i*28+4] for v in histories[0].values()} for i in range(4)]
    assert all(len(positions)>1 for positions in cat_positions),'all four cats must move'
    result=dict(rom_sha256=hashlib.sha256((root/'default/KittyBros.uze').read_bytes()).hexdigest(),
        matched_frames=len(matched),first=min(matched),last=max(matched),peers=reports)
    result['distinct_cat_positions']=[len(positions) for positions in cat_positions]
    (out/'results.json').write_text(json.dumps(result,indent=2)+'\n')
    print(f'PASS: {len(matched)} matching four-player AVR states across two emulators, two active local pads per console')
    for side in range(2): cmd(side,'QUIT')
finally:
    for c in clients: c.close()
    for process in processes:
        if process.poll() is None: process.terminate()
        process.wait(timeout=10)
