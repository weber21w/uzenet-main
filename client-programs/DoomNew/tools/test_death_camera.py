"""Exercise death-camera lifetime and fixed scanout in the built AVR game."""
import argparse,json,os,shutil,socket,subprocess,time
from pathlib import Path
from PIL import Image
from avr_test_support import symbols
from doom_emulator_api import Api

R=Path(__file__).resolve().parents[1]

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--emulator',type=Path,required=True)
    ap.add_argument('--bundle',type=Path,default=R/'default/MEGADOOM.UZE')
    ap.add_argument('--symbols-root',type=Path,default=R)
    a=ap.parse_args();d=R/'flash_test/death_camera';d.mkdir(parents=True,exist_ok=True)
    sym=symbols(a.symbols_root/'adpcm_e1m1/DoomWireframe_E1M1.elf')
    launcher=symbols(a.symbols_root/'adpcm_launcher/DoomLauncher.elf')
    rom=d/'MEGADOOM.UZE';shutil.copyfile(a.bundle,rom)
    (d/'result.json').unlink(missing_ok=True)
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\nResidentBootloader=1\n')
    api=None
    with (d/'emulator.log').open('w') as log:
        process=subprocess.Popen([str(a.emulator.resolve()),str(rom)],cwd=d,
            env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log)
        try:
            for _ in range(100):
                try:api=Api(port,False);break
                except OSError:assert process.poll() is None;time.sleep(.1)
            assert api
            api.sock.settimeout(60);api.command('LOAD_ROM WAIT '+str(rom))
            api.frames(1200);api.sock.settimeout(15)
            address=int.from_bytes(api.memory('SRAM',launcher['front_buffer'],2),'little')
            pixels=api.memory('SRAM',address,1024)
            picture=Image.new('L',(128,64))
            picture.putdata([255 if pixels[(y//8)*128+x]&(1<<(y%8)) else 0 for y in range(64) for x in range(128)])
            picture.resize((768,384),Image.Resampling.NEAREST).save(d/'launcher.png')
            def press(button):
                api.command(f'SET_INPUT 0 {button} 4');api.frames(4)
                api.command('SET_INPUT 0 0 4');api.frames(4)
            press(64);press(64) # Cold-start MODE: Uzenet -> cable -> bots.
            entry=sym['doom_apply_player_input']//2
            api.command(f'BREAK SET {entry}');press(8);api.frames(2400)
            assert api.command('READ_REGS')['pc']==entry,'Did not reach player input'
            assert api.memory('SRAM',sym['vm23_scanline'],1)==b'\1'
            def write(address,data):api.command(f'WRITE_MEM SRAM {address} '+' '.join(map(str,data)))
            def player(slot):return bytearray(api.memory('SRAM',sym['players']+slot*32,32))
            def put(slot,p):write(sym['players']+slot*32,p)
            def invoke(slot,aux=0,buttons=0):
                if api.command('READ_REGS')['pc']!=entry:
                    api.command(f'BREAK SET {entry}');api.frames(40)
                assert api.command('READ_REGS')['pc']==entry
                api.command('BREAK CLEAR ALL')
                for reg,value in ((24,slot),(22,buttons),(20,aux),(18,0)):
                    api.command(f'WRITE_REG R{reg} {value}')
                write(sym['prev_aux']+slot,[0])
                api.command('STEP_OUT');api.wait()
                return player(slot)
            victim=player(0);killer=player(1)
            victim[12:14]=b'\0\0';victim[14]=0;victim[26]=1;victim[27]=1;victim[30]=1
            killer[:4]=victim[:4]
            killer[4:8]=(int.from_bytes(victim[4:8],'little',signed=True)+8192).to_bytes(4,'little',signed=True)
            killer[14]=100;killer[26]=0;killer[30]=1
            put(0,victim);put(1,killer)
            tracked=invoke(0);assert tracked[12:14]!=victim[12:14],'Living killer was not tracked'
            angle=tracked[12:14]
            killer=player(1);killer[14]=0;killer[26]=1;put(1,killer)
            stopped=invoke(0);assert stopped[12:14]==angle,'Camera followed dead killer'
            other=player(2);other[27]=1;put(2,other)
            unrelated=player(3);unrelated[27]=2;put(3,unrelated)
            # A posthumous projectile may assign this dead killer just before respawn.
            revived=invoke(1,8);assert revived[14]==100 and revived[26]==0
            assert player(0)[27]==255 and player(2)[27]==255
            assert player(3)[27]==2,'Unrelated camera detached'
            revived[:8]=killer[:8];put(1,revived)
            detached=invoke(0);assert detached[12:14]==angle and detached[27]==255
            # A later death may establish a new target in the same player slot.
            detached[27]=1;put(0,detached)
            assert invoke(0)[12:14]!=angle,'New death could not track a new life'
            invoke(0,8)
            write(sym['turn_hold'],[0])
            turns=[]
            for expected in (2,2,4,4,8,8,16,16):
                alive=player(0);alive[12:14]=b'\0\0';alive[29]=255;put(0,alive)
                value=int.from_bytes(invoke(0,buttons=4)[12:14],'little')
                turns.append(value);assert value==expected,('pad turning',turns)
            invoke(0)
            alive=player(0);alive[12:14]=b'\0\0';put(0,alive)
            assert int.from_bytes(invoke(0,buttons=8)[12:14],'little')==1022
            report=dict(passed=True,tracks_living=True,stops_when_dead=True,
                stays_detached_after_respawn=True,all_observers_detach=True,
                unrelated_camera_preserved=True,new_life_can_be_tracked=True,fast_scanline=True,
                pad_turn_steps=turns,pad_turn_release_resets=True)
            (d/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
        finally:
            if api:
                try:api.command('QUIT');api.close()
                except Exception:pass
            try:process.wait(timeout=3)
            except subprocess.TimeoutExpired:process.terminate();process.wait(timeout=3)

if __name__=='__main__':main()
