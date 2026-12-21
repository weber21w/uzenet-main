"""Exercise ordinary rewards through the AVR gameplay and HUD paths."""
import json
from test_scanout import symbols

def check(api,out):
    s=symbols('combat')
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v,offset=0):api.command(f'WRITE_MEM SRAM {s[n]+offset} '+' '.join(map(str,v)))
    def press(mask,n=1,wait=3):api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+wait)
    def enemy_drop(tick,hp):
        write('physics',[0]*80);write('entity_count',[1]);write('attack',[0]);write('invincible',[255])
        write('actors',[64,56,3,hp,0,0,80,56,0,1,25,32]);press(0)
        write('opening_tick',tick.to_bytes(2,'little'));press(256,1,2)
        assert api.memory('SRAM',s['actors']+9,2)==bytes([0,254]),dict(actor=list(api.memory('SRAM',s['actors'],12)),attack=read('attack'),tick=read('opening_tick',2))
        press(0,1,36)
        return api.memory('SRAM',s['actors']+10,1)[0]
    write('wallets',[0,0],read('selection')*2)
    assert enemy_drop(39,3)==252,'Enemy did not leave a rupee'
    api.screenshot(out/'rupee-drop.bmp')
    write('actors',[80,56]);press(0)
    assert read('wallets',2)==1 and api.memory('SRAM',s['actors']+10,1)==b'\0'
    press(0);assert read('wallets',2)==1,'Pickup rewarded twice'
    assert enemy_drop(40,3)==253,'Enemy did not leave a heart'
    api.screenshot(out/'heart-drop.bmp')
    write('actors',[80,56]);press(0)
    assert api.memory('SRAM',s['actors']+3,1)==b'\5','Heart must restore one full heart'
    # Health and currency saturate at their display limits.
    write('actors',[64,56,3,5,0,0,80,56,0,0,253,100]);write('entity_count',[1])
    write('actors',[80,56]);press(0);assert api.memory('SRAM',s['actors']+3,1)==b'\6'
    write('wallets',[231,3],read('selection')*2)
    write('actors',[80,56,0,0,252,100],6);press(0);assert read('wallets',2)==999
    # Expired pickups vanish without granting anything.
    write('actors',[32,32,3,6,0,0,80,56,0,0,252,1]);write('opening_tick',[3,0]);press(0)
    assert api.memory('SRAM',s['actors']+10,1)==b'\0' and read('wallets',2)==999
    # A Moblin cannot replace an uncollected reward with its arrow.
    write('actors',[32,32,3,6,0,0,96,56,0,2,11,0,80,56,0,0,252,100])
    write('entity_count',[2]);write('opening_tick',[127,0]);press(0)
    assert api.memory('SRAM',s['actors']+16,1)==b'\xfc'
    # A cut bush can allocate a delayed reward even in a room without enemies.
    write('entity_count',[0]);write('actors',[64,56,3,6,0,0]);write('attack',[0]);press(0)
    api.command('WRITE_MEM SPIRAM 18570 32') # cuttable object 45
    write('opening_tick',[39,0]);press(256,1,2)
    assert read('entity_count')==1 and api.memory('SRAM',s['actors']+10,1)==b'\xfb'
    press(0,1,36);assert api.memory('SRAM',s['actors']+10,1)==b'\xfc'
    # Generated audio includes both original pickup requests, and returns to music.
    effects=json.loads((out/'sfx.json').read_text())
    assert {'RUPEE','HEART'}<=set(e['name'] for e in effects)
    api.frames(120);assert read('GbAudioOverrideMask')==0
    assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
    result=dict(passed=True,enemy_rupees=True,enemy_hearts=True,health_cap=6,wallet_cap=999,
                no_double_collect=True,expiry=True,arrow_preserves_drop=True,bush_reward=True,pickup_audio=True)
    (out/'pickup-results.json').write_text(json.dumps(result,indent=2));return result

