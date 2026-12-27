"""Isolated CUzeBox process and localhost API for port integration checks."""
import json
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile
import time


def symbol(elf, name):
    listing = subprocess.check_output(['avr-nm', str(elf)], text=True)
    for line in listing.splitlines():
        fields = line.split()
        if len(fields)==3 and fields[2].split('.lto_priv.')[0]==name:
            return int(fields[0],16)-0x800000
    raise ValueError('missing symbol '+name)


class ReleasePrograms:
    """Identify actual loaded executables, including erased bootloader windows."""
    def __init__(self, root):
        self.images = {'menu': (root/'default/OREGON85.UZE').read_bytes()[512:61952],
                       'journey': (root/'default/journey-stage/stage.uze').read_bytes()[512:],
                       'raft': (root/'default/raft-stage/stage.uze').read_bytes()[512:]}
        self.elf = {'menu': root/'default/bin/OregonTrail85.elf',
                    'journey': root/'default/journey-stage/stage.elf',
                    'raft': root/'default/raft-stage/stage.elf'}
        self.signature = next(i for i in range(0,min(map(len,self.images.values()))-63,64)
                              if len({v[i:i+64] for v in self.images.values()})==3)
        self.party = {k: symbol(v,'oregon_party') for k,v in self.elf.items()}

    def active(self, emu, name, consumed=False):
        i = self.signature
        return (emu.flash_matches(i,self.images[name][i:i+64]) and
                (not consumed or emu.read('EEPROM',0x700,1)==b'\0'))

    def party_address(self, emu):
        for name in self.images:
            if self.active(emu,name): return self.party[name]
        raise AssertionError('no application active during ROM swap')


class Emulator:
    def __init__(self, executable, rom, config_text=""):
        self.executable=Path(executable).resolve(); self.rom=Path(rom).resolve()
        self.config_text=config_text

    def __enter__(self):
        self.temp=tempfile.TemporaryDirectory(prefix='oregon-game-emulator-')
        self.work=Path(self.temp.name); sd=self.work/'sd'; sd.mkdir()
        shutil.copyfile(self.rom,sd/'OREGON85.UZE')
        config=self.work/'config.cfg'
        config.write_text('ResidentBootloader=1\nResidentBootloaderVersion=5\nSpiRamPagesMode=0\n'
                          'AreaWeightedMode=0\nRenderPath=3\nFastFlash=1\nCheckForUpdates=0\nLogVerbosity=1\n'+self.config_text)
        with socket.socket() as probe:
            probe.bind(('127.0.0.1',0)); port=probe.getsockname()[1]
        self.log=(self.work/'run.log').open('w')
        self.process=subprocess.Popen([str(self.executable),'--headless','--paused','--unthrottled',
            '--config',str(config),'--data-dir',str(self.work/'runtime'),'--api-port',str(port),
            str(sd/'OREGON85.UZE')],cwd=self.work,stdout=self.log,stderr=self.log)
        self.connection=None
        deadline=time.monotonic()+15
        try:
            while self.connection is None:
                try: self.connection=socket.create_connection(('127.0.0.1',port),timeout=1)
                except OSError:
                    if self.process.poll() is not None or time.monotonic()>=deadline:
                        raise RuntimeError('emulator startup failed: '+(self.work/'run.log').read_text())
                    time.sleep(.01)
            self.connection.settimeout(10); self.stream=self.connection.makefile('rwb')
            json.loads(self.stream.readline())
            return self
        except BaseException:
            self.__exit__(None,None,None); raise

    def command(self,text):
        self.stream.write((text+'\n').encode()); self.stream.flush()
        response=json.loads(self.stream.readline())
        assert response.get('ok'),(text,response)
        return response

    def read(self,region,address,count):
        result=bytearray()
        for offset in range(0,count,128):
            result+=bytes(self.command(f'READ_MEM {region} {address+offset} {min(128,count-offset)}')['values'])
        return bytes(result)

    def flash_matches(self,address,expected):
        # CUzeBox reports FLASH size zero while the bootloader has erased the
        # reset-vector page. That is neither the child nor a restored parent.
        # See mainui_debug_get_mem_region_size's first-16-byte availability gate.
        if self.command('MEM_SIZE FLASH')['size']<address+len(expected): return False
        return self.read('FLASH',address,len(expected))==expected

    def write(self,region,address,data):
        for offset in range(0,len(data),128):
            self.command(f'WRITE_MEM {region} {address+offset} '+' '.join(map(str,data[offset:offset+128])))

    def run(self,frames):
        self.command(f'RUN_FRAMES {frames}'); deadline=time.monotonic()+45
        while time.monotonic()<deadline:
            state=self.command('GET_STATE')
            if getattr(self,'flash_guard_addresses',None) and state['paused']:
                stop=self.command('RUN_STATUS')
                assert not stop['break_hit'],('unexpected flash request/SPM execution',stop)
            if state['paused'] and not state.get('run_frames_remaining',0): return
            time.sleep(.01)
        raise RuntimeError('frame run timed out')

    def wait(self,predicate,frames=1600,step=10):
        for _ in range(0,frames,step):
            if predicate(): return
            self.run(step)
        raise AssertionError('condition timed out: '+str(self.command('READ_REGS')))

    def press(self,mask,frames=2):
        self.command(f'SET_INPUT 0 {mask} {frames}'); self.run(frames)
        self.command('CLEAR_INPUT 0'); self.run(2)

    def screenshot(self,path,display=False):
        # Raw cycle captures remain the default for logical/pixel diagnostics.
        # Display captures include the actual staged renderer and ROM sampling
        # hint instead of bypassing the presentation path.
        previous=None
        if display:
            previous=self.command('SCREENSHOT_SETTINGS STATUS')['bypass_filters']
            self.command('SCREENSHOT_SETTINGS SET BYPASS_FILTERS 0')
        try:
            self.run(2)  # show() may have enabled the raster mid-field
            metadata=self.command('SCREENSHOT_CAPTURE PNG'); image=bytearray()
            for offset in range(0,metadata['size'],4096):
                image+=bytes(self.command(f'SCREENSHOT_READ {offset} {min(4096,metadata["size"]-offset)}')['values'])
            Path(path).write_bytes(image)
        finally:
            if previous is not None:self.command('SCREENSHOT_SETTINGS SET BYPASS_FILTERS '+str(int(previous)))

    def __exit__(self,*exc):
        if self.connection:
            try: self.command('QUIT'); self.process.wait(timeout=10)
            except (OSError,ValueError,AssertionError,subprocess.TimeoutExpired): pass
            self.connection.close()
        if self.process.poll() is None: self.process.terminate(); self.process.wait(timeout=10)
        self.log.close(); self.temp.cleanup()
