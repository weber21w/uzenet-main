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
            'adaptations':'Preserve port default speed 2 and extra slow speed 1; automatic joypad/mouse detection; independent P1/P2 preferences'}

def main():
    (OUT/'options-check').mkdir(exist_ok=True)
    from check_mode_menu import pads,mouse
    report={'status':'passed','uze_sha256':hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest(),
            'scope':'Executed SMS options plus actual AVR physical-pad and raw 32-bit controller-packet setup tests; not gameplay or physical hardware qualification',
            'source':source_rules(),'pads':pads(),'mouse_cases':[mouse(p,0)for p in range(2)]}
    (OUT/'options-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
