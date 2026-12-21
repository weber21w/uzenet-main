"""Run a real WATCH replay via UI and compare every AVR physics tick to host.

Only selector index/cursor are set in disposable emulator RAM. No actors,
terrain, replay commands or executable instructions are patched.
"""
import gzip
import json
import struct
from cuex_blocker_probe import finish_call

def verify(api,sym,level,trace):
    raw=trace.read_bytes()
    if trace.suffix=='.gz': raw=gzip.decompress(raw)
    lines=raw.decode().splitlines(); header=json.loads(lines[0])
    assert header['format']=='megalemmings-trace-v1' and header['level']==level
    rows={r['tick']:r for r in map(json.loads,lines[1:]) if r['tick']>=0}
    def read(name,n=1): return api.memory('SRAM',sym[name],n)
    def put(address,data): api.command(f'WRITE_MEM SRAM {address&4095} '+' '.join(map(str,data)))
    api.command('SET_INPUT 0 256 4'); api.frames(100)
    assert read('gameBits')[0]>>5==1,'selector not reached'
    # A normal selector move refreshes preview, metadata and WATCH availability.
    put(sym['levelIndex'],struct.pack('<H',level-1 if level else 1))
    put(sym['input']+4,[92 if level else 1,60])
    api.command('SET_INPUT 0 256 4'); api.frames(30)
    assert int.from_bytes(read('levelIndex',2),'little')==level
    assert int.from_bytes(read('titleScrollClock',2),'little')&0x8000,'WATCH not available'
    put(sym['input']+4,[52,60])
    pc=sym['physicsTick']//2
    api.command(f'BREAK SET {pc}'); api.command('SET_INPUT 0 256 4')
    checked=0; samples=[]
    for tick in range(len(rows)):
        for _ in range(30):
            api.frames(50)
            if api.command('READ_REGS')['pc']&0x7fff==pc: break
        assert api.command('READ_REGS')['pc']&0x7fff==pc,('physics not reached',tick,api.command('GET_STATE'))
        assert int.from_bytes(read('replayTick',2),'little')==tick,('tick skipped',tick)
        api.command('BREAK CLEAR ALL'); finish_call(api,'physicsTick')
        expected=rows[tick]
        mode=read('gameBits')[0]>>5
        for key,actual in [('mode',mode),('spawned',read('spawned')[0]),('saved',read('saved')[0]),('dead',read('dead')[0])]:
            assert actual==expected[key],(tick,key,actual,expected[key])
        actors=[]
        memory=api.memory('SPIRAM',0xfda8,600)
        for i in range(60):
            b=memory[i*10:(i+1)*10]
            state=b[4]&15
            if not state: continue
            direction=(b[4]>>4)&3
            actors.append(dict(id=i,x=struct.unpack_from('<h',b)[0],y=struct.unpack_from('<h',b,2)[0],
                               dir=direction if direction<2 else direction-4,state=state,frame=b[4]>>6,
                               flags=b[5]&15,fall=b[6],fallen=b[7],timer=b[8],work=b[9]))
        assert actors==expected['actors'],('actor mismatch',tick,actors,expected['actors'])
        assert read('gameBits',2)[1]&7==7,('WATCH cancelled',tick)
        checked+=1
        if tick in (124,125,126,127,173,174) or mode!=3:
            samples.append(dict(tick=tick,saved=read('saved')[0],mode=mode))
        if mode!=3: break
        api.command(f'BREAK SET {pc}')
    assert checked==len(rows) and read('gameBits')[0]>>5==5
    return dict(passed=True,level=level,checked_ticks=checked,samples=samples,
                counts_and_all_actor_fields_match=True,normal_ui_watch=True,executable_unchanged=True)
