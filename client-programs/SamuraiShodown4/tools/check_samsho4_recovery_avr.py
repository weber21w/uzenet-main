"""Exercise both downed sides and recovery pad inputs on the actual AVR build."""
import json,os,re,subprocess
import check_samsho4 as checks
from build_samsho4 import ROSTER
from samsho4_sync import SyncTrace

def exercise(api,symbols):
    reference=json.loads((checks.OUT/'recovery-reference.json').read_text())
    offsets=(checks.OUT/'samsho4_combat_offset.h').read_text()
    def define(name):return int(re.search(r'#define '+name+r' (\d+)',offsets)[1])
    bank_start,stride=define('SS4_COMBAT_OFFSET'),define('SS4_COMBAT_STRIDE')
    layout=json.loads(subprocess.check_output([str(checks.OUT/'test-recovery'),'layout'],text=True))
    def read(name,n=1):return api.memory('SRAM',symbols[name],n)
    def write(name,data,offset=0):api.command(f'WRITE_MEM SRAM {(symbols[name]&4095)+offset} '+' '.join(map(str,data)))
    def tap(port,button):
        api.command(f'SET_INPUT {port} 0 4');api.frames(5)
        api.command(f'SET_INPUT {port} {button} 4');api.frames(8)
    def scene(menu):
        for _ in range(1000):
            api.frames(10)
            if read('game_menu')==bytes([menu]) and read('walk_ready')==b'\1' and read('walk_error')==b'\0':return
        raise AssertionError(('Scene timeout',menu))
    def playback(port,clip):
        base=bank_start+stride*port
        entry=api.memory('SPIRAM',base+clip*define('SS4_DIRECTORY_BYTES'),define('SS4_DIRECTORY_BYTES'));offset=int.from_bytes(entry[:3],'little');n=entry[3]
        header=api.memory('SPIRAM',base+offset,8);count=header[5]&7
        boxes=api.memory('SPIRAM',base+define('SS4_BOX_POOL_OFFSET')+int.from_bytes(header[6:8],'little'),count*5)
        frame=header[:6]+boxes+bytes(35-len(boxes))
        assert len(frame)==41 and n
        return frame+(base+offset+8).to_bytes(4,'little')+bytes((clip,n-1,header[0],0,0,0,0,0))
    scene(2);tap(0,128);tap(0,8);scene(1);api.command('STACK_PROBE CLEAR')
    selected=set(map(int,os.environ.get('SAMSHO4_RECOVERY_FIGHTERS',','.join(map(str,range(13)))).split(',')))
    cases=[];sync=[]
    for identity,(name,_) in enumerate(ROSTER):
        if identity not in selected:continue
        write('game_player',[identity]);write('game_opponent',[identity]);tap(0,256);tap(1,256);scene(0)
        for side,proofs in enumerate(reference[name]):
            for kind in range(4):
                port=(identity+kind)&1;face=(identity+side)&1
                tap(0,8);write('game_prefight',[0,0]);api.frames(8)
                toward=64 if face else 128
                held=16 if kind==0 else toward if kind==1 else (toward^64^128) if kind==2 else 0
                api.command('SET_INPUT 0 0 400');api.command('SET_INPUT 1 0 400')
                api.command(f'SET_INPUT {port} {held} 400');api.frames(3)
                api.command(f'RUN_TO {symbols["scene_poses_done"]//2}');api.wait()
                clip=proofs[3]['clip'];stream=playback(port,clip)
                write('ss4',stream,port*53)
                for lane in range(2):
                    x=160 if lane==port else (90 if face else 230)
                    write('game',list(x.to_bytes(2,'little'))+[15 if lane==port else 0,0,face if lane==port else face^1,252,0,0,0,0],lane*10)
                write('game',[face^side],layout['reaction']+port*layout['reaction_size']+layout['forced'])
                write('game',[0,0],layout['pending'])
                trace=SyncTrace(api) if side==0 and kind==1 else None
                observed=False;finish=False;elapsed=0;poses=set();first=None
                for field in range(180):
                    trace.frames(1) if trace else api.frames(1)
                    g=read('game',20);p=read('ss4',106)[port*53:(port+1)*53]
                    state=g[port*10+2];poses.add(int.from_bytes(p[1:3],'little'))
                    if state==16:
                        if first is None:first=field+1
                        assert p[45]==proofs[kind]['clip'],(name,side,kind,p[45],proofs[kind]['clip'])
                        observed=True
                    if observed and state in (0,1,10):finish=True;elapsed=field+1;break
                assert observed and finish and first<=proofs[kind]['fields']+70,(name,side,kind,first,state)
                assert read('walk_missed')==b'\0' and read('walk_error')==b'\0'
                assert read('audio_sfx_underruns',2)==b'\0\0' and read('audio_music_underruns')==b'\0'
                if trace:sync.append(trace.report(minimum_fields=20))
                case=dict(fighter=name,side=side,kind=kind,port=port,face=face,first_rise=first,elapsed=elapsed,poses=len(poses));cases.append(case)
                print('Verified AVR recovery',case,flush=True)
        tap(0,4);scene(1)
    stack=api.command('STACK_PROBE');stack['gap_bytes']=stack['minimum_sp']+1-(symbols['__bss_end']&65535)
    assert stack['gap_bytes']>=32,stack
    return dict(passed=True,cases=cases,sync=sync,stack=stack,hardware_tested=False)

if __name__=='__main__':
    checks.exercise=exercise;checks.main(os.environ.get('SAMSHO4_RECOVERY_REPORT','recovery-avr-checks.json'))
