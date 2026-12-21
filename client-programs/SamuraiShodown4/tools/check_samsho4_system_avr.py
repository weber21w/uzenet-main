"""Check universal inputs, ROM damage, live bounds and audio on the AVR."""
import gc,json,os,pickle
from pathlib import Path
from PIL import Image
import check_samsho4 as checks
from build_samsho4 import ROSTER
from samsho4_sync import SyncTrace

def exercise(api,symbols):
    proof=json.loads((checks.OUT/'system-action-reference.json').read_text())
    sounds=json.loads((checks.OUT/'sound-reference.json').read_text())
    index=json.loads((checks.OUT/'graphics-source.json').read_text())
    flat,_,counts,_=pickle.loads(Path(index['flat_cache']).read_bytes())
    records,original_bounds=flat[2],flat[3];del flat;gc.collect()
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
    def image(path):
        palette=read('walk_palette',16);scanrows=read('walk_scanrows',387);commands=[]
        for y in range(118):
            entry=scanrows[y*3:y*3+3];address=(entry[0]<<16)+int.from_bytes(entry[1:],'big')
            commands.append(f'READ_MEM SPIRAM {address} 80')
        pixels=[]
        for first in range(0,len(commands),8):
            for response in api.commands(commands[first:first+8]):
                for b in response['values']:pixels.extend((b>>4,b&15))
        picture=Image.new('P',(160,118));picture.putdata(pixels);colors=[]
        for p in palette:colors.extend(((p&7)*255//7,((p>>3)&7)*255//7,(p>>6)*85))
        picture.putpalette(colors+[0]*(768-len(colors)));picture.convert('RGB').save(path)
    def check_bounds(port,identity,g):
        pose=int.from_bytes(read('cached_ids',4)[port*2:port*2+2],'little')
        descriptor=records[pose*14:pose*14+14]
        height=descriptor[4];flip=bool(g[port*10+4])^bool(descriptor[7]&8)
        start=int.from_bytes(descriptor[12:14],'little')*16+(((height+7)//8)*16 if flip else 0)
        expected=bytes(original_bounds[identity][start:start+height*2])
        actual=api.memory('SRAM',symbols['bounds']+1024+port*256,height*2)
        assert actual==expected,(identity,port,pose,'Decoded live bounds differ')
        return height
    scene(2);tap(0,128);tap(0,8);scene(1);api.command('STACK_PROBE CLEAR')
    selected=set(map(int,os.environ.get('SAMSHO4_SYSTEM_FIGHTERS',','.join(map(str,range(13)))).split(',')))
    cases=[];sync=[];bounds_rows=0
    for identity,(name,_) in enumerate(ROSTER):
        if identity not in selected:continue
        write('game_player',[identity]);write('game_opponent',[identity]);tap(0,256);tap(1,256);scene(0)
        for label,reference in proof[name].items():
            kind=reference['kind']
            for port in (0,1):
                for face in (0,1):
                    for guard in ((0,1,2) if port==face==0 else (0,)):
                        api.command('SET_INPUT 0 0 4');api.command('SET_INPUT 1 0 4');api.frames(6)
                        tap(0,8);write('game_prefight',[0,0]);api.frames(8)
                        api.command(f'RUN_TO {symbols["scene_poses_done"]//2}');api.wait()
                        x=160 if face else 80;target=x+(-18 if face else 18)
                        write('game',[x,0],port*10);write('game',[target,0],(port^1)*10)
                        # Position injection can happen between foreground
                        # updates. Let facing and push boxes settle before
                        # changing physical pad directions.
                        api.frames(3)
                        assert read('game',20)[port*10+4]==face,(name,kind,port,face,'Unsettled facing')
                        forward=64 if face else 128;back=forward^64^128
                        held=forward|(32 if guard==2 else 0) if guard else 0
                        api.command(f'SET_INPUT {port^1} {held} 600')
                        direction=forward if kind==1 else (32|back) if kind==2 else (32|forward) if kind==3 else 0
                        trace=SyncTrace(api) if not port and not face and not guard and kind==0 else None
                        damage=[252];special=False;cast=False;fall=False;poses=set();captured=False
                        def sample():
                            nonlocal special,cast,fall,bounds_rows,captured
                            g=read('game',20);hp=g[(port^1)*10+5]
                            if damage[-1]!=hp:damage.append(hp)
                            if g[port*10+2]==9:
                                actual_clip=read('ss4',106)[port*53+45]
                                assert actual_clip==reference['clip'],(name,label,port,face,'Wrong action',actual_clip,reference['clip'])
                                special=True
                            fall|=g[(port^1)*10+2] in (14,15,16)
                            active=read('spiram_adpcm_sfx_active',2)
                            cast|=bool(active[port] and read('audio_sfx_current',2)[port]==sounds['common']['ACTION_CAST0']+port)
                            pose=int.from_bytes(read('cached_ids',4)[port*2:port*2+2],'little')
                            if not poses and g[port*10+2]==9:
                                # RUN_FRAMES can pause inside the interruptible
                                # bounds decoder. Observe its completed pose,
                                # rather than an in-progress staging buffer.
                                api.command(f'RUN_TO {symbols["scene_poses_done"]//2}');api.wait()
                                if trace:trace.drain()
                                g=read('game',20)
                                bounds_rows+=check_bounds(port,identity,g);poses.add(pose)
                            if not captured and port==face==guard==0 and kind==0 and g[port*10+6]>10:
                                image(checks.OUT/(name+'-overhead.png'));captured=True
                            return g
                        api.command(f'SET_INPUT {port} {direction} 3');trace.frames(3) if trace else api.frames(3)
                        api.command(f'SET_INPUT {port} {direction|(1 if kind else 768)} 3')
                        for _ in range(3):trace.frames(1) if trace else api.frames(1);sample()
                        for field in range(0,400,4):
                            trace.frames(4) if trace else api.frames(4);g=sample()
                            if field>180 and g[port*10+2]==0 and g[(port^1)*10+2] in (0,1,10):break
                        expected=reference['damage'] if not guard else reference['standing_guard_damage'] if guard==1 else reference['crouching_guard_damage']
                        assert special and cast and 252-damage[-1]==expected,(name,label,port,face,guard,damage,expected)
                        if expected:assert len(damage)-1==len(reference['raw']), (name,label,damage)
                        assert read('walk_missed')==b'\0' and read('audio_sfx_underruns',2)==b'\0\0' and read('audio_music_underruns')==b'\0'
                        if trace:sync.append(trace.report(minimum_fields=180))
                        case=dict(fighter=name,kind=kind,port=port,face=face,guard=guard,damage=expected,hits=len(damage)-1,fall=fall)
                        cases.append(case);print('Verified AVR system',case,flush=True)
        tap(0,4);scene(1)
    stack=api.command('STACK_PROBE');stack['gap_bytes']=stack['minimum_sp']+1-(symbols['__bss_end']&65535)
    assert stack['gap_bytes']>=32,stack
    return dict(passed=True,cases=cases,verified_bounds_rows=bounds_rows,sync=sync,stack=stack,hardware_tested=False)

if __name__=='__main__':
    checks.exercise=exercise;checks.main(os.environ.get('SAMSHO4_SYSTEM_REPORT','system-avr-checks.json'))
