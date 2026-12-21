"""Isolate boss selection and SINGLE transitions with scene diagnostics."""
import check_samsho4 as checks

def exercise(api,symbols):
    def read(name,size=1):return api.memory('SRAM',symbols[name],size)
    def write(name,values,offset=0):api.command(f'WRITE_MEM SRAM {(symbols[name]&4095)+offset} '+ ' '.join(map(str,values)))
    def pad(port,mask,fields):api.command(f'SET_INPUT {port} {mask} {fields}')
    def tap(port,mask):pad(port,0,3);api.frames(4);pad(port,mask,3);api.frames(8)
    def state():
        return {n:list(read(n,k)) for n,k in [('game_menu',1),('game_mode',1),('game_player',1),('game_opponent',1),('ss4_single_battle',1),('game_prefight',2),('game_fight_voice',1),('walk_ready',1),('walk_error',1),('loaded_stage',1),('audio_sfx_current',2),('spiram_adpcm_sfx_active',2),('game',29)]}
    def scene(menu):
        for _ in range(125):
            api.frames(40)
            assert read('walk_error')[0] in (0,254,255),state()
            if read('walk_error')==b'\0' and read('walk_ready')==b'\1' and read('game_menu')==bytes([menu]):
                if menu==0 and int.from_bytes(read('game_prefight',2),'little')>=48:continue
                print('Scene ready',menu,state(),flush=True);return
        api.screenshot(checks.OUT/'boss-route-timeout.png')
        raise AssertionError(('Scene timeout',menu,state()))
    def fighter(i):
        g=read('game',20)[i*10:i*10+10]
        return (int.from_bytes(g[:2],'little',signed=True),g[2],g[5],g[6])
    def seed(i,x):write('game',[x,0],i*10)
    def reset(port):pad(port,0,3);api.frames(4);tap(port,8);api.frames(5)
    scene(2);tap(0,128);tap(0,0);tap(0,8);scene(1)
    tap(0,0);tap(0,256);tap(1,256);scene(0)
    return dict(passed=True,boss_routes=checks.exercise_playable_bosses(api,symbols,read,tap,scene,fighter,seed,reset))

if __name__=='__main__':checks.exercise=exercise;checks.main('boss-route-checks.json')
