"""Exercise the actual AVR SD loader, 128K SPI image, scanout, and controls."""
import emulator_host
from pathlib import Path
import json
import socket
import subprocess
import time
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'default'
CAPTURES=ROOT/'build/screenshots'
CAPTURES.mkdir(parents=True,exist_ok=True)

class Api:
    def __init__(self,port,skip_frontend=True,resident_bootloader=None,raw_controller_input=False,rom_name='GAUNT128.UZE'):
        self.sock=socket.create_connection(('127.0.0.1',port),timeout=3)
        self.sock.settimeout(15);self.stream=self.sock.makefile('rb')
        self.hello=json.loads(self.stream.readline())
        # Fixtures use the stable logical game/TAS button masks. Translate
        # at the physical serial boundary for the eight-bit normal kernel.
        # Controller electrical tests opt out and inject raw port bits.
        self.raw_controller_input=raw_controller_input
        self.pad8=any(line.split()[-1:] == ['gauntlet_pad8'] for line in (OUT/'Gauntlet.sym').read_text().splitlines())
        # Existing gameplay fixtures deliberately bypass menus in the debugger.
        # Frontend/startup tests pass False and navigate with controller input.
        self.frontend_skip=None
        self.boot_pc=None
        if skip_frontend:
            for line in (OUT/'Gauntlet.sym').read_text().splitlines():
                fields=line.split()
                if len(fields)==3 and fields[2]=='gauntlet_frontend_skip':
                    self.frontend_skip=int(fields[0],16)&4095
                if len(fields)==3 and fields[2]=='gauntlet_boot_ready':
                    self.boot_pc=int(fields[0],16)//2
            if self.frontend_skip is not None:self.command(f'WRITE_MEM SRAM {self.frontend_skip} 1')
        # BL5 builds call the resident FAT API. Tests retain their original
        # per-directory configs and always reuse default/cuzebox.exe; seed
        # its built-in boot section and reload before running application code.
        requires_bl5=any(line.split()[-1:] == ['BootFsAvailable'] for line in (OUT/'Gauntlet.sym').read_text().splitlines())
        if requires_bl5:
            enabled=resident_bootloader is not False
            self.command(f'EMU_SET resident_bootloader {int(enabled)}')
            self.command('LOAD_ROM WAIT '+(OUT/rom_name).as_posix())
    def controller_command(self,command):
        if self.pad8 and not self.raw_controller_input:
            parts=command.split()
            if parts and parts[0] in ('SET_INPUT','QUEUE_INPUT'):
                for i in range(2,len(parts),2):
                    logical=int(parts[i],0)
                    parts[i]=str((logical&252)|(1 if logical&256 else 0)|(2 if logical&(1|512) else 0))
                return ' '.join(parts)
        return command
    def command(self,command):
        command=self.controller_command(command)
        if command.startswith('WRITE_MEM SRAM '):
            parts=command.split();address=int(parts[2])&4095;data=parts[3:]
            if address+len(data)>4096:
                n=4096-address
                self.command(f'WRITE_MEM SRAM {address} '+' '.join(data[:n]))
                return self.command('WRITE_MEM SRAM 0 '+' '.join(data[n:]))
        self.sock.sendall((command+'\n').encode())
        result=json.loads(self.stream.readline())
        if not result.get('ok'):raise RuntimeError((command,result))
        if command.startswith('LOAD_ROM ') and self.frontend_skip is not None:
            if self.boot_pc is not None:
                self.command(f'RUN_TO {self.boot_pc}');self.wait()
            self.command(f'WRITE_MEM SRAM {self.frontend_skip} 1')
        return result
    def commands(self,commands):
        """Pipeline bounded read batches; CUzeBox queues replies in 64 KiB."""
        commands=[self.controller_command(command) for command in commands]
        self.sock.sendall(('\n'.join(commands)+'\n').encode())
        results=[json.loads(self.stream.readline()) for _ in commands]
        for command,result in zip(commands,results):
            if not result.get('ok'):raise RuntimeError((command,result))
        return results
    def wait(self):
        end=time.monotonic()+45
        while time.monotonic()<end:
            state=self.command('GET_STATE')
            if state['paused']:return
            # Gameplay replays hit several short breakpoints per update.
            # Poll more often; completion still depends on the paused state.
            time.sleep(.002)
        raise TimeoutError('Emulator did not pause')
    def frames(self,n):
        self.command(f'RUN_FRAMES {n}');self.wait()
    def memory(self,region,address,size):
        if region=='SRAM':
            address &= 4095
            if address+size>4096:
                n=4096-address
                return self.memory(region,address,n)+self.memory(region,0,size-n)
        result=bytearray()
        while len(result)<size:
            chunks=range(len(result),min(size,len(result)+8*256),256)
            for response in self.commands([f'READ_MEM {region} {address+p} {min(256,size-p)}' for p in chunks]):
                if not response['values']:raise RuntimeError('Empty memory response')
                result.extend(response['values'])
        return bytes(result)
    def screenshot(self,path):
        info=self.command('SCREENSHOT_CAPTURE');data=bytearray()
        while len(data)<info['size']:
            chunks=range(len(data),min(info['size'],len(data)+3*4096),4096)
            for response in self.commands([f'SCREENSHOT_READ {p} 4096' for p in chunks]):
                data.extend(response['values'])
        path.write_bytes(data);self.command('SCREENSHOT_CLEAR')
    def close(self):
        self.stream.close();self.sock.close()

