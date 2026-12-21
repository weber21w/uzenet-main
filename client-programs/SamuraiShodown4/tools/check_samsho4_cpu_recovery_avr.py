"""Execute SINGLE CPU recovery on the AVR with uniform scanout and audio."""
import json,re,subprocess
import check_samsho4 as checks
from samsho4_sync import SyncTrace
from samsho4_cpu_recovery import ROSTER,Program
from check_samsho4_cpu_recovery import source

def exercise(api,symbols):
    layout=json.loads(subprocess.check_output([str(checks.OUT/'test-cpu-recovery'),'layout'],text=True))
    recovery=json.loads((checks.OUT/'recovery-reference.json').read_text())
    text=(checks.OUT/'samsho4_combat_offset.h').read_text()
    def define(n):return int(re.search(r'#define '+n+r' (\d+)',text)[1])
    def read(n,size=1):return api.memory('SRAM',symbols[n],size)
    def write(n,data,offset=0):api.command(f'WRITE_MEM SRAM {(symbols[n]&4095)+offset} '+' '.join(map(str,data)))
    def tap(port,key):
        api.command(f'SET_INPUT {port} 0 4');api.frames(5);api.command(f'SET_INPUT {port} {key} 4');api.frames(8)
    def scene(menu):
        for _ in range(1000):
            api.frames(10)
            if read('game_menu')==bytes([menu]) and read('walk_ready')==b'\1' and read('walk_error')==b'\0':return
        raise AssertionError(('Scene timeout',menu))
    def playback(clip):
        base=define('SS4_COMBAT_OFFSET')+define('SS4_COMBAT_STRIDE');desc=api.memory('SPIRAM',base+clip*define('SS4_DIRECTORY_BYTES'),define('SS4_DIRECTORY_BYTES'));off=int.from_bytes(desc[:3],'little');h=api.memory('SPIRAM',base+off,8);n=h[5]&7;b=api.memory('SPIRAM',base+define('SS4_BOX_POOL_OFFSET')+int.from_bytes(h[6:8],'little'),n*5)
        return h[:6]+b+bytes(35-len(b))+(base+off+8).to_bytes(4,'little')+bytes((clip,desc[3]-1,h[0],0,0,0,0,0))
    scene(2);tap(0,128);tap(0,8);scene(1);api.command('STACK_PROBE CLEAR')
    rom=Program();cases=[];sync=[]
    for identity,(name,fid) in enumerate(ROSTER):
        write('game_mode',[1]);write('game_player',[identity]);write('game_opponent',[identity]);tap(0,256);tap(1,256);scene(0)
        for side in range(2):
            options={}
            for seed in range(2):
                for draw in range(256):options.setdefault(source(rom,fid,seed,100,252,0x59,draw)[1],(seed,draw))
            priority=(4,1,3,2,0) if side==0 else (0,2,1,3,4)
            action=next(a for a in priority if a in options);seed,draw=options[action];face=(identity+side)&1
            expected=json.loads(subprocess.check_output([str(checks.OUT/'test-cpu-recovery'),*map(str,(identity,side,face,seed,100,59,draw,0))],text=True))
            wanted_rise=next(r for r in expected if r[1]==16)[3]
            write('game_mode',[1]);tap(0,8);write('game_prefight',[0,0]);api.frames(8)
            api.command(f'RUN_TO {symbols["scene_poses_done"]//2}');api.wait()
            write('ss4',playback(recovery[name][side][3]['clip']),53)
            write('game',[160,0,15,0,face,100,0,0,0,0],10)
            write('game',list((90 if face else 230).to_bytes(2,'little'))+[0,0,face^1,252,0,0,0,0])
            write('game',[face],layout['reaction']+layout['reaction_size']+layout['forced'])
            for key in ('hit_age','air_guard','pending'):write('game',[0,0],layout[key])
            write('game',[0]*4,layout['previous']);write('game',[0,0],layout['motion']+5+2)
            write('game',[128|seed],layout['motion']+5+4)
            early=recovery[name][side][0]['early_check_age']
            initial=draw
            for _ in range(early):initial=((initial-43)*241)&255
            write('game',[initial],layout['random']);write('game_seconds',[59]);write('game_mode',[0])
            trace=SyncTrace(api);health=[100];rise=False;life=False;finished=False;actual_clip=None
            for field in range(160):
                trace.frames(1);g=read('game',20);state=g[12]
                if g[15]!=health[-1]:health.append(g[15])
                life|=bool(api.memory('SRAM',symbols['game']+layout['visual']+5+4,1)[0])
                if state==16:
                    actual_clip=read('ss4',106)[53+45];assert actual_clip==wanted_rise,(name,side,action,actual_clip,wanted_rise);rise=True
                elif rise and state==0:finished=True;break
            assert finished and health==([100,101,102,103,104] if action==4 else [100]),(name,side,action,state,health,actual_clip)
            assert life==(action==4),(name,side,'life-up',life)
            assert read('walk_error')==b'\0' and read('walk_missed')==b'\0'
            assert read('audio_music_underruns')==b'\0' and read('audio_sfx_underruns',2)==b'\0\0'
            sync.append(trace.report(minimum_fields=20));row=dict(fighter=name,side=side,face=face,personality=seed,random_draw=draw,command=action,heals=len(health)-1,fields=field+1);cases.append(row);print('Verified AVR CPU recovery',row,flush=True)
        write('game_mode',[1]);tap(0,4);scene(1)
    stack=api.command('STACK_PROBE');stack['gap_bytes']=stack['minimum_sp']+1-(symbols['__bss_end']&65535);assert stack['gap_bytes']>=32,stack
    return dict(passed=True,cases=cases,sync=sync,stack=stack,hardware_tested=False)
if __name__=='__main__':checks.exercise=exercise;checks.main('cpu-recovery-avr-checks.json')
