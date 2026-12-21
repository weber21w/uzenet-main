"""Real SPI effects and cycles for the same damage calls in both builds."""
import hashlib,json,struct
from emulator_calls import Calls,ROOT,OUT
from tas_checkpoint import fields
folder=ROOT/'build/combat-asm'
cases=[('push-immune',3,255,255),('death-immune',24,1,1),('enemy-survives',18,3,1),
 ('enemy-killed',18,1,1),('hidden-survives',22,131,1),('hidden-killed',22,129,1),
 ('kind26-zero-damage',26,255,0),('generator-survives',30,3,1),
 ('generator-killed',28,1,1),('special-generator',45,3,1),('zero-damage',18,1,0)]
def capture(firmware,label):
    rows=[]
    with Calls(firmware,folder/('emulator-'+label)) as c:
        c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
        schema=fields(c.api,firmware)
        initial={n:c.api.memory('SRAM',a,z) for n,a,z in schema}
        pointer=c.sym['s240_pair_lut']+200
        for name,kind,hp,amount in cases:
            for n,a,z in schema:c.write('SRAM',a,initial[n])
            c.write('SRAM',c.sym['s240_cache'],bytes(1952))
            c.write('SPIRAM',0,bytes(131072))
            # Legal one-member column and terminating/free links.
            c.write('SRAM',c.sym['s240_cache']+768+40+3,b'\x07')
            c.write('SRAM',c.sym['s240_cache']+40+7,b'\x80')
            c.write('SRAM',c.sym['s240_cache']+1024+40+7,b'\x20')
            c.write('SPIRAM',97088+0x103,b'\x07')
            c.write('SPIRAM',97088+0x387,b'\x80')
            c.write('SPIRAM',97088+0x407,bytes([kind]))
            c.write('SPIRAM',97088+0x507,b'\x20')
            c.put('player_kills',65535,2);c.put('monster_active',1)
            record=struct.pack('<6BH',6,8,kind,2,hp,1,128)
            c.write('SRAM',pointer,record);c.write('SPIRAM',96064+7*8,record)
            _,cycles=c.call('Damage',[(24,7,1),(22,pointer,2),(20,amount,1)])
            state=b''.join(c.api.memory('SRAM',a,z) for n,a,z in schema)
            rows.append(dict(case=name,cycles=cycles,record=c.api.memory('SRAM',pointer,8).hex(),
                kills=c.api.memory('SRAM',c.sym['player_kills'],2).hex(),
                state_sha256=hashlib.sha256(state).hexdigest(),
                spi_sha256=hashlib.sha256(c.api.memory('SPIRAM',0,131072)).hexdigest(),
                cache_sha256=hashlib.sha256(c.api.memory('SRAM',c.sym['s240_cache'],1952)).hexdigest()))
        assert c.api.command('READ_REGS')['sreg']&128==0
        return rows,c.minimum_guard
before,bg=capture(folder/'before','before');after,ag=capture(OUT,'after')
for a,b in zip(before,after):assert {k:v for k,v in a.items() if k!='cycles'}=={k:v for k,v in b.items() if k!='cycles'},(a,b)
report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),
    cases=len(cases),before=before,after=after,stack_guards=dict(before=bg,after=ag),
    cycle_savings={a['case']:a['cycles']-b['cycles'] for a,b in zip(before,after)})
(folder/'emulator.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ['before','after']},indent=2))
