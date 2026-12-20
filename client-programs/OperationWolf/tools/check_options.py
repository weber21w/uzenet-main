"""Executed SMS gunsight rules and native AVR pad/mouse setup controls.

These are menu/input tests, not gameplay or physical hardware validation.
"""
import ctypes as C,hashlib,json,subprocess
from check import Emulator,ROOT,OUT,skip_presentation
from source_game import SourceGame,ROM
from check_input import Aim

NAMES=('EXTRA SLOW','SLOWEST','SLOWER','MEDIUM','FASTER','FASTEST')
def source_rules():
    g=SourceGame(False);s=g.sms
    for frame in range(160):
        # SMS joypad start/fire is on the second controller port; the
        # first port's trigger selects the separate Light Phaser path.
        s.joy2=0xfb if 100<=frame<104 else 255;s.run_frame()
    assert g.get(0xc1a0)==1 and g.get(0xc079)==2
    s.render().save(OUT/'options-check'/'sms-options.png');s.cpu.set_breakpoint(0xff00)
    path=OUT/'options-input.so'
    subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',str(ROOT/'src/input.c'),'-o',str(path)],check=True)
    lib=C.CDLL(str(path));lib.WolfInputProfile.argtypes=[C.POINTER(Aim),C.c_uint8]
    profiles=[];rom=ROM.read_bytes()
    for index in range(5):
        g.set(0xc079,index);g.call(0x3433)
        expected=[g.get(at)for at in (0xc1a6,0xc1ae,0xc1ac)]
        aim=Aim();lib.WolfInputProfile(C.byref(aim),index+1)
        assert [aim.minimum,aim.maximum,aim.period]==expected
        ptr=int.from_bytes(rom[0x346a+index*2:0x346c+index*2],'little')
        label=[]
        for value in rom[ptr+2:]:
            if value==254:break
            label.append(' 'if not value else chr(value+2))
        assert ''.join(label).strip()==NAMES[index+1]
        g.call(0x3416);assert g.get(0xc079)==(index+1)%5
        profiles.append({'sms_index':index,'port_setting':index+2,'name':NAMES[index+1],'timing':expected})
    # The source gives fire/start priority over the adjustment button.
    g.set(0xc1a0,1);g.set(0xc079,3);g.set(0xc089,12);g.set(0xc040,0);g.call(0x33b7)
    assert g.get(0xc040)==1 and g.get(0xc079)==3
    g.set(0xc089,0);g.set(0xc040,0);g.set(0xc060,254);g.set(0xc061,7);g.call(0x33b7)
    assert not g.get(0xc040)and g.get(0xc060)==255
    g.call(0x33b7);assert g.get(0xc040)==1 and not(g.get(0xc060)|g.get(0xc061))
    return {'profiles':profiles,'source_default_index':2,'timeout_fields':2048,'start_has_priority':True,
            'adaptations':'Preserve port default A2 and extra slow A1; automatic joypad/mouse detection; independent P1/P2 preferences'}

def card(e):return 0 if e.read('wolf_scene')else e.api.memory('SRAM',e.sym['old_dirty'],1)[0]
def hud(e):return e.api.memory('SRAM',e.sym['wolf_hud1'if e.read('wolf_hud_front')else 'wolf_hud0'],84)
def label(data):return ''.join(' 'if not v else str(v-1)if v<=10 else chr(65+v-11)for v in data).strip()
def labels(e):
    h=hud(e);values=e.api.memory('SRAM',e.sym['wolf_inputs'],8)
    for p in range(2):
        setting=values[p*4+3]or 2
        assert h[p*28+3:p*28+5]==bytes([11,1+setting])
        assert label(h[p*28+7:p*28+17])==NAMES[setting-1]
    return [values[3],values[7]]
def press(e,port,buttons,fields=8):
    a=e.api;a.command(f'SET_INPUT {port} {buttons} {fields}');a.frames(fields)
    a.command(f'SET_INPUT {port} 0 4');a.frames(4)
