"""Measure native loader cycles and sector requests, and verify loaded banks."""
import hashlib,json,os,re,struct
import check_samsho4 as checks
from samsho4_sync import SyncTrace


def exercise(api,symbols):
    out=checks.OUT;payload=(out/'WALK.DAT').read_bytes();meta=json.loads((out/'assets.json').read_text())
    header=(out/'samsho4_frontend.h').read_text()
    def define(name):return int(re.search(r'#define '+name+r' (\d+)',header)[1])
    def read(name,n=1):return int.from_bytes(api.memory('SRAM',symbols[name],n),'little')
    def write(name,value):api.command(f'WRITE_MEM SRAM {symbols[name]&4095} {value}')
    phases=[];sync=[]
    def scene(menu):
        for _ in range(1000):
            api.frames(10)
            assert read('walk_error') in (0,254,255)
            if read('walk_ready') and not read('walk_error') and read('game_menu')==menu:return
        raise AssertionError(('Load timeout',menu,read('walk_error')))
    def pad(port,value):api.command(f'SET_INPUT {port} {value} 3');api.frames(6)
    def begin():
        api.command('PROFILE CLEAR');api.command('PROFILE ON')
        return api.command('READ_REGS')['cycle']
    def end(label,start):
        cycles=(api.command('READ_REGS')['cycle']-start)&0xffffffff
        api.command('PROFILE OFF')
        hits={name:api.command(f'READ_PROFILE {symbols[name]//2} 1')['samples'][0]['hits'] for name in ('disk_readp','pf_read') if name in symbols}
        entry=dict(phase=label,cycles=cycles,seconds=cycles/28636360,sector_requests=hits['disk_readp'],file_reads=hits.get('pf_read'),copied_bytes=read('walk_load_bytes',4))
        phases.append(entry);print(entry,flush=True)
    start=begin();scene(2);end('title',start)
    pad(0,128);pad(0,0)
    start=begin();pad(0,8);scene(1);end('character_select',start)
    pairs=[tuple(map(int,p.split(':'))) for p in os.environ.get('SAMSHO4_LOADING_PAIRS','0:4,0:5').split(',')]
    for player,opponent in pairs:
        pad(0,0);pad(1,0);write('game_player',player);write('game_opponent',opponent)
        start=begin();pad(0,256);pad(1,256);scene(0);end(f'fighter_{player}_vs_{opponent}',start)
        directory=meta['archive_audio_directory']+define('SS4_SOUND_DIRECTORY')-0x3cf000
        source,count=struct.unpack_from('<II',payload,directory+(player*13+opponent)*8)
        verified=0
        for index in range(count):
            start,destination,size=struct.unpack_from('<III',payload,source+4+index*12)
            actual=api.memory('SPIRAM',destination,size)
            assert actual==payload[start:start+size],(opponent,index,'Loaded bank differs')
            verified+=size
        phases[-1]['verified_bank_bytes']=verified
        assert read('audio_music_underruns')==0 and read('audio_sfx_underruns',2)==0
        if os.environ.get('SAMSHO4_LOAD_SYNC')=='1':
            # Exercise a sector read with both the progress raster and HSYNC live.
            pad(0,0);api.command(f'SET_INPUT 0 4 3')
            api.command(f'RUN_TO {symbols["CopyDiskBank"]//2}');api.wait(180)
            api.command('STEP_INTO');trace=SyncTrace(api);trace.frames(12)
            sync.append(trace.report(minimum_fields=10));scene(1)
        else:pad(0,4);scene(1)
    return dict(passed=True,phases=phases,sync=sync,all_loaded_banks_byte_exact=True)

if __name__=='__main__':
    checks.exercise=exercise;checks.main(os.environ.get('SAMSHO4_LOADING_REPORT','loading-checks.json'))
