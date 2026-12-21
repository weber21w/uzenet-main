"""Real pad melee and tornadoes against downed, getting-up and turning actors."""
import json,re
import check_samsho4 as checks
from samsho4_sync import SyncTrace

def exercise(api,symbols):
    heal=json.loads((checks.OUT/'healing-reference.json').read_text())['haohmaru'];recovery=json.loads((checks.OUT/'recovery-reference.json').read_text())['haohmaru']
    layout=json.loads(__import__('subprocess').check_output([str(checks.OUT/'test-healing'),'layout'],text=True))
    text=(checks.OUT/'samsho4_combat_offset.h').read_text();header=(checks.OUT/'samsho4_combat_data.h').read_text()
    def define(n):return int(re.search(r'#define '+n+r' (\d+)',text)[1])
    turn=json.loads(re.search(r'ss4_heal_turn\[\] FLASH=(.*?);',header)[1].replace('{','[').replace('}',']'))[0]
    def read(n,size=1):return api.memory('SRAM',symbols[n],size)
    def write(n,data,off=0):api.command(f'WRITE_MEM SRAM {(symbols[n]&4095)+off} '+' '.join(map(str,data)))
    def pad(port,key,n=4):api.command(f'SET_INPUT {port} {key} {n}');api.frames(n)
    def tap(port,key):pad(port,0,5);pad(port,key,4);api.frames(4)
    def scene(menu):
        for _ in range(1000):
            api.frames(10)
            if read('game_menu')==bytes([menu]) and read('walk_ready')==b'\1' and read('walk_error')==b'\0':return
        raise AssertionError(('Scene timeout',menu))
    def playback(clip):
        base=define('SS4_COMBAT_OFFSET')+define('SS4_COMBAT_STRIDE');desc=api.memory('SPIRAM',base+clip*define('SS4_DIRECTORY_BYTES'),define('SS4_DIRECTORY_BYTES'));offset=int.from_bytes(desc[:3],'little');n=desc[3];h=api.memory('SPIRAM',base+offset,8);count=h[5]&7;b=api.memory('SPIRAM',base+define('SS4_BOX_POOL_OFFSET')+int.from_bytes(h[6:8],'little'),count*5)
        return h[:6]+b+bytes(35-len(b))+(base+offset+8).to_bytes(4,'little')+bytes((clip,n-1,h[0],0,0,0,0,0))
    scene(2);tap(0,128);tap(0,8);scene(1);write('game_player',[0]);write('game_opponent',[0]);tap(0,256);tap(1,256);scene(0);api.command('STACK_PROBE CLEAR');cases=[];sync=[]
    for projectile in range(2):
        for kind,clip,state in ((0,recovery[0][3]['clip'],15),(1,recovery[0][0]['clip'],16),(2,heal[0]['clip'],16),(3,turn,16)):
            pad(0,0);pad(1,0);tap(0,8);write('game_prefight',[0,0]);api.frames(8)
            if projectile:
                # Cast using the pad, then introduce the recovering target
                # after the real projectile exists; the cast itself is 23 fields.
                for key in (32,160):pad(0,key,2)
                pad(0,130,4)
                for _ in range(50):
                    api.frames(1)
                    if api.memory('SRAM',symbols['game']+layout['projectile']+2,1)==b'\1':break
                else:raise AssertionError('Tornado did not spawn')
            api.command(f'RUN_TO {symbols["scene_poses_done"]//2}');api.wait()
            target=168
            if projectile:target=int.from_bytes(api.memory('SRAM',symbols['game']+layout['projectile'],2),'little')//2+14
            else:write('game',[150,0,0,0,0,252,0,0,0,0])
            write('game',list(target.to_bytes(2,'little'))+[state,0,1,252,0,0,0,0],10)
            write('ss4',playback(clip),53);write('game',[1],layout['reaction']+layout['reaction_size']+layout['forced'])
            for key in ('hit_age','air_guard','pending'):write('game',[0,0],layout[key])
            trace=SyncTrace(api);damage=0;contact=None;seen=False
            if not projectile:api.command('SET_INPUT 0 2 4')
            for field in range(23):
                trace.frames(1);g=read('game',20);seen|=g[12]==state
                if g[15]<252 and contact is None:contact=field;damage=252-g[15]
            assert bool(damage)==(kind==3),(projectile,kind,damage,contact)
            assert kind!=3 or contact<21,(projectile,kind,contact)
            assert read('walk_error')==b'\0' and read('walk_missed')==b'\0'
            assert read('audio_music_underruns')==b'\0' and read('audio_sfx_underruns',2)==b'\0\0'
            sync.append(trace.report(minimum_fields=20));case=dict(projectile=projectile,kind=kind,damage=damage,contact=contact);cases.append(case);print('Verified AVR recovery contact',case,flush=True)
    stack=api.command('STACK_PROBE');stack['gap_bytes']=stack['minimum_sp']+1-(symbols['__bss_end']&65535);assert stack['gap_bytes']>=32,stack
    return dict(passed=True,cases=cases,sync=sync,stack=stack,hardware_tested=False)
if __name__=='__main__':checks.exercise=exercise;checks.main('recovery-contact-avr-checks.json')
