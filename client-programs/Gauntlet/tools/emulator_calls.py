"""Isolated AVR C-ABI calls through a RET fixture; always reuse one CUzeBox."""
import emulator_host
import shutil,socket,struct,subprocess,time,zlib
from pathlib import Path
import check_emulator as em
from check_emulator import Api,ROOT,OUT

class Calls:
    def __init__(self,firmware,folder,resident_bootloader=True,spiram_pages_mode=3,rom_name='GAUNT128.UZE'):
        self.folder=folder.resolve();self.folder.mkdir(parents=True,exist_ok=True)
        for name in (rom_name,'Gauntlet.sym'):shutil.copy2(firmware/name,self.folder/name)
        self.rom=self.folder/rom_name
        self.sym={v[2]:int(v[0],16) for line in (self.folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
        self.gate=self.sym['LoadWorld'];data=bytearray(self.rom.read_bytes())
        struct.pack_into('<H',data,512+self.gate,0x9508)
        size=struct.unpack_from('<I',data,8)[0];struct.pack_into('<I',data,334,zlib.crc32(data[512:512+size]))
        self.rom.write_bytes(data)
        with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
        assert spiram_pages_mode in range(2,10)
        (self.folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader={int(resident_bootloader)}\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode={spiram_pages_mode}\nAudioMasterVolume=0\n')
        self.log=(self.folder/'emulator.log').open('w')
        self.proc=emulator_host.launch(self.rom,self.folder,self.log)
        self.api=None
        try:
            em.OUT=self.folder
            for _ in range(200):
                try:self.api=Api(port,resident_bootloader=resident_bootloader,rom_name=rom_name);break
                except OSError:time.sleep(.1)
            assert self.api
            if 'BootFsAvailable' not in self.sym:
                self.api.command('LOAD_ROM WAIT '+self.rom.as_posix())
            self.api.command(f'RUN_TO {self.gate//2}');self.api.wait()
            self.sp=self.api.command('READ_REGS')['sp'];self.minimum_guard=4096
        except BaseException:self.close();raise
    def write(self,region,address,data):
        commands=[];i=0
        while i<len(data):
            target=(address+i)&4095 if region=='SRAM' else address+i
            count=min(128,len(data)-i,4096-target if region=='SRAM' else 128)
            # Api.commands pipelines raw commands and cannot split SRAM wraps
            # like Api.command does. The server clamps a crossing write.
            commands.append(f'WRITE_MEM {region} {target} '+' '.join(map(str,data[i:i+count])))
            i+=count
        for i in range(0,len(commands),8):self.api.commands(commands[i:i+8])
    def put(self,name,value,size=1):self.write('SRAM',self.sym[name],value.to_bytes(size,'little'))
    def call(self,name,arguments=()):
        self.api.command(f'WRITE_MEM IO 93 {self.sp&255} {self.sp>>8}')
        guard=self.sym['__bss_end']&65535
        self.write('SRAM',guard,bytes([165])*(self.sp+1-guard))
        self.write('SRAM',self.sp+1,(self.sym[name]//2).to_bytes(2,'big')+(self.gate//2).to_bytes(2,'big'))
        commands=[]
        for reg,value,size in arguments:
            commands.extend(f'WRITE_REG R{reg+i} {(value>>(8*i))&255}' for i in range(size))
        for i in range(0,len(commands),8):self.api.commands(commands[i:i+8])
        before=self.api.command('READ_REGS');self.api.command('STEP_INTO')
        self.api.command(f'RUN_TO {self.gate//2}');self.api.wait();after=self.api.command('READ_REGS')
        assert after['sp']==self.sp+4 and after['regs'][1]==0,(name,'return ABI',after)
        assert all(before['regs'][r]==after['regs'][r] for r in (*range(2,18),28,29)),(name,'saved register')
        untouched=self.api.memory('SRAM',guard,self.sp+1-guard)
        untouched=next((i for i,v in enumerate(untouched) if v!=165),len(untouched))
        assert untouched>=24,(name,'stack guard',untouched)
        self.minimum_guard=min(self.minimum_guard,untouched)
        return after['regs'][24],(after['cycle']-before['cycle'])&0xffffffff
    def mount(self):
        assert self.call('pf_mount',[(24,self.sym['s240_workspace'],2)])[0]==0
        assert self.call('SpiRamInitGetSize')[0]==2
    def open(self,name):
        address=self.sym['s240_workspace']+41;self.write('SRAM',address,name.encode()+b'\0')
        assert self.call('pf_open',[(24,address,2)])[0]==0
    def close(self):
        if self.api:self.api.close()
        if self.proc.poll() is None:self.proc.terminate()
        self.proc.wait();self.log.close()
    def __enter__(self):return self
    def __exit__(self,*unused):self.close()
