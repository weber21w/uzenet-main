"""Own an isolated CUzeBox process and audit real resident map transitions."""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,socket,subprocess,time

ROOT=Path(__file__).resolve().parents[1]
EXE=Path('/home/datastream/dev/cuzebox-ex/cuzebox')
TC=Path('/home/datastream/toolchains/avr-gcc-7.3/bin')

def symbols(m):
    text=subprocess.check_output([TC/'avr-nm','-n',ROOT/f'.resident-prototype-map{m}/resident.elf'],text=True)
    return {n:int(a,16) for a,t,n in re.findall(r'^([0-9a-fA-F]+)\s+(\w)\s+(\S+)$',text,re.M)}

class Emu:
    def __init__(self,port):
        self.s=socket.create_connection(('127.0.0.1',port),timeout=15)
        self.f=self.s.makefile('rwb');self.f.readline()
    def cmd(self,c):
        self.f.write((c+'\n').encode());self.f.flush();r=json.loads(self.f.readline())
        assert r.get('ok'),(c,r)
        return r
    def wait(self,timeout=40):
        end=time.monotonic()+timeout
        while time.monotonic()<end:
            r=self.cmd('GET_STATE')
            if r['paused']:return r
            time.sleep(.01)
        raise AssertionError(('emulator timeout',self.cmd('READ_REGS')))
    def frames(self,n):
        self.cmd(f'RUN_FRAMES {n}');self.wait()
    def key(self,mask,n=4):
        self.cmd(f'SET_INPUT 0 {mask} 100000');self.frames(n)
        self.cmd('CLEAR_INPUT 0');self.frames(20)
    def block(self,region,at,n):
        return bytes(sum((self.cmd(f'READ_MEM {region} {at+i} {min(128,n-i)}')['values']for i in range(0,n,128)),[]))
    def read(self,sy,name,n=1):return self.block('SRAM',sy[name]&4095,n)
    def put(self,sy,name,v):return self.cmd(f'WRITE_MEM SRAM {sy[name]&4095} '+' '.join(map(str,v)))
    def stop(self,sy,name):
        pc=sy[name]//2;self.cmd(f'RUN_TO {pc}');self.wait()
        r=self.cmd('READ_REGS');assert r['pc']&0x7fff==pc,(name,r)
        return r

