"""Native mode chooser/setup UI, not gameplay or board qualification."""
import hashlib,json
from check import Emulator,OUT,skip_presentation

def card(e):return 0 if e.read('wolf_scene')else e.api.memory('SRAM',e.sym['old_dirty'],1)[0]
def hud(e):return e.api.memory('SRAM',e.sym['wolf_hud1'if e.read('wolf_hud_front')else 'wolf_hud0'],84)
def press(e,port,button,fields=8):
    e.api.command(f'PACKET_INPUT {port} {button} 16');e.api.frames(fields)
    e.api.command(f'PACKET_INPUT {port} 0 16');e.api.frames(4)
def boot(e):
    for p in (0,1):e.api.command(f'PACKET_INPUT {p} OFF')
    e.api.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));e.api.frames(180)
    assert e.read('video_ready')and not e.read('wolf_error')and card(e)==0
def profile(e,row=0):
    page=hud(e);at=row*28;n=page[at+9]-1
    assert page[at+3:at+8]==bytes([29,26,15,15,14]),'Setup must label SPEED plainly'
    assert page[at+12:at+18]==bytes([40]*n+[37]*(6-n)),'Speed meter does not match value'
    return n
def bypass(e):
    e.api.command('PACKET_INPUT 0 512 16');e.api.frames(120)
    e.api.command('PACKET_INPUT 0 0 16');e.api.frames(4)
    assert e.read('wolf_scene')and not e.read('wolf_error')

def pads():
    e=Emulator(OUT/'mode-menu/pads');a=e.api
    try:
        boot(e)
        data=(OUT/'WOLF.DAT').read_bytes()
        assert b''.join(a.memory('SPIRAM',row*512,64)for row in range(112))==data[:7168]
        a.screenshot(e.folder/'title.png')
        press(e,0,32,40)
        assert a.memory('SRAM',e.sym['old_dirty']+1,1)==b'\1','Held Down repeated'
        press(e,0,8)
        assert card(e)==36 and e.read('wolf_players')==3
        assert hud(e)[0:2]==bytes([26,2])and hud(e)[28:30]==bytes([26,3])
        assert profile(e)==profile(e,1)==2
        press(e,0,256,30);assert profile(e)==3 and profile(e,1)==2
        press(e,1,256,30);assert profile(e)==profile(e,1)==3
        press(e,0,4);assert profile(e)==4 and profile(e,1)==3
        a.frames(2100);assert card(e)==36 and not e.read('wolf_ticks',2),'Setup auto-started'
        seen=[]
        for _ in range(6):
            press(e,0,256);seen.append(profile(e));assert profile(e,1)==3
        assert set(seen)==set(range(1,7)) and profile(e)==4
        a.screenshot(e.folder/'local-2p-setup.png')
        press(e,1,8,40);assert card(e)==1 and e.read('wolf_players')==3
        a.frames(20);assert card(e)==1,'Held confirmation skipped intro'
        bypass(e);assert e.read('wolf_players')==3
        boot(e);press(e,0,8)
        assert card(e)==36 and e.read('wolf_players')==1 and not any(hud(e)[28:56])
        speed=e.read('wolf_aim_speed');press(e,1,256);press(e,1,4)
        assert e.read('wolf_aim_speed')==speed,'Inactive player changed speed'
        a.screenshot(e.folder/'local-1p-setup.png')
        press(e,0,8);bypass(e);press(e,1,8)
        assert e.read('wolf_players')==1,'LOCAL 1P silently joined another player'
        boot(e);press(e,0,32);press(e,0,32);press(e,0,8)
        assert card(e)==36 and e.read('wolf_net_state')==0
        assert a.memory('SRAM',e.sym['old_dirty']+1,1)==bytes([33])
        press(e,0,256);assert profile(e)==3
        a.screenshot(e.folder/'uzenet-setup.png')
        press(e,0,8);assert card(e)in(33,34)and e.read('wolf_net_state')!=0
        return {'all_six_settings':True,'original_port_default_unchanged':True,'three_modes':True,'pad_navigation_and_hold_edges':True,'explicit_local_2p':True,
                'local_1p_does_not_join':True,'separate_profiles':True,'setup_does_not_auto_start':True,
                'uzenet_setup_precedes_connection':True}
    finally:e.close()

def mouse(port,mode):
    e=Emulator(OUT/f'mode-menu/mouse-{port}-{mode}');a=e.api
    def packet(button):a.command(f'PACKET_INPUT {port} {32768|button} 32');a.frames(10)
    try:
        boot(e);packet(0)
        # Controlled pointer position isolates hit testing; button packets go
        # through the actual 32-bit mouse poller and decoder.
        y=(51,79,107)[mode]
        a.command(f'WRITE_MEM SRAM {(e.sym["wolf_aim"]+port*8+1)&4095} {y}')
        packet(512);packet(0)
        players=3 if mode==1 else 1<<port
        assert card(e)==36 and e.read('wolf_players')==players
        assert e.read('wolf_mouse_ports')==(1<<port)
        before=e.read('wolf_aim_speed');packet(256);a.frames(30);packet(0)
        assert e.read('wolf_aim_speed')==before+(1<<(port*3))
        a.screenshot(e.folder/'setup.png')
        packet(512);packet(0)
        assert card(e)in(33,34)if mode==2 else card(e)==1
        assert not e.read('wolf_error')and not e.read('video_misses')and not e.read('wolf_lost_inputs')
        return {'port':port,'mode':mode,'players':players,'mouse_buttons_and_hit_testing':True}
    finally:e.close()

def main():
    report={'status':'passed','uze_sha256':hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest(),
            'scope':'Native menu controls and raw mouse button packets with controlled pointer coordinates; not gameplay or physical hardware validation',
            'pads':pads(),'mice':[mouse(0,0),mouse(1,0),mouse(1,1),mouse(0,2)]}
    (OUT/'mode-menu-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
