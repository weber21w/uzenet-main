"""Compare native joypad aiming with the ROM's executed Z80 routine.

Also exercises all mouse sign/magnitude byte pairs and independent devices.
"""
import ctypes as C
import hashlib
import json
from pathlib import Path
import random
import subprocess
import sys
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/port'
sys.path.insert(0,str(ROOT/'build/python'))
import z80

class Aim(C.Structure):
    _fields_=[(n,C.c_uint8) for n in ('x','y','velocity','counter','step','minimum','maximum','period')]
class Input(C.Structure):
    _fields_=[(n,C.c_uint8) for n in ('x','y','buttons','reserved')]

def main():
    OUT.mkdir(parents=True,exist_ok=True)
    libpath=OUT/'input-host.so'
    subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',
                    str(ROOT/'src/input.c'),'-o',str(libpath)],check=True)
    lib=C.CDLL(str(libpath));lib.WolfAimPad.argtypes=[C.POINTER(Aim),C.c_uint8]
    lib.WolfInputDecode.argtypes=[C.POINTER(Aim),C.c_uint16,C.c_uint16,C.POINTER(Input)]
    rom=(ROOT/'assets/Operation Wolf (U) [!].sms').read_bytes()
    cpu=z80.Z80Machine();cpu.memory[:0x4000]=rom[:0x4000];cpu.set_breakpoint(0xff00)
    profiles=[rom[p:p+3] for p in range(0x345b,0x346a,3)]
    addresses=[0xc1a3,0xc1a2,0xc1a7,0xc1b1,0xc1af,0xc1a6,0xc1ae,0xc1ac]
    rand=random.Random(0x4f57534d);ticks=0
    for minimum,maximum,period in profiles:
        a=Aim(120,72,minimum,0,0,minimum,maximum,period)
        for tick in range(10000):
            if tick%100==0:
                a.x=rand.choice((8,9,120,239,240));a.y=rand.choice((0,1,72,127,128))
            if tick%70<30:direction=0
            elif tick%15:direction=rand.choice((1,2,4,8,5,9,6,10))
            else:direction=rand.randrange(16) # Includes opposite-axis priority.
            before=bytes(a)
            for address,value in zip(addresses,before):cpu.memory[address]=value
            cpu.memory[0xc006]=direction;cpu.memory[0xdff0:0xdff2]=b'\0\xff'
            cpu.sp=0xdff0;cpu.pc=0x1279;cpu.ticks_to_stop=100000
            for _ in range(4):
                cpu.run()
                if cpu.pc==0xff00:break
            assert cpu.pc==0xff00,hex(cpu.pc)
            expected=bytes(cpu.memory[address] for address in addresses)
            lib.WolfAimPad(C.byref(a),direction)
            assert bytes(a)==expected,{'tick':tick,'profile':[minimum,maximum,period],
                'input':direction,'before':list(before),'native':list(bytes(a)),'source':list(expected)}
            ticks+=1
    mouse_cases=0
    for mx in range(256):
        for my in range(256):
            a=Aim(96,64,32,0,0,32,88,8);out=Input()
            lib.WolfInputDecode(C.byref(a),32768|512|256,(my<<8)|mx,C.byref(out))
            dx=-(mx&127) if mx&128 else mx;dy=-(my&127) if my&128 else my
            assert (out.x,out.y,out.buttons,out.reserved)==(max(8,min(240,96+dx)),max(0,min(128,64+dy)),3,0)
            mouse_cases+=1
    for swap in (False,True):
        aim=[Aim(96,64,32,0,0,32,88,8),Aim(160,64,32,0,0,32,88,8)];out=[Input(),Input()]
        pad=0 if not swap else 1;mouse=pad^1
        for _ in range(12):
            lib.WolfInputDecode(C.byref(aim[pad]),128|1,0,C.byref(out[pad]))
            lib.WolfInputDecode(C.byref(aim[mouse]),32768|256,0x8203,C.byref(out[mouse]))
        assert out[pad].buttons==1 and out[mouse].buttons==2
        assert out[mouse].x==(160 if mouse else 96)+36 and out[mouse].y==40
    report={'status':'passed','source':'bank 0 $1279-$1359, helper $0e54-$0e7d',
            'native_source_sha256':hashlib.sha256((ROOT/'src/input.c').read_bytes()).hexdigest(),
            'rom_sha256':hashlib.sha256(rom).hexdigest(),'source_aim_ticks_compared':ticks,
            'sensitivity_profiles':5,'mouse_byte_pairs_checked':mouse_cases,
            'mixed_devices_in_both_port_orders':True,'mouse_hardware_tested':False}
    (OUT/'input-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
