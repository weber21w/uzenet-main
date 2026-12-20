"""Play Base 1 in CUzeBoxEX with the bot of compare_base.py, field by field, and compare
the port's game variables with the host core that was proven against the NES."""
import argparse,json,random,time
import compare_base as N
from base_core import Core
from check_base import Run,E
q=argparse.ArgumentParser();q.add_argument('--fields',type=int,default=7000);q.add_argument('--seed',type=int,default=2)
q.add_argument('--weapon',type=lambda v:int(v,16),default=0x13);q.add_argument('--every',type=int,default=300);q.add_argument('--mortal',action='store_true');q.add_argument('--wav')
a=q.parse_args()
c=Core();r=Run();sym=r.sym;t0=time.time()
host=c.map
inv={m:n for n,m in c.sym.items()}
where={}
for ad in host:                                   # NES address -> address in the port
    if ad in c.info['single']:where[ad]=sym[f'nes_{ad:03x}']
for k,v in c.info['kinds'].items():
    for s,f in v['fields'].items():
        for n in range(v['count']):
            if int(s,16)+n in host:where[int(s,16)+n]=sym[f'nes_{k}']+f+n*v['stride']
lo,hi=min(where.values()),max(where.values())+1
def snap():
    b=r.a.memory('SRAM',lo,hi-lo);return {ad:b[p-lo] for ad,p in where.items()}
def poke(ad,v):r.a.command(f'WRITE_MEM SRAM {where[ad]} {v}');c[ad]=v
def done():r.a.command('STEP_INTO');r.a.command('RUN_TO %d'%(r.code['BaseLogicDone']//2));r.a.wait()
try:
    done();s=snap();ram=bytearray(2048)
    for ad,v in s.items():ram[ad]=v
    c.load(bytes(ram));rnd=random.Random(a.seed);st={};bad={};old=None;late=r.ram('base_late',2);events=[];skips=0
    sound=bytearray();since=0
    for k in range(a.fields):
        if not a.mortal:poke(0xb0,0x80)
        if a.weapon:poke(0xaa,a.weapon)
        r.pads(N.bot(c,k,rnd,st));f=r.ram('base_fields',2);done();n=(r.ram('base_fields',2)-f)&65535
        p=r.a.memory('SRAM',sym['pads'],2)
        if n!=1:skips+=1
        since+=n
        if a.wav and since>=15:sound+=bytes(r.a.command(f'AUDIO_SCOPE SOURCE {since*262}')['samples']);since=0
        for _ in range(n):c.tick(*p)
        s=snap()
        for ad,v in s.items():
            if v!=c[ad] and ad not in bad and ad not in N.IGNORE:bad[ad]=(k,v,c[ad]);print('differs',k,hex(ad),v,c[ad])
        if len(bad)>20:break
        now=(c[0x64],c[0x65],c[0x2c]);l=r.ram('base_late',2)
        if l!=late:events.append((k,l-late,now));late=l
        if now!=old:print(k,now,'late',l,'misses',r.ram('video_misses'),'pcm',r.ram('pcm_underruns'));old=now;r.shot(f'p{k:05d}')
        elif k%a.every==0:r.shot(f'p{k:05d}')
        if c[0x2c] not in(4,8,9,10):break
    r.a.frames(60);r.shot('end')
    if a.wav:
        import wave
        with wave.open(a.wav,'wb') as w:w.setnchannels(1);w.setsampwidth(1);w.setframerate(15734);w.writeframes(bytes(sound))
        print('sound',len(sound),'min',min(sound),'max',max(sound))
    print('fields',k+1,'differing variables',len(bad),'of',len(where),'late pictures',late,'skips',skips,'max objects',r.ram('object_count'),f'{time.time()-t0:.0f}s');print('late',events[:60])
finally:r.close()
