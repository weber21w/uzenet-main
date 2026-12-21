"""Exercise downed healing, original life-up art and scanout on the AVR ROM."""
import json,os,subprocess,re
import check_samsho4 as checks
from build_samsho4 import ROSTER
from samsho4_sync import SyncTrace

def exercise(api,symbols):
    ref=json.loads((checks.OUT/'healing-reference.json').read_text());recovery=json.loads((checks.OUT/'recovery-reference.json').read_text())
    layout=json.loads(subprocess.check_output([str(checks.OUT/'test-healing'),'layout'],text=True))
    offsets=(checks.OUT/'samsho4_combat_offset.h').read_text()
    def define(n):return int(re.search(r'#define '+n+r' (\d+)',offsets)[1])
    bank,stride=define('SS4_COMBAT_OFFSET'),define('SS4_COMBAT_STRIDE')
    def read(n,size=1):return api.memory('SRAM',symbols[n],size)
    def write(n,data,offset=0):api.command(f'WRITE_MEM SRAM {(symbols[n]&4095)+offset} '+' '.join(map(str,data)))
    def tap(port,key):
        api.command(f'SET_INPUT {port} 0 4');api.frames(5)
        api.command(f'SET_INPUT {port} {key} 4');api.frames(8)
    def scene(menu):
        for _ in range(1000):
            api.frames(10)
            if read('game_menu')==bytes([menu]) and read('walk_ready')==b'\1' and read('walk_error')==b'\0':return
        raise AssertionError(('Scene timeout',menu))
    def image(path):
        from PIL import Image
        palette=read('walk_palette',16);rows=read('walk_scanrows',387);commands=[]
        for y in range(118):
            row=rows[y*3:y*3+3];address=(row[0]<<16)+int.from_bytes(row[1:],'big')
            commands.append(f'READ_MEM SPIRAM {address} 80')
        pixels=[]
        for i in range(0,len(commands),8):
            for r in api.commands(commands[i:i+8]):
                for b in r['values']:pixels.extend((b>>4,b&15))
        pic=Image.new('P',(160,118));pic.putdata(pixels);colors=[]
        for b in palette:colors.extend(((b&7)*255//7,((b>>3)&7)*255//7,(b>>6)*85))
        pic.putpalette(colors+[0]*(768-len(colors)));pic.convert('RGB').resize((640,472),Image.Resampling.NEAREST).save(path)
        assert pixels.count(15)>0,'Original green life-up pixels were not composed'
    def playback(port,clip):
        base=bank+stride*port;desc=api.memory('SPIRAM',base+clip*define('SS4_DIRECTORY_BYTES'),define('SS4_DIRECTORY_BYTES'));offset=int.from_bytes(desc[:3],'little');n=desc[3]
        header=api.memory('SPIRAM',base+offset,8);count=header[5]&7;boxes=api.memory('SPIRAM',base+define('SS4_BOX_POOL_OFFSET')+int.from_bytes(header[6:8],'little'),count*5)
        return header[:6]+boxes+bytes(35-len(boxes))+(base+offset+8).to_bytes(4,'little')+bytes((clip,n-1,header[0],0,0,0,0,0))
    scene(2);tap(0,128);tap(0,8);scene(1);api.command('STACK_PROBE CLEAR');cases=[];sync=[]
    selected=set(map(int,os.environ.get('SAMSHO4_HEAL_FIGHTERS',','.join(map(str,range(13)))).split(',')))
    for identity,(name,_) in enumerate(ROSTER):
        if identity not in selected:continue
        write('game_player',[identity]);write('game_opponent',[identity]);tap(0,256);tap(1,256);scene(0)
        for side in range(2):
            for mode in range(3):
                port=(identity+side+mode)&1;face=(identity+mode)&1
                api.command('SET_INPUT 0 0 4');api.command('SET_INPUT 1 0 4');api.frames(6)
                tap(0,8);write('game_prefight',[0,0]);api.frames(8)
                api.command(f'RUN_TO {symbols["scene_poses_done"]//2}');api.wait()
                write('ss4',playback(port,recovery[name][side][3]['clip']),port*53)
                for lane in range(2):
                    x=160 if lane==port else 90 if face else 230
                    write('game',list(x.to_bytes(2,'little'))+[15 if lane==port else 0,0,face if lane==port else face^1,219 if lane==port else 252,0,0,0,0],lane*10)
                write('game',[face],layout['reaction']+port*layout['reaction_size']+layout['forced'])
                for n in ('hit_age','air_guard','pending'):write('game',[0,0],layout[n])
                trace=SyncTrace(api) if mode==2 else None
                ages=[];health=[219];first=None;last_age=0;life=False;rise=False;finished=False;max_life=0;screenshot=False
                for field in range(180):
                    trace.frames(1) if trace else api.frames(1)
                    g=read('game',20);state=g[port*10+2];age=g[port*10+3];hp=g[port*10+5]
                    if hp!=health[-1]:health.append(hp)
                    visual=api.memory('SRAM',symbols['game']+layout['visual']+port*5,5)
                    life|=bool(visual[4]);max_life=max(max_life,visual[4])
                    if visual[4]:assert read('walk_palette',16)[15]==56,(name,'Missing original life-up green')
                    if not screenshot and identity in (0,12) and side==0 and mode==2 and 10<=visual[4]<=20:
                        api.command(f'RUN_TO {symbols["scene_poses_done"]//2}');api.wait()
                        if trace:trace.drain()
                        image(checks.OUT/f'healing-{name}.png');screenshot=True
                    if state==15:
                        last_age=age
                        if age>=5:
                            if first is None:first=age
                            key=32 if mode==0 else 34 if mode==1 or (age+1)%2==0 else 32
                            api.command(f'SET_INPUT {port} {key} 4')
                    elif state==16:
                        p=read('ss4',106)[port*53:(port+1)*53];wanted=ref[name][side]['clip'] if mode else recovery[name][side][0]['clip']
                        assert p[45]==wanted,(name,side,mode,'Wrong get-up',p[45],wanted)
                        rise=True
                        # Do not hold down through the subsequent turn/idle.
                        api.command(f'SET_INPUT {port} 0 4')
                    elif rise and state==0:finished=True;break
                expected=0 if mode==0 else 1 if mode==1 else 14
                assert rise and finished and health[-1]-219==expected,(name,side,mode,health,first,last_age,state)
                assert life==bool(mode) and (not mode or max_life>=29),(name,'Life-up playback',life,max_life)
                assert read('walk_error')==b'\0' and read('walk_missed')==b'\0'
                assert read('audio_music_underruns')==b'\0' and read('audio_sfx_underruns',2)==b'\0\0'
                if trace:sync.append(trace.report(minimum_fields=20))
                case=dict(fighter=name,side=side,mode=mode,port=port,face=face,healed_points=expected,heals=len(health)-1,elapsed=field+1,max_effect_life=max_life);cases.append(case);print('Verified AVR healing',case,flush=True)
        tap(0,4);scene(1)
    stack=api.command('STACK_PROBE');stack['gap_bytes']=stack['minimum_sp']+1-(symbols['__bss_end']&65535);assert stack['gap_bytes']>=32,stack
    return dict(passed=True,cases=cases,sync=sync,stack=stack,hardware_tested=False)
if __name__=='__main__':checks.exercise=exercise;checks.main(os.environ.get('SAMSHO4_HEAL_REPORT','healing-avr-checks.json'))
