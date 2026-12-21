#!/usr/bin/env python3
"""Exercise both actual AVR bomber paths against controlled SPI terrain.

Runs under WSL with the same strict SPI/STACK_PROBE emulator as networking.
Only disposable emulator RAM is modified. Expected craters and trigger-preserved
world pixels are calculated independently of the tile worker.
"""
import argparse,hashlib,json,os,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api

root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--baseline',action='store_true');args=p.parse_args()
out=root/'default/assembly-circle-validation';folder=out/('emulator-before' if args.baseline else 'emulator');folder.mkdir(exist_ok=True)
report_file=out/('circle-game-before.json' if args.baseline else 'circle-game.json')
report_file.write_text('{"passed":false}\n')
symbol_file=out/'before.sym' if args.baseline else root/'default/network-validation/MEGALEMM.sym'
sym={v[-1]:int(v[0],16) for line in symbol_file.read_text().splitlines() if len(v:=line.split())==3}
rom=folder/'MEGALEMM.uze';shutil.copy2(out/'MEGALEMM.uze' if args.baseline else root/'default/MEGALEMM.uze',rom)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=3\nResidentBootloader=1\nResidentBootloaderFile=/mnt/c/cuzebox-ex-main/Bootloader.hex\nAudioMasterVolume=0\n')
log=(folder/'emulator.log').open('w');api=None
process=subprocess.Popen(['/mnt/c/uzebox-master/demos/SFA2/build/network-stack/emulator/cuzebox',str(rom)],
    cwd=folder,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log)

def read(name,n=1):return api.memory('SRAM',sym[name],n)
def put(region,address,data):
    if region=='SRAM':address&=4095
    api.command(f'WRITE_MEM {region} {address} '+' '.join(map(str,data)))
def stop_at(name):
    pc=sym[name]//2;api.command(f'BREAK SET {pc}');api.frames(20)
    assert api.command('READ_REGS')['pc']==pc,('did not reach',name)
def leave_break():
    api.command('BREAK CLEAR ALL');api.command('STEP_INTO');api.wait()

try:
    for _ in range(100):
        try:api=Api(port,False);break
        except OSError:
            assert process.poll() is None;time.sleep(.1)
    assert api
    api.command('LOAD_ROM WAIT '+str(rom));api.frames(300)
    assert read('dataReady')==b'\1'
    api.command('SET_INPUT 0 256 4');api.frames(100)
    assert read('gameBits')[0]>>5==1
    put('SRAM',sym['input']+4,[37,60]);api.command('SET_INPUT 0 256 4')
    for _ in range(20):
        api.frames(50)
        if read('gameBits')[0]>>5==3 and read('spawned')[0]:break
    assert read('gameBits')[0]>>5==3
    assert int.from_bytes(read('levelMeta',2),'little')>=80
    assert int.from_bytes(api.memory('SRAM',sym['levelMeta']+2,2),'little')>=80
    cases=[]
    for mode,radius in ((0,9),(1,11)):
        # Wait for an active render slot, then modify its full SPI state at the
        # next physics entry. Physics rebuilds its collision cache afterward.
        for _ in range(20):
            lems=api.memory('SPIRAM',0xfda8,600)
            active=next((i for i in range(60) if lems[i*10+4]&15),None)
            if active is not None:break
            api.frames(50)
        assert active is not None
        stop_at('physicsTick')
        lems=api.memory('SPIRAM',0xfda8,600)
        active=next(i for i in range(60) if lems[i*10+4]&15)
        cx=cy=64;tx0=ty0=(64-radius)//8;tx1=ty1=(64+radius)//8
        solid={};steel={};triggers={};pixels={}
        for ty in range(ty0,ty1+1):
            for tx in range(tx0,tx1+1):
                ti=ty*76+tx
                a=[128>>((tx+ty+r)&7) for r in range(8)]
                b=[0x40 if (ti+j)%3==0 else 0 for j in range(16)]
                put('SPIRAM',0xc00+ti*8,[255]*8);put('SPIRAM',0x4760+ti*8,a)
                put('SPIRAM',0x82c0+ti*16,b)
                for r in range(8):solid[ti*8+r]=255;steel[ti*8+r]=a[r]
                for j in range(16):triggers[ti*16+j]=b[j]
        for y in range(ty0*8,(ty1+1)*8):
            addr=y*304+tx0*4;n=(tx1-tx0+1)*4
            put('SPIRAM',65536+addr,[0x77]*n)
            pixels.update({addr+i:0x77 for i in range(n)})
        changed=0
        for y in range(64-radius,65+radius):
            for x in range(64-radius,65+radius):
                if (x-64)**2+(y-64)**2>radius**2:continue
                ti=(y//8)*76+x//8;key=ti*8+(y&7);bit=128>>(x&7)
                if steel[key]&bit:continue
                solid[key]&=~bit;changed+=1
                t=triggers[ti*16+(y&7)*2+((x&7)//4)]
                if not ((t>>(6-2*(x&3)))&3):
                    addr=y*304+x//2;shift=0 if x&1 else 4
                    pixels[addr]=(pixels[addr]&~(15<<shift))|(1<<shift)
        meta=api.memory('SRAM',sym['levelMeta']+21,1)[0]
        put('SRAM',sym['levelMeta']+21,[(meta&~64)|(mode<<6)])
        # State WALKER/dir RIGHT, bomber flag, one remaining fuse tick.
        y=64+(3 if mode else 4)
        put('SPIRAM',0xfda8+active*10,[64,0,y,0,0x11,4,0,0,1,0])
        api.command('STACK_PROBE CLEAR');leave_break()
        worker=next(n for n in sym if n.startswith('World_EraseCircle.part.')) if args.baseline else 'World_ApplyCircleTile'
        stop_at(worker);leave_break();api.frames(12)
        for ty in range(ty0,ty1+1):
            for tx in range(tx0,tx1+1):
                ti=ty*76+tx
                assert api.memory('SPIRAM',0xc00+ti*8,8)==bytes(solid[ti*8+j] for j in range(8)),('solid',mode,ti)
                assert api.memory('SPIRAM',0x4760+ti*8,8)==bytes(steel[ti*8+j] for j in range(8)),('steel',mode,ti)
                assert api.memory('SPIRAM',0x82c0+ti*16,16)==bytes(triggers[ti*16+j] for j in range(16)),('triggers',mode,ti)
        for y in range(ty0*8,(ty1+1)*8):
            addr=y*304+tx0*4;n=(tx1-tx0+1)*4
            assert api.memory('SPIRAM',65536+addr,n)==bytes(pixels[addr+i] for i in range(n)),('pixels',mode,y)
        assert api.memory('SPIRAM',0xfda8+active*10+4,1)[0]&15==0
        stack=api.command('STACK_PROBE');stack['offline_gap_bytes']=stack['minimum_sp']+1-(sym['__bss_end']&65535)
        assert stack['offline_gap_bytes']>=16,stack
        cases.append(dict(ploder_type=mode,radius=radius,changed_pixels=changed,stack=stack))
    report=dict(passed=True,cases=cases,real_spi=True,scanline_interrupts=True,
        steel_and_triggers_preserved=True,pixels_match=True,
        rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest())
    report_file.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
finally:
    if api:
        try:api.command('QUIT');api.close()
        except Exception:pass
    try:process.wait(timeout=3)
    except subprocess.TimeoutExpired:process.terminate();process.wait(timeout=3)
    log.close()
