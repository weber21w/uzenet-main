"""Focused native AVR checks for the newly covered sprite actors and effects."""
import json,struct,sys,itertools,random
from emulator_calls import Calls,ROOT
from missing_gameplay_fixture import build
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU

def oracle(memory,pc,y=61,a=0):
    cpu=MPU(memory=memory);cpu.pc=pc;cpu.y=y;cpu.a=a;cpu.sp=253
    memory[0x1fe:0x200]=[254,127]
    for _ in range(100000):
        if cpu.pc==0x7fff:return cpu
        cpu.step()
    raise AssertionError(hex(cpu.pc))

def main():
    report={'passed':False,'dragon_cases':0,'pixels_cases':0}
    folder=ROOT/'build/missing-gameplay'
    with Calls(build(),folder/'native',resident_bootloader=False) as c:
        c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
        c.write('SPIRAM',0,bytes(131072))
        p=(c.sym['s240_pair_lut']&4095)+200
        original=list((ROOT/'build/levels/099.cpu').read_bytes())
        # Original selects among eight slots; the native boss deliberately uses
        # six. Mark NES slots six and seven occupied to compare shared choices.
        for state,target in itertools.product((0,8,11,14,16,24,64,72,128,136,142),
                ((88,96),(64,104),(108,136),(88,160),(119,120),(88,80))):
            m=original.copy();m[0x180:0x183]=[61,66,71];m[0x187]=state
            m[0x600+61]=0;m[0x480+61]=88;m[0x500+61]=96
            m[0x76]=0;m[0x480],m[0x500]=target;m[0x2f:0x37]=[128]*6+[66,66]
            m[0x57:0x5e]=[19]*7;m[5]=19
            c.write('SPIRAM',97088,bytes(m[:2048]));c.write('SPIRAM',120160,bytes(36))
            c.call('NesCache',[(24,1,1)])
            record=struct.pack('<6BH',22,24,27,state,100,1,0)
            c.write('SRAM',p,record)
            c.put('player_px',target[0]*2,2);c.put('player_py',target[1]*2,2)
            c.put('game_frame',19,2)
            oracle(m,0xae8e)
            c.call('Move',[(24,61,1),(22,p,2)])
            native=c.api.memory('SPIRAM',97088,2048)
            record=c.api.memory('SPIRAM',96064+61*8,8)
            assert native[0x187]==m[0x187],('state',state,target,native[0x187],m[0x187])
            assert record[6:8]==bytes((m[0x63d],0)),('due',state,target,list(record),m[0x63d])
            assert native[0x57]==m[0x57] and native[0x5b]==m[0x5b],('velocity',state,target,native[0x57],native[0x5b],m[0x57],m[0x5b])
            shots=c.api.memory('SPIRAM',120160,36)
            for i in range(6):
                x,y,d,life=struct.unpack_from('<HHBB',shots,6*i)
                if m[0x2f+i]<128:assert (x,y,d,life)==(m[0x43+i]*2,m[0x4d+i]*2,128,62)
                else:assert life==0
            report['dragon_cases']+=1
        for phase in range(0,256,8):
            c.write('SPIRAM',97088+0x180,bytes((61,66,71)))
            c.write('SPIRAM',97088+0x187,bytes((phase|3,)))
            value,_=c.call('DragonDamage',[(24,61,1)])
            assert value==(phase<16)
            assert c.api.memory('SPIRAM',97088+0x187,1)[0]==(phase|3 if phase else 11)
            c.call('DragonReset',[(24,61,1)])
            assert c.api.memory('SPIRAM',97088+0x187,1)==bytes((3,))
        rng=random.Random(42);art=c.sym['s240_pair_lut']&4095
        for n in (64,96):
            for _ in range(12):
                data=rng.randbytes(n);mapping=bytes((0,*rng.sample(range(1,16),3)))
                c.write('SRAM',art,data);c.write('SRAM',art+212,mapping)
                c.call('SpecialPixels',[(24,art,2),(22,art+212,2),(20,n,1)])
                expected=bytes(v for b in data for v in ((mapping[b>>6]<<4)|mapping[(b>>4)&3],(mapping[(b>>2)&3]<<4)|mapping[b&3]))
                assert c.api.memory('SRAM',art,n*2)==expected
                c.call('SpecialMirror',[(24,art,2),(22,n//4,1)])
                mirrored=bytes(((b&15)<<4)|(b>>4) for row in range(0,len(expected),8) for b in expected[row:row+8][::-1])
                assert c.api.memory('SRAM',art,n*2)==mirrored
                report['pixels_cases']+=1
        # Effect timers use the shared pre-decrement health clock. The normal
        # zero-boundary drain is intentionally left to HealthTick afterward.
        report['effect_cases']=0
        for flags,clock,frame in itertools.product((0,1,2,4,8,16,32,64,255),(0,1,30,59),(0,7)):
            c.put('player_count',2);c.put('player_exit',0);c.put('player_teleport',0)
            c.put('health_clock',clock);c.put('game_frame',frame,2);c.put('player_health',100,2)
            c.put('player_repellent_time',1);c.write('SRAM',c.sym['player_effects'],bytes((flags,1,1,7)))
            other=bytearray(37);other[4:6]=(200).to_bytes(2,'little');other[32]=1;other[33:37]=bytes((flags,1,1,7))
            c.write('SRAM',c.sym['other'],other);c.call('EffectsClock')
            drain=bool(clock and (flags&64 or (flags&32 and clock==30)))
            expected_flags=flags&159&253&254 if not clock and not frame else flags
            expected_effects=bytes((expected_flags,int(clock!=0),int(clock!=0),7))
            assert c.api.memory('SRAM',c.sym['player_effects'],4)==expected_effects
            assert c.api.memory('SRAM',c.sym['other']+33,4)==expected_effects
            assert int.from_bytes(c.api.memory('SRAM',c.sym['player_health'],2),'little')==100-drain
            assert int.from_bytes(c.api.memory('SRAM',c.sym['other']+4,2),'little')==200-drain
            report['effect_cases']+=1
        from sfx_storage import streams,SPI
        report['sound_records']=0
        for sound,stream in streams().items():
            if sound in SPI:c.write('SPIRAM',SPI[sound][1],stream)
            c.put('effect',0,2);c.call('GameSound',[(24,sound,1)])
            assert c.api.memory('SRAM',c.sym['game_sfx'],1)==bytes((sound,))
            state=bytearray(16);offset=0
            while stream[offset]:
                duration,mask=stream[offset:offset+2];offset+=2
                for channel in range(4):
                    if mask&(1<<channel):state[channel*4:channel*4+4]=stream[offset:offset+4];offset+=4
                c.call('GameEffectDecode')
                assert c.api.memory('SRAM',c.sym['effect_state'],16)==state,('sound state',sound,offset)
                assert c.api.memory('SRAM',c.sym['effect_wait'],1)==bytes((duration,))
                report['sound_records']+=1
        report.update(passed=True,minimum_stack_guard=c.minimum_guard)
    (folder/'native-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)

if __name__=='__main__':main()