def main():
    with socket.socket() as probe:
        probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
    config=OUT/'config.cfg';old=config.read_bytes() if config.exists() else None
    config.write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    log=(OUT/'emulator.log').open('w')
    proc=None;api=None;report={'passed':False}
    try:
        proc=emulator_host.launch(OUT/'GAUNT128.UZE',OUT,log)
        end=time.monotonic()+30
        while time.monotonic()<end:
            try:api=Api(port);break
            except OSError:
                if proc.poll() is not None:raise RuntimeError(f'CUzeBox exited: {proc.returncode}')
                time.sleep(.2)
        if api is None:raise RuntimeError('CUzeBox API unavailable')
        info=api.command('GET_ROM_INFO')
        assert Path(info['path']).resolve()==(OUT/'GAUNT128.UZE').resolve(),'API belongs to a different ROM'
        symbols={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
        def read(name,n=1):return int.from_bytes(api.memory('SRAM',symbols[name]&4095,n),'little')
        def write(name,value,n=1):
            data=value.to_bytes(n,'little')
            api.command(f'WRITE_MEM SRAM {symbols[name]&4095} '+' '.join(map(str,data)))
        def settle():
            api.command(f'RUN_TO {symbols["gauntlet_frame_ready"]//2}');api.wait()
        def step(mask=0,n=1):
            api.command(f'SET_INPUT 0 {mask} {n+2}');api.frames(n);settle()
        api.command('LOAD_ROM WAIT '+(OUT/'GAUNT128.UZE').as_posix())
        api.command(f'RUN_TO {symbols["gauntlet_level_loaded"]//2}');api.wait()
        write('monster_paused',2)
        write('player_enabled',0)
        for _ in range(30):
            api.frames(30)
            if read('gauntlet_ready'):break
            assert not read('s240_error'),('loader error',read('s240_error'))
        assert read('gauntlet_ready') and read('gauntlet_spi_banks')==2
        settle()
        pack=bytearray((OUT/'LEVEL1.DAT').read_bytes())
        pack[106836:106852]=pack[99136+0x5b0:99136+0x5c0]
        voice=(OUT/'SPEECH.DAT').read_bytes();pack[99136:99136+len(voice)]=voice
        gui=(OUT/'GUI.DAT').read_bytes();pack[106852:106852+513]=gui[:513]
        assert api.memory('SPIRAM',130690,160)==gui[513:]
        assert api.memory('SPIRAM',0,len(pack))==pack,'SPI RAM does not match SD pack'
        expected=(OUT/'expected.dac').read_bytes();views=[]
        for x0,y0 in [(0,0),(1,1),(2,2),(3,3),(4,4),(5,5),(6,6),(7,7),(8,8),(255,239),(256,240),(272,288)]:
            write('s240_x',x0,2);write('s240_y',y0,2);step(n=3)
            assert not read('s240_error') and not read('s240_busy')
            path=CAPTURES/f'view-{x0}-{y0}.bmp';api.screenshot(path)
            raw=Image.open(path).convert('RGB');im=Image.new('RGB',(240,192));bad=0
            for y in range(192):
                for x in range(240):
                    pixel=raw.getpixel((8+int(((x+.5)*6-2)*624/1440),37+y))
                    c=expected[(y+y0)*512+x+x0]
                    want=((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85)
                    bad+=pixel!=want;im.putpixel((x,y),pixel)
            im.save(path.with_suffix('.png'))
            assert bad==0,(x0,y0,bad)
            views.append([x0,y0]);print('verified view',x0,y0,flush=True)
        # Real controller boundary clamps, and a reset back to the origin.
        step(128|32,4);assert (read('s240_x',2),read('s240_y',2))==(272,288)
        step(8,3);assert (read('s240_x',2),read('s240_y',2))==(0,0)
        step(64|16,4);assert (read('s240_x',2),read('s240_y',2))==(0,0)
        before=read('gauntlet_vram_updates',2)
        step(128,2);assert read('s240_x',2)>0
        assert read('gauntlet_vram_updates',2)==before,'Fine scroll rebuilt descriptors'
        write('monster_work_limit',0);write('monster_paused',0)
        step(0,30)
        phases=[]
        for _ in range(4):step(0,20);phases.append(read('ApuTriPhaseLo',2))
        assert len(set(phases))>1,'Pulse oscillator is not advancing'
        assert read('game_music_frames',2)>90
        write('monster_paused',2);step(0)
        assert not any(read(n) for n in ('ApuPulse1Amp','ApuPulse2Amp','ApuTriAmp','ApuNoiseAmp'))
        report.update(passed=True,spi_bytes_verified=len(pack),spi_capacity=131072,
                      views=views,pixels_verified=len(views)*240*192,
                      control_boundaries=True,apu_pulse_test=True,
                      missed_frames=read('s240_missed'))
    except Exception as exc:
        report['error']=repr(exc)
        raise
    finally:
        (OUT/'emulator-checks.json').write_text(json.dumps(report,indent=2)+'\n')
        if api:api.close()
        if proc is not None:
            if proc.poll() is None:proc.terminate()
            proc.wait()
        log.close()
        if old is None:config.unlink(missing_ok=True)
        else:config.write_bytes(old)
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
