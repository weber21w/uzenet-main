"""Real AVR/SPI round trips and helper timings against the published build."""
import hashlib,json,struct
from emulator_calls import Calls,ROOT,OUT
from tas_checkpoint import fields
folder=ROOT/'build/state-shots-asm'
def capture(firmware,label):
    rows=[]
    with Calls(firmware,folder/('emulator-'+label)) as c:
        c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
        schema=fields(c.api,firmware);n=sum(size for name,a,size in schema);assert n<=160
        for seed in [0,1,17,255]:
            values=[bytes((seed+i*37+j*71)&255 for j in range(size)) for i,(name,a,size) in enumerate(schema)]
            for (_,a,size),value in zip(schema,values):c.write('SRAM',a,value)
            c.write('SPIRAM',119999,bytes([165])*(n+2));_,save_cycles=c.call('MonstersSave')
            expected=b''.join(values);assert c.api.memory('SPIRAM',119999,n+2)==b'\xa5'+expected+b'\xa5'
            for name,a,size in schema:c.write('SRAM',a,bytes(size))
            _,load_cycles=c.call('MonstersLoad')
            actual=b''.join(c.api.memory('SRAM',a,size) for name,a,size in schema);assert actual==expected
            rows.append(dict(case='snapshot-'+str(seed),save_cycles=save_cycles,load_cycles=load_cycles,payload_sha256=hashlib.sha256(actual).hexdigest(),bytes=n))
        pointer=c.sym['s240_pair_lut']+200
        for slot in [0,5,6,9,65,66,67,255]:
            for life in [0,91]:
                shot=struct.pack('<HHBB',0x1234,0xff01,7,life);c.write('SRAM',pointer,shot)
                c.write('SPIRAM',120160,bytes([165])*36);c.write('SPIRAM',97088,bytes([165])*256)
                _,cycles=c.call('FireballPut',[(24,slot,1),(22,pointer,2)])
                fire=bytearray([165]*36);nes=bytearray([165]*256)
                if slot<6:fire[slot*6:slot*6+6]=shot
                elif not life:nes[(0x42-slot)&255]=128;nes[(0x38-slot)&255]=128
                assert c.api.memory('SPIRAM',120160,36)==fire
                assert c.api.memory('SPIRAM',97088,256)==nes
                rows.append(dict(case=f'shot-{slot}-{life}',cycles=cycles,spi_sha256=hashlib.sha256(fire+nes).hexdigest()))
        assert c.api.command('READ_REGS')['sreg']&128==0
        return rows,c.minimum_guard
before,bg=capture(folder/'before','before');after,ag=capture(OUT,'after')
for a,b in zip(before,after):
    assert {k:v for k,v in a.items() if not k.endswith('cycles')}=={k:v for k,v in b.items() if not k.endswith('cycles')}
report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=len(after),
    before=before,after=after,minimum_stack_guard=dict(before=bg,after=ag),ordered_round_trip=True,interrupt_enable_preserved=True)
(folder/'emulator.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(dict(passed=True,cases=len(after),stack_guards=report['minimum_stack_guard'],cycle_savings=[dict(case=a['case'],**{k:a[k]-b[k] for k in a if k.endswith('cycles')}) for a,b in zip(before,after)]),indent=2))
