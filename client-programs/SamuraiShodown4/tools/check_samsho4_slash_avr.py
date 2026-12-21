"""Exercise new specials through physical controller inputs in native CUzeBox."""
import json
import os
from PIL import Image

import check_samsho4 as checks
from samsho4_sync import SyncTrace


def exercise(api,symbols):
    preview=os.environ.get('SAMSHO4_SLASH_PREVIEW')=='1'
    proof=json.loads((checks.OUT/'special-reference.json').read_text())
    def read(name,n=1):return api.memory('SRAM',symbols[name],n)
    def write(name,data,offset=0):
        api.command(f'WRITE_MEM SRAM {(symbols[name]&4095)+offset} '+' '.join(map(str,data)))
    def tap(port,button):
        api.command(f'SET_INPUT {port} 0 4');api.frames(5)
        api.command(f'SET_INPUT {port} {button} 4');api.frames(8)
    def scene(menu):
        for _ in range(1000):
            api.frames(10)
            if read('game_menu')==bytes([menu]) and read('walk_ready')==b'\1' and read('walk_error')==b'\0':return
        raise AssertionError(('Scene timeout',menu))
    def screenshot(path):
        # The stack fixture's fast render path does not paint its host window.
        # Decode the actual displayed SPI framebuffer through the scanrow map.
        palette=read('walk_palette',16);scanrows=read('walk_scanrows',387)
        commands=[]
        for row in range(118):
            entry=scanrows[row*3:row*3+3]
            address=(entry[0]<<16)+int.from_bytes(entry[1:],'big')
            commands.append(f'READ_MEM SPIRAM {address} 80')
        pixels=[]
        for start in range(0,len(commands),8):
            for response in api.commands(commands[start:start+8]):
                for value in response['values']:pixels.extend((value>>4,value&15))
        image=Image.new('P',(160,118));image.putdata(pixels)
        colors=[]
        for value in palette:colors.extend(((value&7)*255//7,((value>>3)&7)*255//7,(value>>6)*85))
        image.putpalette(colors+[0]*(768-len(colors)));image.convert('RGB').save(path)
    scene(2);tap(0,128);tap(0,8);scene(1)
    api.command('STACK_PROBE CLEAR')
    cases=[];sync=[]
    for fighter,name,move in ((7,'shizumaru','baiuensatsujin'),(8,'charlotte','power_gradation'),(9,'gaira','kachiage'),(12,'zankuro','break_down_slash'),(12,'zankuro','fists_of_the_lawless')):
        if 'SAMSHO4_SLASH_FIGHTERS' in os.environ and fighter not in map(int,os.environ['SAMSHO4_SLASH_FIGHTERS'].split(',')):continue
        write('game_player',[fighter]);write('game_opponent',[fighter])
        tap(0,256);tap(1,256);scene(0)
        for port in ((0,) if preview else (0,1)):
            for face in ((0,) if preview else (0,1)):
                choices=((3,1),) if move=='fists_of_the_lawless' else ((2,256),) if preview else enumerate((2,512,256))
                for strength,button in choices:
                    expected=proof[name][move+'_'+('A' if fighter==9 else 'ABCD'[strength])]
                    api.command('SET_INPUT 0 0 4');api.command('SET_INPUT 1 0 4');api.frames(6)
                    tap(0,8);write('game_prefight',[0,0]);api.frames(8)
                    x=face and 160 or 80;victim=x+(-18 if face else 18)
                    write('game',[x,0],port*10);write('game',[victim,0],(port^1)*10)
                    forward=64 if face else 128
                    trace=SyncTrace(api) if not preview and strength>=2 and port==0 and face==0 else None
                    damage=[];fall=False;special=False;cast=False;captured=False
                    def sample():
                        nonlocal fall,special,cast,captured
                        g=read('game',20)
                        hp=g[(port^1)*10+5]
                        if not damage or damage[-1]!=hp:damage.append(hp)
                        special|=g[port*10+2]==9
                        fall|=g[(port^1)*10+2] in (14,15,16)
                        cast|=bool(read('spiram_adpcm_sfx_active',2)[port])
                        if strength>=2 and port==0 and face==0 and not captured and max(g[6],g[16])>10:
                            screenshot(checks.OUT/(name+('-lawless' if strength==3 else '')+'-special.png'));captured=True
                        return g
                    motion=(32,32|forward,forward|button) if strength==3 else (forward,32,32|forward|button)
                    for mask in motion:
                        api.command(f'SET_INPUT {port} {mask} 4')
                        for _ in range(4):
                            trace.frames(1) if trace else api.frames(1);sample()
                    for field in range(360):
                        trace.frames(1) if trace else api.frames(1)
                        g=sample()
                        if field>180 and g[port*10+2]==g[(port^1)*10+2]==0:break
                    assert special and cast and fall,(name,port,face,strength,damage)
                    assert 252-damage[-1]==expected['damage'] and len(damage)-1==len(expected['raw']),(name,port,face,strength,damage,expected)
                    assert read('walk_error')==b'\0'
                    assert read('audio_sfx_underruns',2)==b'\0\0' and read('audio_music_underruns')==b'\0'
                    if trace:sync.append(trace.report(minimum_fields=180))
                    case=dict(fighter=name,move=move,port=port,face=face,strength='ABCD'[strength],damage=252-damage[-1],hits=len(damage)-1)
                    cases.append(case);print('Verified AVR Slash',case,flush=True)
        tap(0,4);scene(1)
    stack=api.command('STACK_PROBE');stack['gap_bytes']=stack['minimum_sp']+1-(symbols['__bss_end']&65535)
    assert stack['gap_bytes']>=32,stack
    return dict(passed=True,cases=cases,sync=sync,stack=stack,hardware_tested=False)


if __name__=='__main__':
    checks.exercise=exercise
    checks.main(os.environ.get('SAMSHO4_SLASH_REPORT','slash-preview-checks.json' if os.environ.get('SAMSHO4_SLASH_PREVIEW')=='1' else 'slash-avr-checks.json'))
