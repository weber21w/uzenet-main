#!/usr/bin/env python3
"""Actual AVR hazard preparation: scalar cache oracle and HUD ownership.

Runs controlled inputs at normal post-publish call boundaries, with real SPI
and scanline interrupts. Never patches executable code or the return stack.
"""
import argparse,hashlib,json,os,random,re,shutil,socket,subprocess,time
from pathlib import Path
from avr_model import AVR
from emulator_api import Api

root=Path(__file__).resolve().parents[1];out=root/'default/assembly-hazard-prep-validation'
parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--baseline',action='store_true');args=parser.parse_args()
folder=out/('emulator-before' if args.baseline else 'emulator');folder.mkdir(exist_ok=True)
report_path=out/('hazard-game-before.json' if args.baseline else 'hazard-game.json')
report_path.write_text('{"passed":false}\n')
symbols_path=out/'before.sym' if args.baseline else root/'default/network-validation/MEGALEMM.sym'
sym={v[-1]:int(v[0],16) for line in symbols_path.read_text().splitlines() if len(v:=line.split())==3}
code=AVR(None).code
if args.baseline:
    code={}
    for line in (out/'before.lss').read_text().splitlines():
        m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)\s*(\w+)\s*(.*)',line)
        if m:
            pc,raw,op,operands=m.groups();target=re.search(r';\s*0x([0-9a-f]+)',operands)
            code[int(pc,16)]=(len(raw.split()),op,operands,int(target[1],16) if target else None)
returns=[(pc+size)//2 for pc,(size,op,_,target) in code.items()
         if op in ('call','rcall') and target==sym['World_PrepareHazardAnimationStep']]
assert len(returns)==1,returns
ret=returns[0];rom=folder/'MEGALEMM.uze';shutil.copy2(out/'before.uze' if args.baseline else root/'default/MEGALEMM.uze',rom)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=3\nResidentBootloader=1\nResidentBootloaderFile=/mnt/c/cuzebox-ex-main/Bootloader.hex\nAudioMasterVolume=0\n')
log=(folder/'emulator.log').open('w');api=None
process=subprocess.Popen(['/mnt/c/uzebox-master/demos/SFA2/build/network-stack/emulator/cuzebox',str(rom)],cwd=folder,
    env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log)

def put(region,address,data):
    for i in range(0,len(data),256):
        addr=(address+i)&4095 if region=='SRAM' else address+i
        api.command(f'WRITE_MEM {region} {addr} '+' '.join(map(str,data[i:i+256])))
def read(name,n=1):return api.memory('SRAM',sym[name],n)
def stop(name):
    api.command('BREAK CLEAR ALL');api.command(f'BREAK SET {sym[name]//2}');api.frames(20)
    assert api.command('READ_REGS')['pc']==sym[name]//2,name
