"""Real helper integration versus NES, plus before/after call-cycle samples.

Reuses default/cuzebox.exe through Calls; never creates emulator executables.
"""
import argparse,json,struct,sys
from emulator_calls import Calls,ROOT
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU

def check(firmware,folder):
    original=list((ROOT/'build/move4461/probe-8723.cpu').read_bytes())
    cases=[]
    with Calls(firmware,folder,resident_bootloader=firmware.name!='tas-firmware') as c:
        c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
        c.put('s240_enabled',0);c.put('s240_busy',1)
        c.write('SPIRAM',0,bytes(131072))
        pointer=(c.sym['s240_pair_lut']&4095)+200
        for obstruction in (-2,-1,0,*range(8,32),128,129,140):
            state=max(obstruction,0)
            for hero in range(4):
                for near in (False,True):
                    slot=90;px,py=(166,166) if near else (240,200)
                    frame=0x1234+hero*256
                    m=original.copy()
                    m[0x100:0x120]=[128]*32;m[0x380:0x400]=[128]*128
                    m[0x400:0x480]=[0]*128;m[0x300:0x380]=[255 if obstruction==-2 else 0]*128
                    if obstruction==-1:m[0x300+18//2*4+20//16]|=1<<((20//2)&7)
                    m[0x10a]=slot;m[0x400+slot]=25;m[0x480+slot]=80;m[0x500+slot]=80
                    m[0x580+slot]=state;m[0x600+slot]=0
                    m[0x75]=m[0x73]=slot;m[0x76]=0;m[0x81]=4 if near else 1
                    m[0x82]=(px//2-80)+(py//2-80)
                    m[0x93]=255 if obstruction==-2 else 56 if obstruction==-1 else 0
                    m[0x65]=42;m[6]=frame>>8;m[5]=frame&255;m[0x9d]=2;m[0x9e]=0
                    m[0xa6]=hero;m[0xac]=0;m[0xb2]=1000&255;m[0xb4]=1000>>8;m[0xa7]=128;m[0xaa]=0
                    c.write('SPIRAM',97088,bytes(m[:2048]));c.call('NesCache',[(24,1,1)])
                    c.write('SPIRAM',15808,bytes(m[0x400:0x480]))
                    c.write('SPIRAM',92224,bytes(3840));c.write('SPIRAM',96064,bytes(1024))
                    record=struct.pack('<6BH',20,20,25,8,state,1,0)
                    c.write('SRAM',pointer,record);c.write('SPIRAM',96064+slot*8,record)
                    for name,value,size in (('player_px',px,2),('player_py',py,2),('player_class',hero,1),('player_health',1000,2),('game_frame',frame,2),('previous',64,2),('player2_buttons',0,2),('player_count',1,1),('player_invulnerable',0,1),('player_repellent',0,1),('player_effects',0,4),('monster_active',1,1)):
                        c.put(name,value,size)
                    cpu=MPU(memory=m);cpu.pc=0x95b4;cpu.y=slot;cpu.sp=253;m[0x1fe:0x200]=[254,127]
                    for _ in range(20000):
                        if cpu.pc==0x7fff:break
                        cpu.step()
                    else:raise AssertionError(('NES return',hex(cpu.pc)))
                    _,cycles=c.call('Slime',[(24,slot,1),(22,pointer,2)])
                    actual=list(struct.unpack('<6BH',c.api.memory('SPIRAM',96064+slot*8,8)))
                    health=int.from_bytes(c.api.memory('SRAM',c.sym['player_health']&4095,2),'little')
                    expected=[m[0x480+slot]//4,m[0x500+slot]//4,m[0x400+slot],m[0x81],m[0x580+slot],m[0x600+slot]]
                    key=(obstruction,hero,near)
                    assert actual[:3]==expected[:3],(key,actual,expected)
                    if actual[2]:assert actual[3:5]+[actual[6]]==expected[3:],(key,actual,expected)
                    assert health==m[0xb2]+256*m[0xb4],(key,health,m[0xb2]+256*m[0xb4])
                    cases.append(dict(obstruction=obstruction,hero=hero,near=near,cycles=cycles))
        return dict(passed=True,cases=cases,minimum_stack_guard=c.minimum_guard)

def main():
    p=argparse.ArgumentParser();p.add_argument('--baseline',type=__import__('pathlib').Path);args=p.parse_args()
    out=ROOT/'build/slime-asm'
    reports={}
    for name,firmware in ([('before',ROOT/args.baseline)] if args.baseline else [])+[('normal',ROOT/'default'),('tas',ROOT/'build/tas-firmware')]:
        reports[name]=check(firmware,out/name)
    if 'before' in reports:
        savings=[a['cycles']-b['cycles'] for a,b in zip(reports['before']['cases'],reports['normal']['cases'])]
        reports['normal_cycle_savings']=dict(min=min(savings),max=max(savings),total=sum(savings),samples=len(savings))
    (out/'native.json').write_text(json.dumps(reports,indent=2)+'\n')
    print({k:dict(cases=len(v['cases']),minimum_stack_guard=v['minimum_stack_guard']) if 'cases' in v else v for k,v in reports.items()})
if __name__=='__main__':main()
