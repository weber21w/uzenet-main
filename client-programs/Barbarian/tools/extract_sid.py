"""Execute the supplied PSID with py65 and capture ordered writes and CIA timing.

Install py65 1.2.0 into build/py65-deps, or use an installed copy. No tune code
runs on AVR. Unsupported CPU instructions and non-returning routines fail.
"""
from pathlib import Path
import sys,json,hashlib,struct,argparse
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/py65-deps'))
from py65.devices.mpu6502 import MPU

def capture(path,song,ticks,until_loop=False):
    blob=path.read_bytes()
    assert blob[:4]==b'PSID'
    version,offset,load,init,play,songs,start=struct.unpack('>7H',blob[4:18])
    assert version in (1,2,3,4) and play and 1<=song<=songs
    if version>=2:assert int.from_bytes(blob[118:120],'big')&12==4,'This prototype requires a PAL SID'
    speed=int.from_bytes(blob[18:22],'big')
    touched=set()
    class Memory(list):
        def __setitem__(self,address,value):
            super().__setitem__(address,value)
            if isinstance(address,int):touched.add(address)
            if isinstance(address,int) and 0xd400<=address<=0xd418:
                writes.append([cpu.processorCycles,address-0xd400,value])
    mem=Memory([0]*65536);writes=[];cpu=MPU(memory=mem)
    payload=blob[offset:]
    if not load:load=int.from_bytes(payload[:2],'little');payload=payload[2:]
    assert load+len(payload)<=65536
    mem[load:load+len(payload)]=payload
    mem[1]=0x37;mem[0x2a6]=1
    def call(address,a=0):
        cpu.pc=address;cpu.a=a;cpu.x=cpu.y=0;cpu.sp=0xfd
        # RTS returns to $0200, outside this tune's loaded memory.
        mem[0x1fe]=0xff;mem[0x1ff]=1
        for _ in range(200000):
            if cpu.pc==0x200:return
            op=mem[cpu.pc]
            assert cpu.disassemble[op][0]!='???',('Unsupported opcode',hex(cpu.pc),hex(op))
            cpu.step()
        raise RuntimeError('SID routine did not return')
    call(init,song-1)
    init_writes=writes[:];writes.clear()
    frames=[];elapsed=0;seen={};loop_frame=None
    for tick in range(ticks):
        before=cpu.processorCycles;call(play)
        timer=mem[0xdc04]|mem[0xdc05]<<8
        # PAL clock from PSID flags. CIA zero/unset uses the documented 60Hz
        # default. Keep the actual timer period, not a guessed video cadence.
        period=(timer+1 if timer else round(985248/60)) if speed&(1<<min(song-1,31)) else 19656
        frames.append(dict(cycles=period,cpu_cycles=cpu.processorCycles-before,
                           writes=[[max(0,c-before),r,v] for c,r,v in writes]))
        writes.clear();elapsed+=period
        if until_loop:
            key=bytes(mem[a] for a in sorted(touched))+bytes([cpu.p])
            if key in seen:loop_frame=seen[key];break
            seen[key]=len(frames)
    return dict(source=str(path.relative_to(ROOT)),source_sha256=hashlib.sha256(blob).hexdigest(),
                song=song,songs=songs,clock_hz=985248,init=init,play=play,init_writes=init_writes,
                frames=frames,seconds=elapsed/985248,
                periods=sorted(set(f['cycles'] for f in frames)),
                cia_timed=bool(speed&(1<<min(song-1,31))),loop_frame=loop_frame)

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--song',type=int,default=1);p.add_argument('--ticks',type=int,default=7200)
    args=p.parse_args();out=ROOT/'build/sid';out.mkdir(exist_ok=True)
    data=capture(ROOT/'resources/misc/Barbarian.sid',args.song,args.ticks)
    (out/'registers.json').write_text(json.dumps(data,separators=(',',':')))
    print(json.dumps({k:v for k,v in data.items() if k!='frames' and k!='init_writes'}))
    print('Writes:',sum(len(f['writes']) for f in data['frames']))
