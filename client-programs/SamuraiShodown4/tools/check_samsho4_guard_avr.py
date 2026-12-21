"""Exercise paired guard-break inputs, sound, stack and uniform HSYNC on AVR."""
import json,os
import check_samsho4 as checks
from build_samsho4 import ROSTER
from samsho4_sync import SyncTrace

def exercise(api,symbols):
    reference=json.loads((checks.OUT/'guard-break-reference.json').read_text())
    sounds=json.loads((checks.OUT/'sound-reference.json').read_text())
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
    scene(2);tap(0,128);tap(0,8);scene(1);api.command('STACK_PROBE CLEAR')
    selected=set(map(int,os.environ.get('SAMSHO4_GUARD_FIGHTERS',','.join(map(str,range(13)))).split(',')))
    cases=[];sync=[];whiff=os.environ.get('SAMSHO4_GUARD_WHIFF')=='1'
    for identity,(name,_) in enumerate(ROSTER):
        if identity not in selected:continue
        write('game_player',[identity]);write('game_opponent',[identity]);tap(0,256);tap(1,256);scene(0)
        for pull in ((0,) if whiff else range(2)):
            for port in range(2):
                for face in range(2):
                    api.command('SET_INPUT 0 0 4');api.command('SET_INPUT 1 0 4');api.frames(6)
                    tap(0,8);write('game_prefight',[0,0]);api.frames(8)
                    x=150;other=x+(-10 if face else 10)
                    write('game',list(x.to_bytes(2,'little')),port*10);write('game',list(other.to_bytes(2,'little')),(port^1)*10)
                    api.frames(3)
                    forward=64 if face else 128;direction=forward^64^128 if pull else forward
                    api.command(f'SET_INPUT {port} {direction} 4');api.frames(3)
                    # Direction settles before the physical A (arcade C) edge.
                    api.command(f'RUN_TO {symbols["scene_poses_done"]//2}');api.wait()
                    assert read('game',20)[port*10+4]==face,(name,port,face,'facing')
                    trace=SyncTrace(api) if port==face==0 else None
                    api.command(f'SET_INPUT {port} {direction|256} 4')
                    observed=False;ended=False;escaped=False;cast=[False,False];clips=[set(),set()];poses=[set(),set()]
                    for field in range(200):
                        trace.frames(1) if trace else api.frames(1)
                        g=read('game',20);p=read('ss4',106)
                        assert g[5]==g[15]==252,(name,port,face,pull,'Guard break changed HP')
                        for actor in range(2):
                            clips[actor].add(p[actor*53+45]);poses[actor].add(int.from_bytes(p[actor*53+1:actor*53+3],'little'))
                            cast[actor]|=bool(read('spiram_adpcm_sfx_active',2)[actor] and (not whiff or actor!=port or read('audio_sfx_current',2)[actor]==sounds['common']['ACTION_HIT0']+port))
                        if whiff:
                            if g[port*10+2]==20:
                                observed=True
                                if not escaped:
                                    assert g[port*10+3]<=1,(name,'Late escape fixture',g[port*10+3])
                                    api.command(f'SET_INPUT {port^1} 16 3');escaped=True
                            assert g[(port^1)*10+2]!=21,(name,'Escape failed')
                        if not whiff and g[(port^1)*10+2]==21:
                            observed=True
                            if p[(port^1)*53+45]!=reference[name][pull+3]['clip']:
                                # Updates may span a frame boundary: a read can land between
                                # a state change and its clip. Read again where the next
                                # update begins.
                                api.command(f'RUN_TO {symbols["GameTickPair"]//2}');api.wait()
                                g=read('game',20);p=read('ss4',106)
                            assert p[port*53+45]==reference[name][pull+1]['clip'] or g[port*10+2]!=20,(name,'caster clip')
                            assert p[(port^1)*53+45]==reference[name][pull+3]['clip'],(name,'victim clip')
                        if observed and g[(port if whiff else port^1)*10+2] in (0,1,10):ended=True;break
                    assert observed and ended and all(cast),(name,pull,port,face,observed,ended,cast,clips)
                    assert read('walk_missed')==b'\0' and read('walk_error')==b'\0'
                    assert read('audio_sfx_underruns',2)==b'\0\0' and read('audio_music_underruns')==b'\0'
                    if trace:sync.append(trace.report(minimum_fields=20))
                    case=dict(fighter=name,pull=pull,whiff=whiff,port=port,face=face,elapsed=field+1,sound=cast,poses=list(map(len,poses)));cases.append(case)
                    print('Verified AVR guard break',case,flush=True)
        tap(0,4);scene(1)
    stack=api.command('STACK_PROBE');stack['gap_bytes']=stack['minimum_sp']+1-(symbols['__bss_end']&65535)
    assert stack['gap_bytes']>=32,stack
    return dict(passed=True,cases=cases,sync=sync,stack=stack,hardware_tested=False)

if __name__=='__main__':
    checks.exercise=exercise;checks.main(os.environ.get('SAMSHO4_GUARD_REPORT','guard-avr-checks.json'))
