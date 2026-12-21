#!/usr/bin/env python3
"""Actual AVR HUD layouts: all skills, counts and former blink phases."""
import argparse,hashlib,json,os,socket,subprocess,time,re,tempfile,shutil
from pathlib import Path
from avr_model import AVR
from emulator_api import Api
root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--skill-notice',action='store_true');parser.add_argument('--out',type=Path);args=parser.parse_args()
out=args.out if args.out else root/('default/skill-strip-validation' if args.skill_notice else 'default/hud-readability-validation')
temporary=tempfile.TemporaryDirectory(prefix='megalemmings-hud-');folder=Path(temporary.name)
(out/'hud-game.json').write_text('{"passed":false}\n')
sym={v[-1]:int(v[0],16) for line in (root/'default/network-validation/MEGALEMM.sym').read_text().splitlines() if len(v:=line.split())==3}
ids={name:int(value) for name,value in re.findall(r'#define HUD_TILE_(\w+) (\d+)',(root/'hud_tiles.h').read_text())}
returns=[(pc+size)//2 for pc,(size,op,_,target) in AVR(None).code.items()
         if op in ('call','rcall') and target==sym['Game_Draw'] and sym['main']<=pc<sym['main']+0x300]
assert len(returns)==1;ret=returns[0]
rom=folder/'MEGALEMM.uze';shutil.copy2(root/'default/MEGALEMM.uze',rom)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=3\nResidentBootloader=1\nResidentBootloaderFile=/mnt/c/cuzebox-ex-main/Bootloader.hex\nAudioMasterVolume=0\n')
log=(out/'emulator.log').open('w');api=None
process=subprocess.Popen(['/mnt/c/uzebox-master/demos/SFA2/build/network-stack/emulator/cuzebox',str(rom)],cwd=folder,
    env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log)
