#!/usr/bin/env python3
"""Probe actual AVR trigger calls with real SPI and scanline interrupts.

At a normal game call boundary, supply controlled arguments/descriptor/SPI
bytes, step to the caller, and verify result, cache state and saved registers.
Only disposable emulator RAM changes. No executable code is patched.
"""
import hashlib,json,os,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api

root=Path(__file__).resolve().parents[1];out=root/'default/assembly-trigger-validation'
folder=out/'emulator';folder.mkdir(exist_ok=True)
(out/'trigger-game.json').write_text('{"passed":false}\n')
sym={v[-1]:int(v[0],16) for line in (root/'default/network-validation/MEGALEMM.sym').read_text().splitlines() if len(v:=line.split())==3}
rom=folder/'MEGALEMM.uze';shutil.copy2(root/'default/MEGALEMM.uze',rom)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=3\nResidentBootloader=1\nResidentBootloaderFile=/mnt/c/cuzebox-ex-main/Bootloader.hex\nAudioMasterVolume=0\n')
log=(folder/'emulator.log').open('w');api=None
process=subprocess.Popen(['/mnt/c/uzebox-master/demos/SFA2/build/network-stack/emulator/cuzebox',str(rom)],
    cwd=folder,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log)
def read(name,n=1):return api.memory('SRAM',sym[name],n)
def put(region,address,data):
    if region=='SRAM':address&=4095
    api.command(f'WRITE_MEM {region} {address} '+' '.join(map(str,data)))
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
    for _ in range(9):api.frames(100)
    assert read('gameBits')[0]>>5==3
    desc=read('loadChunk',8);width=int.from_bytes(desc[:2],'little');height=int.from_bytes(desc[2:4],'little')
    cases=[]
    specs=[(9,9,0,False,255),(10,10,0,True,0xe4),(11,11,1,False,255),
           (12,12,1,True,0x1b),(13,13,2,True,0),
           (width-1,height-1,0,True,0x93),(width,0,0,True,255),(65535,0,0,True,255)]
    for x,y,mode,occupied,raw in specs:
        pc=sym['World_TriggerAt']//2;api.command(f'BREAK SET {pc}');api.frames(20)
        assert api.command('READ_REGS')['pc']==pc
        ti=(y//8)*76+x//8;group=(ti//8)&255;want_low=((y&7)<<5)|((x&7)<<2)
        want_high=0x20|((ti&7)<<2);flags=desc[4]&0xc3
        v=(1<<(ti&7)) if occupied else 0
        old=bytearray([*desc[:4],flags,group,v,0x55])
        if mode==0:old[5]=(group+1)&255;old[6]=255;old[4]|=0x3c
        elif mode==2:old[4]|=want_high;old[7]=want_low|3
        expected=old.copy();result=0
        if x<width and y<height:
            if old[5]!=group:expected[5]=group;expected[6]=v;expected[4]&=0xc3;expected[7]=0
            if v:
                if mode==2:result=3
                else:
                    result=(raw>>(6-2*(x&3)))&3
                    expected[4]=(expected[4]&0xc3)|want_high;expected[7]=want_low|result
        put('SRAM',sym['loadChunk'],old)
        put('SPIRAM',65536+0xf7e8+group,[v])
        put('SPIRAM',(0x82c0+ti*16+(y&7)*2+((x&7)//4))&65535,[raw])
        for r,value in ((24,x&255),(25,x>>8),(22,y&255),(23,y>>8)):
            api.command(f'WRITE_REG R{r} {value}')
        before=api.command('READ_REGS')['regs'];api.command('STACK_PROBE CLEAR')
        api.command('BREAK CLEAR ALL');api.command('STEP_OUT');api.wait()
        after=api.command('READ_REGS')['regs']
        assert after[24]==result,(x,y,mode,after[24],result)
        assert all(after[r]==before[r] for r in [1,*range(2,18),28,29])
        assert read('loadChunk',8)==expected,(x,y,mode,list(read('loadChunk',8)),list(expected))
        cases.append(dict(x=x,y=y,mode=mode,occupied=occupied,result=result,stack=api.command('STACK_PROBE')))
    report=dict(passed=True,cases=cases,real_spi=True,scanline_interrupts=True,
        return_values_and_cache_equal=True,callee_saved_registers_preserved=True,
        rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest())
    (out/'trigger-game.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
finally:
    if api:
        try:api.command('QUIT');api.close()
        except Exception:pass
    try:process.wait(timeout=3)
    except subprocess.TimeoutExpired:process.terminate();process.wait(timeout=3)
    log.close()
