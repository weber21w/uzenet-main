"""Use real pad attacks to verify face-down recovery on the packaged AVR ROM."""
import json,os
import check_samsho4 as checks
from samsho4_sync import SyncTrace

def exercise(api,symbols):
    repairs=json.loads((checks.OUT/'reaction-repair-reference.json').read_text())['haohmaru']
    kick=json.loads((checks.OUT/'system-action-reference.json').read_text())['genjuro']['forward_kick']
    recovery=json.loads((checks.OUT/'recovery-reference.json').read_text())
    retained=json.loads((checks.OUT/'retained-down-side-reference.json').read_text())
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
    scene(2);tap(0,128);tap(0,8);scene(1);api.command('STACK_PROBE CLEAR');cases=[];sync=[]
    for identity,name in ((0,'haohmaru'),(1,'genjuro')):
        if identity not in map(int,os.environ.get('SAMSHO4_DOWN_FIGHTERS','0,1').split(',')):continue
        write('game_player',[identity]);write('game_opponent',[identity]);tap(0,256);tap(1,256);scene(0)
        for strength in (range(3) if not identity else range(1)):
            proof=repairs[strength] if not identity else kick
            expected_clip=proof['phases'][-1]['clip'] if not identity else proof['reactions'][-1]
            getup_poses=next(r['getup_poses'] for r in retained if r['fighter']==name and r['clip']==expected_clip)
            for port in range(2):
                for face in range(2):
                    api.command('SET_INPUT 0 0 4');api.command('SET_INPUT 1 0 4');api.frames(5)
                    tap(0,8);write('game_prefight',[0,0]);api.frames(8)
                    api.command(f'RUN_TO {symbols["scene_poses_done"]//2}');api.wait()
                    x=160 if face else 120;target=x+(-18 if face else 18)
                    write('game',list(x.to_bytes(2,'little')),port*10);write('game',list(target.to_bytes(2,'little')),(port^1)*10)
                    # A debugger write can land inside an actor update. Let
                    # facing and push boxes settle before entering the move.
                    api.frames(3)
                    assert read('game',20)[port*10+4]==face,(name,port,face,'Unsettled facing',list(read('game',20)))
                    toward=64 if face else 128;away=toward^64^128
                    trace=SyncTrace(api) if strength==port==face==0 else None
                    def advance(fields):trace.frames(fields) if trace else api.frames(fields)
                    commands=(toward,toward|1) if identity else (away,32,32|away|(2,512,256)[strength])
                    for mask in commands:api.command(f'SET_INPUT {port} {mask} 4');advance(4)
                    seen_down=seen_rise=False;health=[252];peak=0;last=0
                    for field in range(300):
                        advance(1);g=read('game',20);p=read('ss4',106)[(port^1)*53:((port^1)+1)*53]
                        hp=g[(port^1)*10+5];state=g[(port^1)*10+2];peak=max(peak,g[(port^1)*10+6]);last=state
                        if hp!=health[-1]:health.append(hp)
                        if state==15:
                            assert p[5]&16 and p[45]==expected_clip,(name,strength,port,face,'Wrong down stream',p[45],expected_clip)
                            seen_down=True
                        if seen_down and state==16:
                            pose=int.from_bytes(p[1:3],'little')
                            assert p[45]==expected_clip and pose in getup_poses,(name,'Wrong get-up',pose)
                            seen_rise=True
                        if seen_rise and state==0:break
                    assert seen_down and seen_rise and last==0 and 252-health[-1]==proof['damage'],(name,strength,port,face,health,seen_down,seen_rise,last)
                    assert len(health)-1==(3 if not identity else len(kick['raw'])),(name,health)
                    if not identity:
                        raw_peak=max(h for phase in proof['phases'] for h in phase['heights'])
                        assert peak==(raw_peak*15+14)//28,(name,peak,raw_peak)
                    assert read('walk_error')==b'\0' and read('walk_missed')==b'\0'
                    assert read('audio_music_underruns')==b'\0' and read('audio_sfx_underruns',2)==b'\0\0'
                    if trace:sync.append(trace.report(minimum_fields=100))
                    case=dict(fighter=name,strength=strength,port=port,face=face,hits=len(health)-1,damage=252-health[-1],peak_lift=peak,face_down=True);cases.append(case);print('Verified AVR face-down attack',case,flush=True)
        tap(0,4);scene(1)
    stack=api.command('STACK_PROBE');stack['gap_bytes']=stack['minimum_sp']+1-(symbols['__bss_end']&65535);assert stack['gap_bytes']>=32,stack
    return dict(passed=True,cases=cases,sync=sync,stack=stack,hardware_tested=False)

if __name__=='__main__':checks.exercise=exercise;checks.main('down-sides-avr-checks.json')
