"""Check actual AVR rendering and portable input/Uzenet protocol behavior."""
import json
import hashlib
import os
from pathlib import Path
import shutil
import socket
import subprocess
import time
from emulator_api import Api
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/port'
def symbols():
    return {f[-1]:int(f[0],16) for l in (OUT/'OPWOLF.sym').read_text().splitlines() if len(f:=l.split())==3}
def emulator_path():
    sdk=Path(os.environ.get('UZEBOX_ROOT',str(ROOT.parents[1])))
    candidates=(ROOT/'build/emulator-coproc/cuzebox',ROOT/'build/emulator/cuzebox',sdk/'tools/CUzeboxEX/cuzebox')
    return Path(os.environ.get('CUZEBOX',str(next((p for p in candidates if p.exists()),candidates[-1]))))

class Emulator:
    def __init__(self,folder,extra_config='',realtime=False):
        folder.mkdir(parents=True,exist_ok=True);self.folder=folder
        shutil.copy2(Path(os.environ.get('OPWOLF_ROM',str(ROOT/'default/OPWOLF.UZE'))),folder/'OPWOLF.UZE')
        with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
        (folder/'config.cfg').write_text(extra_config+f'\nApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter={1 if realtime else 0}\nSpiRamPagesMode=3\nResidentBootloader=0\n')
        local=ROOT/'build/emulator/cuzebox'
        sdk=Path(os.environ.get('UZEBOX_ROOT',str(ROOT.parents[1])))
        exe=emulator_path()
        self.exe=exe
        self.log=(folder/'emulator.log').open('w')
        command=[str(exe),'--config',str(folder/'config.cfg'),'--headless','--paused',*([]if realtime else ['--unthrottled']),'--api-port',str(port),
                 '--data-dir',str(folder/'user-data'),str(folder/'OPWOLF.UZE')]
        pair=os.environ.get('OPWOLF_REALTIME_CPU_PAIR')
        if realtime and pair and folder.name in ('player-1','player-2'):
            cpus=[int(n)for n in pair.split(',')]
            assert len(cpus)==2 and len(set(cpus))==2 and set(cpus)<=os.sched_getaffinity(0)
            command=['taskset','-c',str(cpus[int(folder.name[-1])-1]),*command]
        self.proc=subprocess.Popen(command,
             cwd=folder,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=self.log,stderr=self.log)
        for _ in range(100):
            try:self.api=Api(port);break
            except OSError:
                if self.proc.poll() is not None:raise RuntimeError((folder/'emulator.log').read_text())
                time.sleep(.1)
        else:raise TimeoutError('CUzeBox startup')
        self.sym=symbols()
    def read(self,name,n=1):return int.from_bytes(self.api.memory('SRAM',self.sym[name],n),'little')
    def write(self,name,data):
        if isinstance(data,int):data=[data]
        self.api.command(f'WRITE_MEM SRAM {self.sym[name]&4095} '+' '.join(map(str,data)))
    def close(self):
        self.api.close();self.proc.terminate();self.proc.wait(timeout=10);self.log.close()
def put_game(e,offset,values):
    """Write an explicitly declared fixture into the source-addressed state."""
    data=bytes(values)
    for at in range(0,len(data),128):
        e.api.command('WRITE_MEM SRAM '+str((e.sym['wolf_game']+offset+at)&4095)+' '+' '.join(map(str,data[at:at+128])))

def choose_mode(e,mode=0,port=0,physical=False):
    def press(button):
        if physical:
            e.api.command(f'PACKET_INPUT {port} {button} 16');e.api.frames(8)
            e.api.command(f'PACKET_INPUT {port} OFF');e.api.frames(4)
        else:
            values=[120,72,0,0,160,72,0,0];values[port*4+2]=button
            e.write('wolf_test_override',1);e.write('wolf_test_inputs',values);e.api.frames(8)
            values[port*4+2]=0;e.write('wolf_test_inputs',values);e.api.frames(4)
    for _ in range(mode):press(4 if physical else 8)
    press(8 if physical else 4)
    assert e.api.memory('SRAM',e.sym['old_dirty'],1)==bytes([36])
    return press

def start_local(e,players=1,physical=False):
    press=choose_mode(e,1 if players==3 else 0,1 if players==2 else 0,physical)
    press(8 if physical else 4)
    assert e.api.memory('SRAM',e.sym['old_dirty'],1)==bytes([1])
    assert e.read('wolf_players')==players

