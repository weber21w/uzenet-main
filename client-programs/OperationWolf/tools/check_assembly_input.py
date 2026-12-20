"""Call the shipped AVR aim/decoder at its real ABI entry, compare with C.

Debugger argument injection isolates decoder arithmetic. These unit fixtures
are not physical mouse hardware tests or gameplay performance measurements.
"""
import ctypes as C
import hashlib,json,random,subprocess
from check import Emulator,OUT,ROOT
from check_input import Aim,Input

def main():
    reference=OUT/'assembly-input-reference.so'
    subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',
                    str(ROOT/'src/input.c'),'-o',str(reference)],check=True)
    lib=C.CDLL(str(reference))
    lib.WolfInputDecode.argtypes=[C.POINTER(Aim),C.c_uint16,C.c_uint16,C.POINTER(Input)]
    lib.WolfInputProfile.argtypes=[C.POINTER(Aim),C.c_uint8]
    rom=(ROOT/'assets/Operation Wolf (U) [!].sms').read_bytes();rand=random.Random(0xa55e4b1)
    cases=[]
    for profile in range(5):
        minimum,maximum,period=rom[0x345b+profile*3:0x345e+profile*3]
        for i in range(32):
            aim=Aim(rand.choice((8,9,120,239,240)),rand.choice((0,1,72,127,128)),
                    rand.choice((minimum,maximum)),rand.choice((0,period,255)),0,minimum,maximum,period)
            directions=(0,16,32,64,128,80,144,96,160,48,192)[i%11]
            cases.append((bytes(aim),directions|(1 if i&1 else 0)|(256 if i&2 else 0),0))
    for i in range(64):
        mx=(0,1,127,128,129,255)[i%6];my=(0,1,127,128,129,255)[i//6%6]
        aim=Aim(rand.choice((8,120,240)),rand.choice((0,72,128)),32,0,0,32,88,8)
        cases.append((bytes(aim),32768|(512 if i&1 else 0)|(256 if i&2 else 0),(my<<8)|mx))
    for counter in (0,29,30,59,60,119,120):
        for buttons in (0,512,768):
            cases.append((bytes(Aim(120,72,32,counter,0,32,88,8)),32768|buttons,0))
    for setting in range(6):
        for motion in (0x0101,0x8181,0x7f7f,0xffff):
            aim=Aim(120,72,32,0,0,32,88,8);lib.WolfInputProfile(C.byref(aim),setting)
            cases.append((bytes(aim),32768,motion))
    # Independent gesture requirements, in addition to ABI/reference parity.
    for counter,buttons,wanted in ((29,768,3),(30,0,4),(59,768,3),(60,0,8),(119,768,67),(120,0,0)):
        aim=Aim(120,72,32,counter,0,32,88,8);value=Input()
        lib.WolfInputDecode(C.byref(aim),32768|buttons,0,C.byref(value))
        assert value.buttons==wanted,('Mouse chord action',counter,buttons,value.buttons,wanted)
    e=Emulator(OUT/'assembly-input');a=e.api
    try:
        a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
        ports=set()
        for state,buttons,motion in cases:
            a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["WolfInputDecode"]//2}');a.wait()
            regs=a.command('READ_REGS')['regs'];aim_ptr=regs[24]|regs[25]<<8;out_ptr=regs[18]|regs[19]<<8
            ports.add(aim_ptr)
            a.command(f'WRITE_MEM SRAM {aim_ptr&4095} '+' '.join(map(str,state)))
            a.commands([f'WRITE_REG R{r} {v}' for r,v in ((22,buttons&255),(23,buttons>>8),(20,motion&255),(21,motion>>8))])
            expected=Aim.from_buffer_copy(state);value=Input()
            lib.WolfInputDecode(C.byref(expected),buttons,motion,C.byref(value))
            a.command('STEP_OUT');a.wait()
            assert a.memory('SRAM',aim_ptr,8)==bytes(expected),('Assembly aim',list(state),buttons,motion)
            assert a.memory('SRAM',out_ptr,4)==bytes(value),('Assembly decode',buttons,motion)
            # Clear fixture buttons before the real field callback queues them.
            a.command(f'WRITE_MEM SRAM {(out_ptr+2)&4095} 0')
        assert not e.read('wolf_scene'),'Decoder fixture inadvertently started gameplay'
        assert len(ports)==2,len(ports)
        report={'status':'passed','uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
                'scope':'AVR decoder ABI unit fixtures; not hardware mouse validation',
                'cases':len(cases),'sensitivity_profiles':5,'both_port_aim_states':True,'mouse_motion_cases':64,
                'mouse_pause_speed_and_network_chord_boundary_cases':21}
        (OUT/'assembly-input-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
    finally:e.close()
if __name__=='__main__':main()