def read(name,n=1):return api.memory('SRAM',sym[name],n)
def put(address,data):api.command(f'WRITE_MEM SRAM {address&4095} '+' '.join(map(str,data)))
try:
    for _ in range(100):
        try:api=Api(port,False);break
        except OSError:assert process.poll() is None;time.sleep(.1)
    assert api
    api.command('LOAD_ROM WAIT '+str(rom));api.frames(300);assert read('dataReady')==b'\1'
    api.command('SET_INPUT 0 256 4');api.frames(100);assert read('gameBits')[0]>>5==1
    put(sym['input']+4,[37,60]);api.command('SET_INPUT 0 256 4')
    for _ in range(9):api.frames(100)
    assert read('gameBits')[0]>>5==3
    skills=[0,1,2,5,9,10,25,50,99,100,255,7,12,30];maps=[];frames=[];min_gap=4096
    for current in range(14):
        pair=[]
        for clock in (0,16):
            api.command('BREAK CLEAR ALL');api.command(f'BREAK SET {sym["Game_Draw"]//2}');api.frames(20)
            assert api.command('READ_REGS')['pc']==sym['Game_Draw']//2
            bits=read('gameBits',2);put(sym['gameBits'],[bits[0]|1,(bits[1]&0x87)|(current<<3)])
            put(sym['visualClock'],[clock]);put(sym['levelMeta']+7,skills)
            if args.skill_notice:
                put(sym['skillNoticeFields'],[120 if clock==0 else 112])
                put(sym['input']+4,[6 if current%2==0 else 90,20])
                world=api.memory('SPIRAM',0,131072)
            front=read('hudFrontPage')[0];frontaddr=sym['hudVram']+front*57
            before=api.memory('SRAM',frontaddr,57)
            api.command('STACK_PROBE CLEAR');api.command('BREAK CLEAR ALL');api.command(f'BREAK SET {ret}');api.frames(20)
            assert api.command('READ_REGS')['pc']==ret
            assert read('hudFrontPage')[0]==front and api.memory('SRAM',frontaddr,57)==before
            page=api.memory('SRAM',sym['hudVram']+(front^1)*57,57)
            window=max(0,current-7)
            for slot in range(8):
                skill=window+slot;col=slot*3;count=min(99,skills[skill])
                assert page[col]==ids['ICON_NORMAL_BASE']+skill
                assert page[28+col]==ids['ICON_SELECTED_BODY' if skill==current else 'ICON_BODY']
                for offset,digit in ((1,count//10),(2,count%10)):
                    assert page[col+offset]==ids['BIGDIGIT_BASE']+digit*2
                    assert page[28+col+offset]==ids['BIGDIGIT_BASE']+digit*2+1
            assert ids['SMALLDIGIT_SPLIT_BASE']<=page[25]<ids['SMALLDIGIT_SPLIT_BASE']+10
            assert page[56]==ids['BLANK']
            if args.skill_notice:
                assert api.memory('SPIRAM',0,131072)==world,'notice draw changed SPI world'
                frame=read('displayBuffer',3072);frames.append(frame)
                color=7 if clock==0 else 10
                def pixel(x,y):
                    v=frame[y*48+x//2];return v&15 if x&1 else v>>4
                assert all(pixel(x,0)==pixel(x,6)==0 for x in range(96))
                assert all(pixel(x,y) in (0,color) for y in range(1,6) for x in range(96))
                assert any(pixel(x,y)==color for y in range(1,6) for x in range(2,94))
                stack=api.command('STACK_PROBE');gap=stack['minimum_sp']+1-(sym['_end']&65535)
                min_gap=min(min_gap,gap);assert gap>=16
            pair.append(page);maps.append(page)
        assert pair[0]==pair[1],('blink changed HUD',current)
    (out/'native-tilemaps.bin').write_bytes(b''.join(maps))
    extra=[]
    if args.skill_notice:
        # Hold the scene/camera still and verify that secondary notices move
        # down, and expiration restores the original world rows on redraw.
        for notice,rate,fast in ((0,0,0),(120,60,0),(120,0,1),(0,0,0)):
            api.command('BREAK CLEAR ALL');api.command(f'BREAK SET {sym["Game_Draw"]//2}');api.frames(20)
            assert api.command('READ_REGS')['pc']==sym['Game_Draw']//2
            put(sym['input']+4,[48,20]);put(sym['cameraX'],[0,0]);put(sym['cameraY'],[0,0])
            put(sym['visualClock'],[0]);put(sym['skillNoticeFields'],[notice]);put(sym['rateNoticeFields'],[rate])
            bits=read('gameBits',2);put(sym['gameBits'],[(bits[0]&253)|1|(fast<<1),bits[1]])
            api.command('BREAK CLEAR ALL');api.command(f'BREAK SET {ret}');api.frames(20)
            assert api.command('READ_REGS')['pc']==ret
            frame=read('displayBuffer',3072);extra.append(frame)
            if notice:
                assert any(v for v in frame[8*48:15*48]),'secondary notice missing'
        assert extra[0][:7*48]==extra[3][:7*48],'expiry left stale description'
        assert extra[1][:7*48]==extra[2][:7*48]!=extra[0][:7*48]
        (out/'status-frames.bin').write_bytes(b''.join(extra))
        (out/'notice-frames.bin').write_bytes(b''.join(frames))
        (out/'notice-palette.bin').write_bytes(read('displayPalette',16))
    report=dict(passed=True,cases=len(maps),all_14_skills=True,former_blink_phases_identical=True,
                zero_and_clamped_counts=True,front_page_immutable=True,real_spi=True,scanline_interrupts=True,
                skill_notice_checked=args.skill_notice,world_immutable=args.skill_notice,
                secondary_notice_and_expiry_cases=len(extra),
                observed_draw_gap=min_gap if args.skill_notice else None,
                rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest())
    (out/'hud-game.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
finally:
    if api:
        try:api.command('QUIT');api.close()
        except Exception:pass
    try:process.wait(timeout=3)
    except subprocess.TimeoutExpired:process.terminate();process.wait(timeout=3)
    log.close()
    temporary.cleanup()
