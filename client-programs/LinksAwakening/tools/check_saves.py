"""AVR EEPROM journal: cold restart, torn commits, corruption and isolation."""
import binascii,json,os,re,shutil,subprocess,time,sys
from emulator_test import Api,ROOT
from paths import emulator_command
from tempfile import TemporaryDirectory
from pathlib import Path
from test_scanout import symbols
from check_link import free_port

def main():
    smoke='--smoke' in sys.argv
    src=ROOT/'default/combat';out=ROOT/'default/save-test';out.mkdir(exist_ok=True)
    fixture=TemporaryDirectory(prefix='ladx-saves-')
    folder=Path(fixture.name)
    shutil.copy2(ROOT/'default/LINKAWAK.UZE',folder/'LINKAWAK.UZE')
    (folder/'eeprom.bin').write_bytes(bytes([255])*2048)
    s=symbols('combat');port=free_port();api=proc=None;report={'passed':False}
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=3\n')
    startup=None
    if os.name=='nt':startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    def launch():
        nonlocal api,proc
        proc=subprocess.Popen(emulator_command(folder/'LINKAWAK.UZE'),cwd=folder,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        for _ in range(200):
            try:api=Api(port,pad8='ReadButtons8' in symbols('combat'));break
            except OSError:assert proc.poll() is None;time.sleep(.1)
        api.command('LOAD_ROM WAIT '+(folder/'LINKAWAK.UZE').as_posix());api.wait_adventure(s)
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    def memory(region,at,values):
        for i in range(0,len(values),64):api.command(f'WRITE_MEM {region} {at+i} '+' '.join(map(str,values[i:i+64])))
    def reboot(eeprom=None):
        if eeprom is not None:memory('EEPROM',0,eeprom)
        api.command('RESET');api.wait_adventure(s);assert not read('save_error') and not read('live_error')
        fx=(src/'SFX.DAT').read_bytes();base=int(re.search(r'#define SFX_BASE (\d+)U',(src/'sfx.h').read_text())[1])
        bank=int(re.search(r'#define SFX_BANK (\d+)U',(src/'sfx.h').read_text())[1])
        assert api.memory('SPIRAM',bank*65536+base,len(fx))==fx,'Save/restart damaged effects'
    def records():
        raw=api.memory('EEPROM',0,2048)
        return {int.from_bytes(raw[i:i+2],'little'):i for i in range(32,2048,32)}
    try:
        launch();assert not read('created') and not read('save_error')
        write('created',[3]);write('names',[11,8,13,10,52,12,0,17,8,13,52,52,52,52,52])
        for n,v in [('opening_done',3),('shields',3),('swords',1),('owl_seen',1),('forest_seen',1),('field_shells',1),('forest_chests',1),('cave_chests',1)]:write(n,[v])
        memory('SPIRAM',0x19052,[255,5,0,17,0,0]);write('seashells',[6,2,0]);write('wallets',[123,0,42,0,0,0]);api.frames(500)
        assert not read('save_step')
        before=api.memory('EEPROM',0,2048);api.frames(600);assert before==api.memory('EEPROM',0,2048),'Unchanged files wrote new generations'
        expected={n:api.memory('SRAM',s[n],k) for n,k in [('names',15),('wallets',6),('seashells',3),('created',1),('opening_done',1),('shields',1),('swords',1),('owl_seen',1),('forest_seen',1),('field_shells',1),('forest_chests',1),('cave_chests',1)]}
        api.command('QUIT');api.close();api=None;proc.wait(timeout=10);launch()
        for n,v in expected.items():assert api.memory('SRAM',s[n],len(v))==v,(n,v,api.memory('SRAM',s[n],len(v)))
        assert api.memory('SPIRAM',0x19052,6)==bytes([255,5,0,17,0,0]);report['extra_shell_flags_cold_restart_and_file_isolation']=True
        report['tail_key_and_gate_cold_restart_and_file_isolation']=True
        report['powder_unlock_and_personal_charges_cold_restart_and_isolation']=True
        report['toadstool_ownership_cold_restart_and_file_isolation']=True
        report.update(cold_restart=True,three_file_isolation=True,unchanged_files_no_writes=True)
        write('wallets',[200,0,42,0,0,0]);api.frames(500)
        good=bytearray(api.memory('EEPROM',0,2048));blocks=records();a,b=blocks[0x4c40],blocks[0x4c41]
        newest=next(at for at in (a,b) if good[at+11]==200);old=b if newest==a else a
        # Simulate every prefix of the next update, including invalidation and
        # final commit. The preceding copy must remain independently usable.
        image=bytearray(good[newest:newest+32]);image[3]=(image[3]+1)&255;image[11]=201
        image[30:32]=binascii.crc_hqx(image[3:30],0xffff).to_bytes(2,'little')
        reboot(good);assert read('wallets',2)==200
        torn=bytearray(good);torn[old+2]=0
        for step in range(30):
            if step:torn[old+step+2]=image[step+2]
            if not smoke:
                reboot(torn);assert read('wallets',2)==200,('Torn save',step,read('wallets',2))
        torn[old+2]=1;reboot(torn);assert read('wallets',2)==201
        report['all_31_interrupted_write_prefixes']=not smoke
        report['mode']='smoke' if smoke else 'full'
        broken=bytearray(good);broken[newest+11]^=1;reboot(broken);assert read('wallets',2)==123
        broken[old+10]^=1;reboot(broken);assert read('created')==2 and read('wallets',2)==0 and read('wallets',6)>>16&65535==42
        report.update(crc_fallback=True,both_copies_invalid_only_affects_one_file=True)
        wrap=bytearray(good)
        for at,generation,money in [(a,255,210),(b,0,211)]:
            wrap[at+3]=generation;wrap[at+11]=money
            wrap[at+30:at+32]=binascii.crc_hqx(wrap[at+3:at+30],0xffff).to_bytes(2,'little')
        reboot(wrap);assert read('wallets',2)==211;report['generation_wrap']=True
        reboot(good)
        # Updating shared flags is the same save path as local pickups.
        write('selection',[1]);write('link_slot',[1]);write('link_events',[2,0])
        api.command('SET_INPUT 0 8 2');api.frames(100);api.command('SET_INPUT 0 256 2');api.frames(500)
        assert read('swords')==3
        reboot();assert read('swords')==3;report['shared_equipment_persists']=True
        write('selection',[1]);write('link_slot',[1]);write('link_events',[128,127])
        api.command('SET_INPUT 0 8 2');api.frames(100);api.command('SET_INPUT 0 256 2');api.frames(500)
        assert api.memory('SPIRAM',0x19052,6)==bytes([255,255,0,17,20,0])
        reboot();assert api.memory('SPIRAM',0x19052,6)==bytes([255,255,0,17,20,0]);assert api.memory('SRAM',s['seashells'],3)==bytes([6,4,0])
        report['shared_tail_key_and_gate_persist']=True
        report['shared_high_byte_shell_flags_persist']=True
        report['shared_toadstool_ownership_persists_without_shell_reward']=True
        report['shared_powder_unlock_grants_twenty_once_and_persists']=True
        legacy=bytearray(good)
        for at in (a,b):
            legacy[at+13:at+15]=bytes(2);legacy[at+30:at+32]=binascii.crc_hqx(legacy[at+3:at+30],0xffff).to_bytes(2,'little')
        reboot(legacy);assert api.memory('SPIRAM',0x19052,6)==bytes([0,5,0,0,0,0]);report['legacy_reserved_byte_zero_loads_as_no_extra_shells']=True
        memory('SPIRAM',0x19052,[63,53,0,17,128,0]);api.frames(500);reboot()
        assert api.memory('SPIRAM',0x19052,6)==bytes([63,53,0,17,128,0])
        memory('SPIRAM',0x19056,[20]);api.frames(500);reboot()
        assert api.memory('SPIRAM',0x19052,6)==bytes([63,53,0,17,20,0])
        report['personal_refill_mushroom_cold_restart_isolation_and_refilled_charges_persist']=True
        # Foreign Uzebox blocks are never reformatted or overwritten.
        foreign=bytearray(good)
        for at in range(32,2048,32):foreign[at:at+2]=(0x3300+at//32).to_bytes(2,'little')
        memory('EEPROM',0,foreign);api.command('RESET');api.wait_adventure(s)
        assert read('save_error')==1 and not read('live_error') and read('screen')==0
        assert api.memory('EEPROM',0,2048)==foreign;report['full_eeprom_preserves_other_games']=True
        report.update(passed=True,missed_frames=read('live_missed'),music_underruns=read('music_underruns',2))
        api.command('QUIT')
    except Exception as e:report['error']=repr(e);raise
    finally:
        (out/'results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report),flush=True)
        if api:api.close()
        if proc and proc.poll() is None:proc.terminate();proc.wait()
        fixture.cleanup()

if __name__=='__main__':main()
