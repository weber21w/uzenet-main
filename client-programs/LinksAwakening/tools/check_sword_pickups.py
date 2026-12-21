"""Native local sword pickup reach, cooldown, hidden hearts and co-op locality."""
from test_scanout import symbols

def check(api,out,load,press,run_to):
    s=symbols('combat');report={}
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v,offset=0):api.command(f'WRITE_MEM SRAM {s[n]+offset} '+' '.join(map(str,v)))
    def frames(n):
        api.frames(n)
        assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
    load(0xc1);press(10)
    write('physics',[0]*80);api.command('WRITE_MEM SPIRAM 18570 '+' '.join(['0']*10))
    def fixture(kind,direction=3,distance=18,hp=2,delay=0):
        dx,dy=((0,1),(0,-1),(-1,0),(1,0))[direction]
        write('actors',[64,64,direction,hp,0,0,64+dx*distance,64+dy*distance,delay,0,kind,100])
        write('entity_count',[1]);write('attack',[0]);write('cut_time',[0]);write('previous_buttons',[0,0])
        write('link_ready',[0]);write('shield_use',[0]);write('invincible',[0])
        if kind==45:write('actors',[2],9) # Authored heart uses hp/frame for visibility.
    for kind in (252,253):
        for direction in range(4):
            fixture(kind,direction);money=read('wallets',2);frames(1)
            assert api.memory('SRAM',s['actors']+10,1)==bytes([kind]),'Body reach extended'
            press(256,1,2)
            assert api.memory('SRAM',s['actors']+10,1)==bytes([0]),(kind,direction)
            assert read('wallets',2)==money+(kind==252)
            assert api.memory('SRAM',s['actors']+3,1)==bytes([4 if kind==253 else 2])
            frames(4);assert read('wallets',2)==money+(kind==252),'Duplicate collection'
    report['all_four_blade_directions_rupees_hearts_and_single_collection']=True
    fixture(252,distance=24);press(256,1,2)
    assert api.memory('SRAM',s['actors']+10,1)==bytes([252]),'Sword reach too wide'
    fixture(252,delay=16);write('attack',[14]);frames(1)
    assert api.memory('SRAM',s['actors']+10,1)==bytes([252]),'Bounce grace skipped'
    frames(7);assert api.memory('SRAM',s['actors']+10,1)==bytes([0])
    fixture(253,hp=5);press(256,1,2)
    assert api.memory('SRAM',s['actors']+3,1)==bytes([6])
    fixture(252);slot=read('selection');api.command(f'WRITE_MEM SRAM {s["wallets"]+slot*2} 231 3')
    press(256,1,2);assert read('wallets',2)==999
    report['reach_bounce_grace_health_and_wallet_caps']=True
    fixture(45);write('actors',[0],11)
    cell=4*10+5;write('physics',[0x5c],cell)
    press(256,1,2);assert api.memory('SRAM',s['actors']+9,1)==bytes([2]),'Hidden heart collected'
    write('physics',[0],cell);frames(1)
    assert api.memory('SRAM',s['actors']+9,1)==bytes([0])
    assert api.memory('SRAM',s['actors']+3,1)==bytes([4])
    report['authored_heart_stays_hidden_until_vegetation_removed']=True
    fixture(252);write('link_peer',[read('world_room'),0,82,64,70]);write('link_ready',[1]);write('link_peer_age',[0])
    write('assist_pending',[1]);write('assist_x',[82]);write('assist_y',[64]);money=read('wallets',2);frames(1)
    assert read('wallets',2)==money and api.memory('SRAM',s['actors']+10,1)==bytes([252])
    fixture(58);write('actors',[2],9);press(256,1,2)
    assert api.memory('SRAM',s['actors']+9,1)==bytes([2]),'Sword collected a key item'
    report['peer_sword_does_not_claim_personal_loot']=True
    report['key_item_collection_unchanged']=True
    api.screenshot(out/'sword-pickups.bmp');return report