def main():
    p=argparse.ArgumentParser();p.add_argument('--port',type=int,default=25761);p.add_argument('--output',type=Path,default=ROOT/f'build/resident-allmaps/check-{time.time_ns()}');p.add_argument('--fault',action='store_true');a=p.parse_args()
    out=a.output.resolve();out.mkdir(parents=True,exist_ok=False)
    sd=out/'sd';sd.mkdir();shutil.copy2(ROOT/'build/resident-allmaps/MGABMB4X.UZE',sd/'MGABMB4X.UZE')
    cfg=out/'guest.cfg';cfg.write_text('Version=1\nFrameRateLimiter=0\nResidentBootloader=1\nFastFlash=1\nResidentBootloaderFile='+str(ROOT/'default/Bootloader.hex')+'\nSdTimingPreset=2\nSerialRoute="0"\nEspEmulationModel="0"\n')
    with socket.socket()as s:assert s.connect_ex(('127.0.0.1',a.port))!=0
    log=(out/'guest.log').open('w')
    argv=[str(EXE),'--headless','--paused','--unthrottled','--api-port',str(a.port),'--config',str(cfg)]
    child=subprocess.Popen(argv,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
    e=None
    try:
        end=time.monotonic()+10
        while True:
            assert child.poll()is None,('emulator exited',child.returncode)
            try:e=Emu(a.port);break
            except ConnectionRefusedError:assert time.monotonic()<end;time.sleep(.05)
        e.cmd('LOAD_ROM WAIT '+str(sd/'MGABMB4X.UZE'));e.cmd('SD_PRESET NORMAL')
        e.frames(2500)
        print('Cold title',e.cmd('READ_REGS')['pc'],flush=True)
        e.key(8);e.frames(1200)
        sy=symbols(0)
        print('After title start',e.cmd('READ_REGS'),e.read(sy,'guistate'),e.read(sy,'mb_resident_error'),flush=True)
        expected=(ROOT/'.resident-prototype-map0/resident.bin').read_bytes().ljust(61440,b'\xff')
        assert e.block('FLASH',0,61440)==expected,'title did not load the resident MAP0'
        assert e.read(sy,'guistate')==bytes([8]),'expected setup'
        e.cmd('SCREENSHOT '+str(out/'map0-setup.png'))
        (out/'initial.json').write_text(json.dumps({'passed':True,'guistate':list(e.read(sy,'guistate'))},indent=2)+'\n')
        e.key(8);e.frames(60)
        assert e.read(sy,'guistate')==bytes([9]),'expected map selection'
        e.key(128);e.frames(60)
        assert e.read(sy,'selected_map')==bytes([1])
        forbidden={0:'reset vector',0xf030//2:'full Bootlib reflash',sy['MbResidentCold']//2:'cold CRT',0x2004//2:'kernel initialization gate',sy['MbResidentError']//2:'resident error'}
        for pc in forbidden:e.cmd(f'BREAK SET {pc}')
        records=[]
        active_sy=sy
        def boundary(name):
            r=e.stop(sy,name)
            assert r['pc']&0x7fff not in forbidden,(forbidden.get(r['pc']&0x7fff),r)
            return r
        def trip(target):
            before=e.block('FLASH',0,65536)
            options={name:e.read(active_sy,name)for name in ['gameoptions','playerslots','playerteams','cpu_difficulty']}
            cache={at:e.block('SPIRAM',at,32)for at in [0x9000,0x1b200,0x1bc00,0x1d000,0x20000]}
            e.cmd('SET_INPUT 0 8 100000')
            r=boundary('MbResidentHandoffStarted');e.cmd('CLEAR_INPUT 0')
            assert r['sp']==0x10ff
            assert e.read(sy,'mb_resident_target')==bytes([target])
            boundary('MbResidentPreflightDone')
            assert e.block('FLASH',0,65536)==before,'preflight wrote flash'
            assert not e.cmd('READ_REGS')['sreg']&128
            boundary('MbResidentProgramComplete')
            after=e.block('FLASH',0,65536)
            expected=(ROOT/f'.resident-prototype-map{target}/resident.bin').read_bytes().ljust(61440,b'\xff')
            assert after[:61440]==expected,'destination image differs'
            assert after[:0x2000]==before[:0x2000] and after[0xf000:]==before[0xf000:],'resident or bootloader changed'
            writes=e.read(sy,'mb_resident_writes')[0];skips=e.read(sy,'mb_resident_skips')[0]
            differences=sum(before[i:i+256]!=after[i:i+256]for i in range(0x2000,0xf000,256))
            assert writes==differences and writes+skips==208,(writes,skips,differences)
            boundary('MbResidentAreaEnter')
            e.cmd('STEP_INTO');e.frames(400)
            target_sy=symbols(target)
            assert e.read(target_sy,'guistate')==b'\0'
            assert e.read(target_sy,'gamestate')[0]&2,'destination is not playing'
            assert e.read(target_sy,'mb_resident_error')==b'\0'
            for name,value in options.items():assert e.read(target_sy,name)==value,('option changed',name)
            for at,value in cache.items():assert e.block('SPIRAM',at,32)==value,('SPI cache changed',at)
            e.cmd('SCREENSHOT '+str(out/f'map{target}-playing.png'))
            records.append({'map':target,'written_pages':writes,'skipped_pages':skips,'all_flash_bytes_checked':True,'no_reset_or_kernel_init':True})
            print('PASS resident map',target,'written',writes,'skipped',skips,flush=True)
            return target_sy
        def quit_to_setup(current):
            e.key(8);e.key(32);e.key(8);e.frames(120)
            assert e.read(current,'guistate')==bytes([8]),'pause/QUIT did not reach setup'
        for target in list(range(1,29))+[0]:
            current=trip(target)
            active_sy=current
            (out/'progress.json').write_text(json.dumps({'passed_maps':[r['map']for r in records],'records':records},indent=2)+'\n')
            quit_to_setup(current)
            e.key(8);e.frames(60)
            assert e.read(current,'guistate')==bytes([9])
            if target!=0:
                e.key(128);e.frames(60)
                assert e.read(current,'selected_map')==bytes([(target+1)%29])
        # Leave MAP0's selector on MAP1 for the optional partial-write fault.
        e.key(128);e.frames(60)
        sy1=symbols(1)
        fault_report=None
        if a.fault:
            before=e.block('FLASH',0,65536)
            e.cmd('SET_INPUT 0 8 100000');boundary('MbResidentHandoffStarted');e.cmd('CLEAR_INPUT 0')
            boundary('MbResidentPreflightDone')
            assert e.block('FLASH',0,65536)==before
            # Corrupt page 37's staged CRC after successful preflight. Page 36
            # is replaced first, so this exercises a genuinely mixed image.
            meta=sy['ram_tiles']+512
            at=meta+16+33*2
            old=e.block('SRAM',at&4095,1)[0]
            e.cmd(f'WRITE_MEM SRAM {at&4095} {old^1}')
            error_pc=sy['MbResidentError']//2;e.cmd(f'BREAK CLEAR {error_pc}')
            boundary('MbResidentErrorWaiting')
            partial=e.block('FLASH',0,65536)
            changed=[i//256 for i in range(0,65536,256)if before[i:i+256]!=partial[i:i+256]]
            assert changed==[32],changed
            assert e.read(sy,'mb_resident_error')==bytes([4])
            # Keep the partial image visible for several real raster frames.
            e.cmd('STEP_INTO');e.frames(30)
            assert e.block('FLASH',0,65536)==partial
            e.cmd('SCREENSHOT '+str(out/'partial-error.png'))
            e.cmd('SET_INPUT 0 8 100000');boundary('MbResidentPreflightDone');e.cmd('CLEAR_INPUT 0')
            assert e.block('FLASH',0,65536)==partial
            boundary('MbResidentProgramComplete')
            expected=(ROOT/'.resident-prototype-map1/resident.bin').read_bytes().ljust(61440,b'\xff')
            after=e.block('FLASH',0,65536)
            assert after[:61440]==expected and after[0xf000:]==before[0xf000:]
            writes=e.read(sy,'mb_resident_writes')[0];skips=e.read(sy,'mb_resident_skips')[0]
            total=sum(before[i:i+256]!=expected[i:i+256]for i in range(0x2000,0xf000,256))
            assert (writes,skips)==(total-1,208-total+1),(writes,skips,total)
            boundary('MbResidentAreaEnter');e.cmd('STEP_INTO');e.frames(400)
            assert e.read(sy1,'guistate')==b'\0' and e.read(sy1,'gamestate')[0]&2
            fault_report={'partial_pages':[32],'CRC_failure_detected_after_first_write':True,'resident_error_raster_survived':True,'START_retry_restored_exact_image':True,'retry_writes':writes,'retry_skips':skips}
            print('PASS partial programming fault and real START retry',fault_report,flush=True)
        (out/'verification.json').write_text(json.dumps({'passed':True,'all_29_maps_entered_and_quit_through_controller_UI':True,'only_sd_file':'MGABMB4X.UZE','records':records,'partial_program_fault':fault_report},indent=2)+'\n')
        print('Evidence:',out,flush=True)
    finally:
        if e is not None and child.poll()is None:
            e.cmd('PAUSE')
            (out/'terminal.json').write_text(json.dumps({'state':e.cmd('GET_STATE'),'registers':e.cmd('READ_REGS')},indent=2)+'\n')
            e.cmd('QUIT');e.f.close();e.s.close()
        child.wait(timeout=10);log.close()

if __name__=='__main__':main()