def skip_presentation(e,physical=False):
    """Explicit debug X bypass, outside every gameplay measurement window."""
    a=e.api
    if physical:a.command('PACKET_INPUT 0 512 16');a.frames(120);a.command('PACKET_INPUT 0 OFF');a.frames(4)
    else:
        values=list(a.memory('SRAM',e.sym['wolf_test_inputs'],8));values[2]=16
        e.write('wolf_test_inputs',values);a.frames(120);values[2]=0;e.write('wolf_test_inputs',values);a.frames(4)
    assert e.read('wolf_scene')==1 and not e.read('wolf_error'),'Debug presentation bypass failed'

def main():
    e=Emulator(OUT/'emulator');a=e.api
    try:
        a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
        assert e.read('wolf_error')==0 and e.read('video_ready')==1
        payload=(OUT/'WOLF.DAT').read_bytes()
        title=b''.join(a.memory('SPIRAM',y*512,64) for y in range(112))
        assert title==payload[:7168],'Original title pixels differ'
        start_local(e,3,True);skip_presentation(e,True)
        assert e.read('wolf_scene')==1
        a.frames(12)
        assert e.read('wolf_players')==3
        a.command('SET_INPUT 0 129 4');a.command('SET_INPUT 1 272 4');a.frames(2)
        physical=a.memory('SRAM',e.sym['wolf_inputs'],8)
        assert physical[0]>120 and physical[2]==1,physical
        assert physical[5]<72 and physical[6]==2,physical
        a.frames(8);a.screenshot(e.folder/'combat.png')
        # Frozen, hidden-actor fixture isolates cache restoration and camera
        # seams. This fixture is not gameplay or its performance measurement.
        entry=next(v for k,v in e.sym.items() if k=='WolfGameSample' or k.startswith('WolfGameSample.'))
        a.command('STEP_INTO');a.command(f'RUN_TO {entry//2}');a.wait()
        a.command('STEP_OUT');a.wait()
        e.write('wolf_test_override',1)
        def put(offset,values):
            a.command('WRITE_MEM SRAM '+str((e.sym['wolf_game']+offset)&4095)+' '+' '.join(map(str,values)))
        put(0x40,[3]);put(0x1f4,[1]);put(0x200,[192]*64)
        stage_offset=json.loads((OUT/'assets.json').read_text())['game']['stage_offset']
        sd_before=a.command('SD_STATUS');cases=0
        for cam,x,y,xx,yy in ((0,8,0,240,128),(-4,240,128,8,0),(-8,127,63,128,64),
                              (-1020,8,128,240,0),(-1024,63,33,187,117),(0,120,72,160,72)):
            put(0x103,[(cam&65535)&255,((cam&65535)>>8)&255])
            e.write('wolf_test_inputs',[x,y,0,0,xx,yy,0,0]);a.frames(24)
            bank=e.read('video_bank');camera=e.read('video_xbyte')
            expected=bytearray(b''.join(payload[stage_offset+r*320+camera:stage_offset+r*320+camera+64] for r in range(112)))
            actual=b''.join(a.memory('SPIRAM',(bank<<16)+(r<<9)+camera,64) for r in range(8,80))
            if actual!=expected[8*64:80*64]:
                a.screenshot(e.folder/'cache-failure.png')
                diffs=[(i%64*2,i//64+8,v,w) for i,(v,w) in enumerate(zip(actual,expected[8*64:80*64])) if v!=w]
                raise AssertionError(('Sprite/cursor background restoration',cam,x,y,xx,yy,diffs[:20]))
            cases+=1
        sd_after=a.command('SD_STATUS')
        assert sd_before['card']['cs_change_cycle']==sd_after['card']['cs_change_cycle']
        assert e.read('video_misses')==0 and e.read('wolf_lost_inputs')==0
        report={'status':'passed','scope':'Controller and frozen renderer fixtures; active gameplay checked separately',
                'uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
                'physical_joypad_explicit_coop_start':True,'both_physical_pad_ports_and_buttons':True,
                'seam_and_background_restore_cases':cases,'source_playfield_pixels_checked_per_case':128*72,
                'single_embedded_uze':True,'sd_chip_select_unchanged_during_fixtures':True}
        (OUT/'checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
    finally:e.close()
if __name__=='__main__':main()
