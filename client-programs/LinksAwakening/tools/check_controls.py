"""Real low-byte input: sword, shield, powder, movement and cable shortcuts."""
from test_scanout import symbols

def check(api,out,load,press,run_to):
    s=symbols('combat');report={};previous=api.pad8;nes=api.pad8_nes
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,data):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,data)))
    def frames(n):
        api.frames(n)
        assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
    def physical(mask,n=2,wait=4):
        if nes:mask=(mask&~3)|((mask&1)<<1)|((mask&2)>>1)
        api.command(f'SET_INPUT 0 {mask} {n}');frames(n+wait)
    try:
        api.pad8=False;write('entity_count',[0]);write('physics',[0]*80);write('actors',[64,64,3,6,0,0]);write('exploration',[0])
        for high in (256,512,1024,2048):
            write('attack',[0]);write('cut_time',[0]);physical(high)
            assert not read('attack') and not read('cut_time') and not read('previous_buttons',2),high
        report['later_snes_buttons_are_not_read']=True
        physical(2);assert read('attack')>0;frames(20);write('attack',[0])
        physical(1,n=4,wait=0);assert read('shield_use')==1;physical(0)
        for mask,axis,delta in ((128,0,1),(64,0,-1),(16,1,-1),(32,1,1)):
            write('actors',[64,64,3,6,0,0]);physical(mask,n=6)
            value=api.memory('SRAM',s['actors']+axis,1)[0]
            assert (value-64)*delta>0,(mask,value)
        report['physical_primary_secondary_and_all_four_directions']=True
        write('actors',[64,64,3,6,0,0]);write('attack',[0]);write('cut_time',[0])
        api.command('WRITE_MEM SPIRAM 102482 48 0 0 20 0 0');physical(9)
        assert read('cut_time')&128 and api.memory('SPIRAM',0x19055,1)==bytes([19]);frames(30)
        report['physical_start_secondary_casts_one_powder_charge']=True
        physical(8,n=2,wait=0);assert read('previous_buttons',2)==0
        physical(10);assert read('exploration')==1
        physical(8,n=2,wait=0);physical(10);assert read('exploration')==0
        report['held_start_modifier_then_primary_toggles_exploration_once']=True
        for mask,role in ((5,1),(6,2),(7,0)):
            physical(mask);assert read('link_role')==role,(mask,read('link_role'))
        report['physical_select_chords_select_cable_host_client_and_disconnect']=True
        write('attack',[0]);physical(0);api.command('SET_INPUT 1 2 8');frames(2)
        assert read('joypad1_status_lo')==0 and read('joypad2_status_lo')==2
        assert not read('attack'),'Second port leaked into local input'
        api.command('SET_INPUT 1 0 1');frames(2)
        report['second_port_is_independent']=True
        api.screenshot(out/'controls.bmp');return report
    finally:api.pad8=previous
