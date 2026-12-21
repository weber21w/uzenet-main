"""Physical QCB inputs, live/crossed targets and HSYNC in the packed AVR build."""
import json
import re
import os
from PIL import Image
import check_samsho4 as checks
from samsho4_sync import SyncTrace


def exercise(api,symbols):
    preview=os.environ.get('SAMSHO4_TELEPORT_PREVIEW')=='1'
    camera_limit=int(re.search(r'#define SS4_CAMERA_LIMIT (\d+)',(checks.OUT/'samsho4_frontend.h').read_text())[1])
    arena_right=128+camera_limit
    def read(name,n=1):return api.memory('SRAM',symbols[name],n)
    def write(name,data,offset=0):api.command(f'WRITE_MEM SRAM {(symbols[name]&4095)+offset} '+' '.join(map(str,data)))
    def tap(port,mask):
        api.command(f'SET_INPUT {port} 0 4');api.frames(5)
        api.command(f'SET_INPUT {port} {mask} 4');api.frames(8)
    def scene(menu):
        for _ in range(1000):
            api.frames(10)
            if read('walk_ready')==b'\1' and read('walk_error')==b'\0' and read('game_menu')==bytes([menu]):return
        raise AssertionError(('Scene timeout',menu))
    def coordinate(g,slot):return int.from_bytes(g[slot*10:slot*10+2],'little',signed=True)
    def tick():return int.from_bytes(read('game',22)[20:22],'little')
    def picture(path):
        palette=read('walk_palette',16);scanrows=read('walk_scanrows',387);commands=[];pixels=[]
        for row in range(118):
            entry=scanrows[row*3:row*3+3];address=(entry[0]<<16)+int.from_bytes(entry[1:],'big')
            commands.append(f'READ_MEM SPIRAM {address} 80')
        for start in range(0,len(commands),8):
            for response in api.commands(commands[start:start+8]):
                for value in response['values']:pixels.extend((value>>4,value&15))
        colors=[]
        for value in palette:colors.extend(((value&7)*255//7,((value>>3)&7)*255//7,(value>>6)*85))
        frame=Image.new('P',(160,118));frame.putdata(pixels);frame.putpalette(colors+[0]*(768-len(colors)))
        frame.convert('RGB').save(path)
    scene(2);tap(0,128);tap(0,8);scene(1)
    write('game_player',[4]);write('game_opponent',[4]);tap(0,256);tap(1,256);scene(0)
    api.command('STACK_PROBE CLEAR');cases=[];sync=[]
    for slot in ((0,) if preview else (0,1)):
        for face in ((0,) if preview else (0,1)):
            for strength,button in (((2,256),) if preview else enumerate((2,512,256))):
                for moving in ((0,) if preview else (0,1,2)):
                    api.command('SET_INPUT 0 0 4');api.command('SET_INPUT 1 0 4');api.frames(6)
                    tap(0,8);write('game_prefight',[0,0]);api.frames(8)
                    x=240 if face else 80;write('game',[x,0],slot*10);write('game',[160,0],(slot^1)*10)
                    away=128 if face else 64
                    for mask in (32,32|away):
                        api.command(f'SET_INPUT {slot} {mask} 4');api.frames(4)
                    api.command(f'SET_INPUT {slot} {away|button} 1')
                    start=None
                    for _ in range(16):
                        api.frames(1)
                        if read('game',20)[slot*10+2]==9:start=tick();break
                    assert start is not None
                    trace=SyncTrace(api) if slot==0 and face==0 and moving==0 else None
                    seen_warp=False;shifted=False;hidden=0;expected_face=face;previous=0
                    pictures=set()
                    for _ in range(150):
                        age=(tick()-start)&65535
                        if preview:
                            for at in (8,24,46):
                                if age>=at and at not in pictures:
                                    picture(checks.OUT/f'sogetsu-teleport-{at}.png');pictures.add(at)
                        if moving and age>=23 and not shifted:
                            target=160+((120 if face else -120) if moving==2 else (-40 if face else 40))
                            write('game',[target&255,target>>8],(slot^1)*10);shifted=True
                        if age<31:
                            g=read('game',20);expected_face=(coordinate(g,slot)>coordinate(g,slot^1))^(strength==2)
                        trace.frames(1) if trace else api.frames(1)
                        g=read('game',20);p=read('ss4',106)[slot*53:slot*53+53]
                        age=(tick()-start)&65535
                        if g[slot*10+2]==9 and not p[5]&7:hidden+=1
                        if g[slot*10+2]==9 and p[5]&128 and not seen_warp:
                            distance=255 if strength==0 else 32
                            fixed=coordinate(g,slot^1)*2+read('ss4',106)[(slot^1)*53+49]+(distance if expected_face else -distance)
                            expected=max(0,min(arena_right,fixed>>1))
                            assert coordinate(g,slot)==expected and g[slot*10+4]==expected_face,(slot,face,strength,moving,age,g.hex(),expected)
                            seen_warp=True
                        if age>90:break
                        previous=age
                    assert seen_warp and hidden and g[slot*10+2]==0 and g[slot*10+5]==g[(slot^1)*10+5]==252
                    assert read('walk_error')==b'\0' and read('audio_sfx_underruns',2)==b'\0\0' and read('audio_music_underruns')==b'\0'
                    if trace:sync.append(trace.report(minimum_fields=60))
                    row=dict(slot=slot,face=face,strength='ABC'[strength],moving=moving,hidden_fields=hidden)
                    cases.append(row);print('Verified AVR teleport',row,flush=True)
    stack=api.command('STACK_PROBE');stack['gap_bytes']=stack['minimum_sp']+1-(symbols['__bss_end']&65535)
    assert stack['gap_bytes']>=32,stack
    return dict(passed=True,cases=cases,sync=sync,stack=stack,hardware_tested=False)


if __name__=='__main__':
    checks.exercise=exercise;checks.main('teleport-preview-checks.json' if os.environ.get('SAMSHO4_TELEPORT_PREVIEW')=='1' else 'teleport-avr-checks.json')