def oracle(cache,data,occ,width,height,flags,cx,cy):
    hdr=cache[:7];cx&=65534
    same=int.from_bytes(hdr[1:3],'little')==cx and hdr[3]==(cy&255)
    if hdr[0] in (0xa7,0xa5) and same:return 1
    if hdr[0]!=0xa6 or not same:
        hdr=bytearray([0xa6,cx&255,cx>>8,cy&255,0,0,0]);cache[:7]=hdr
    count=int.from_bytes(hdr[4:6],'little');sy=hdr[6]
    if count>497 or sy>64:cache[0]=0xa5;return 1
    addr=7+sy+count*2;overflow=False;rows=exact=0;pending=[]
    def flush(kind,start,length):
        nonlocal count,overflow,addr,pending
        if not kind:return
        if count>=497:overflow=True;return
        pending.extend([start|(128 if kind==2 else 0),length]);count+=1
        if len(pending)==16:cache[addr:addr+16]=bytes(pending);addr+=16;pending=[]
    while sy<64 and rows<8 and not overflow:
        wy=(cy+sy)&65535;rowaddr=addr;old=count;addr+=1
        sx=kind=start=length=0
        if flags&2:wy%=height
        if wy<height:
            while sx<96 and not overflow:
                wx=(cx+sx)&65535
                if flags&1:wx%=width
                if wx>=width:n=96-sx;occupied=False;rx=0
                else:
                    rx=wx&7;n=min(8-rx,96-sx,width-wx);ti=(wy//8)*76+wx//8
                    occupied=bool(occ[ti//8]&(1<<(ti&7)))
                    if occupied:exact+=1
                for j in range(n):
                    t=0
                    if occupied:
                        px=rx+j;v=data[ti*16+(wy&7)*2+px//4]
                        t=(v>>(6-2*(px&3)))&3
                        if t==3:t=0
                    if t==kind:
                        if kind:length+=1
                    else:
                        flush(kind,start,length);kind=t
                        if kind:start=sx+j;length=1
                        else:length=0
                sx+=n
            if not overflow:flush(kind,start,length)
        if pending:cache[addr:addr+len(pending)]=bytes(pending);addr+=len(pending);pending=[]
        cache[rowaddr]=(count-old)&255;sy+=1;rows+=1
        if exact>=20:break
    if overflow:cache[0]=0xa5;return 1
    cache[:7]=bytes([0xa7 if sy>=64 else 0xa6,cx&255,cx>>8,cy&255,count&255,count>>8,sy])
    return int(sy>=64)

try:
    for _ in range(100):
        try:api=Api(port,False);break
        except OSError:assert process.poll() is None;time.sleep(.1)
    assert api
    api.command('LOAD_ROM WAIT '+str(rom));api.frames(300);assert read('dataReady')==b'\1'
    api.command('SET_INPUT 0 256 4');api.frames(100);assert read('gameBits')[0]>>5==1
    put('SRAM',sym['input']+4,[37,60]);api.command('SET_INPUT 0 256 4')
    for _ in range(9):api.frames(100)
    assert read('gameBits')[0]>>5==3
    rng=random.Random(105);results=[]
    specs=[(608,200,0,0,0,'empty'),(608,200,0,162,66,'water'),
           (608,200,0,163,66,'fire'),(608,200,0,0,0,'exit'),
           (608,200,0,7,5,'random'),(608,200,0,0,0,'overflow'),
           (608,200,0,606,198,'random'),(7,9,3,6,8,'water'),
           (97,200,1,95,0,'fire'),(608,9,2,0,8,'water')]
    for case,(width,height,flags,cx,cy,pattern) in enumerate(specs):
        data=bytearray(30400)
        for i in range(len(data)):
            data[i]={'empty':0,'water':0x55,'fire':0xaa,'exit':0xff,
                     'random':rng.randrange(256),'overflow':0x66}[pattern]
        occ=bytearray(238)
        for ti in range(1900):
            if any(data[ti*16:ti*16+16]):occ[ti//8]|=1<<(ti&7)
        expected=bytearray([0xa5]*1065);expected[:7]=bytes(7)
        # Freeze at the regular protected post-publish boundary before writing.
        stop('Game_AfterPublish')
        put('SPIRAM',0x82c0,data);put('SPIRAM',65536+0xf7e8,occ)
        put('SPIRAM',65536+0xfbd6,expected)
        min_gap=4096
        for step in range(65):
            put('SRAM',sym['loadChunk'],[width&255,width>>8,height&255,height>>8,flags|0x40,255,0,0])
            for name,value in (('cameraX',cx),('cameraY',cy),('hazardLastCameraX',cx),('hazardLastCameraY',cy)):
                put('SRAM',sym[name],[value&255,value>>8])
            phase=read('physicsPhase')[0];put('SRAM',sym['physicsPhase'],[phase&252])
            stop('World_PrepareHazardAnimationStep')
            # Check the actual caller passed the intended camera, not only the
            # direct helper. The front page must stay immutable across IRQs.
            before=api.command('READ_REGS')['regs']
            assert before[24]+256*before[25]==cx and before[22]+256*before[23]==cy
            front=read('hudFrontPage')[0];hud=sym['hudVram']+front*57;back=sym['hudVram']+(front^1)*57
            front_before=api.memory('SRAM',hud,57);tail_before=api.memory('SRAM',back+34,23)
            frame=read('displayBuffer',3072)
            done=oracle(expected,data,occ,width,height,flags,cx,cy)
            api.command('STACK_PROBE CLEAR');api.command('BREAK CLEAR ALL');api.command(f'BREAK SET {ret}');api.frames(20)
            assert api.command('READ_REGS')['pc']==ret,(case,step,ret,api.command('READ_REGS'))
            after=api.command('READ_REGS')['regs']
            assert after[24]==done and all(after[r]==before[r] for r in [1,*range(2,18),28,29])
            actual=api.memory('SPIRAM',65536+0xfbd6,1065)
            assert actual==expected,(case,step,next((i for i,(a,b) in enumerate(zip(actual,expected)) if a!=b),None))
            assert api.memory('SRAM',hud,57)==front_before
            assert api.memory('SRAM',back+34,23)==tail_before
            assert read('displayBuffer',3072)==frame
            stack=api.command('STACK_PROBE');gap=stack['minimum_sp']+1-(sym['_end']&65535);min_gap=min(min_gap,gap)
            if done:break
            stop('Game_AfterPublish')
        assert step<65
        results.append(dict(pattern=pattern,width=width,height=height,flags=flags,camera=[cx,cy],slices=step+1,
                            cache_state=expected[0],runs=int.from_bytes(expected[4:6],'little'),observed_gap=min_gap))
        print('PASS actual AVR hazard build',results[-1],flush=True)
    report=dict(passed=True,cases=results,real_spi=True,scanline_interrupts=True,cache_matches_scalar=True,
                front_hud_and_display_immutable=True,back_tail_immutable=True,abi_preserved=True,
                rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest())
    report_path.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
finally:
    if api:
        try:api.command('QUIT');api.close()
        except Exception:pass
    try:process.wait(timeout=3)
    except subprocess.TimeoutExpired:process.terminate();process.wait(timeout=3)
    log.close()