def boot(e):e.api.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));e.api.frames(500)
def pad_case():
    e=Emulator(OUT/'options-check'/'pads');a=e.api
    try:
        boot(e);assert card(e)==0;press(e,0,256,90)
        assert card(e)==36 and e.read('wolf_players')==1 and e.read('wolf_aim_speed')==9
        assert labels(e)==[2,2];a.screenshot(e.folder/'default.png')
        press(e,0,256,40);assert e.read('wolf_aim_speed')==10 and labels(e)==[3,2]
        press(e,1,4);assert e.read('wolf_aim_speed')==18 and labels(e)==[3,3]
        press(e,1,256,40);assert e.read('wolf_aim_speed')==26 and labels(e)==[3,4]
        seen=[]
        for _ in range(6):
            press(e,0,256);seen.append(labels(e)[0])
            assert labels(e)[1]==4 and e.read('wolf_players')==1
        assert set(seen)==set(range(1,7))and e.read('wolf_aim_speed')==26
        assert not e.read('wolf_ticks',2),'Menu advanced the combat simulation'
        a.screenshot(e.folder/'independent.png');press(e,1,8|256,90)
        assert card(e)==1 and e.read('wolf_players')==3
        assert e.read('wolf_aim_speed')==26,'Confirm plus adjust changed the selected profile'
        a.frames(20);assert card(e)==1,'Held setup Start skipped the intro'
        skip_presentation(e,True)
        assert e.read('wolf_players')==3 and e.read('wolf_aim_speed')==26
        assert not e.read('wolf_error')and not e.read('video_misses')and not e.read('wolf_lost_inputs')
        boot(e);press(e,0,256,90);elapsed=int.from_bytes(a.memory('SRAM',e.sym['old_dirty']+4,2),'little')
        assert 0<elapsed<2040;a.frames(2048-elapsed-8);assert card(e)==36
        a.frames(40);assert card(e)==1,'Setup timeout did not continue to the intro'
        return {'all_six_settings':True,'independent_pad_controls_and_hold_edges':True,'select_also_adjusts':True,
                'original_port_default_unchanged':True,'no_gameplay_during_setup':True,'other_player_can_join_on_start':True,
                'settings_retained_in_battle':True,'timeout_fields':2048}
    finally:e.close()

def mouse_case(port):
    e=Emulator(OUT/'options-check'/f'mouse-{port}');a=e.api
    def packet(buttons):a.command(f'PACKET_INPUT {port} {32768|buttons} 32')
    try:
        boot(e);packet(256);a.frames(90);packet(0);a.frames(4)
        assert card(e)==36 and e.read('wolf_mouse_ports')==(1<<port)and e.read('wolf_players')==(1<<port)
        packet(256);a.frames(40);packet(0);a.frames(4)
        expected=[2,2];expected[port]=3;assert labels(e)==expected
        a.screenshot(e.folder/'mouse.png');packet(512);a.frames(90)
        assert card(e)==1 and e.read('wolf_players')==(1<<port)
        a.frames(20);assert card(e)==1
        assert not e.read('wolf_error')and not e.read('video_misses')and not e.read('wolf_lost_inputs')
        return {'physical_packet_port':port,'packet_bits':32,'right_button_opens_and_adjusts':True,
                'left_button_starts_without_skipping_intro':True,'solo_player_port_preserved':True}
    finally:e.close()

def main():
    (OUT/'options-check').mkdir(exist_ok=True)
    report={'status':'passed','uze_sha256':hashlib.sha256((ROOT/'default/OPWOLF.UZE').read_bytes()).hexdigest(),
            'scope':'Executed SMS options plus actual AVR physical-pad and raw 32-bit controller-packet setup tests; not gameplay or physical hardware qualification',
            'source':source_rules(),'pads':pad_case(),'mouse_cases':[mouse_case(p)for p in range(2)]}
    (OUT/'options-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
