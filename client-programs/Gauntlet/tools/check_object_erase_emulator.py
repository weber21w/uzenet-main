"""Actual AVR/SPI object removal, including connected walls and sacks."""
import hashlib,json
from emulator_calls import Calls,ROOT,OUT
from tas_checkpoint import fields
folder=ROOT/'build/object-erase-asm'
cases=[('sack-zero',0,74,6,8),('sack-one',1,74,10,12),('key',7,53,6,8),
 ('treasure',7,46,6,8),('door',7,13,6,8),('hidden-wall',7,4,6,8),
 ('breakable-wall',7,5,6,8),('wall7',7,7,6,8),('wall8',7,8,6,8),
 ('wall9',7,9,6,8),('ordinary6',7,6,6,8),('last-slot',127,53,62,58)]
def capture(firmware,label):
    rows=[]
    with Calls(firmware,folder/('emulator-'+label)) as c:
        c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
        schema=fields(c.api,firmware)
        initial={n:c.api.memory('SRAM',a,z) for n,a,z in schema}
        for name,slot,kind,x,y in cases:
            for n,a,z in schema:c.write('SRAM',a,initial[n])
            c.write('SRAM',c.sym['s240_cache'],bytes(1952))
            c.write('SPIRAM',0,bytes(131072))
            if slot<2:c.write('SPIRAM',120224+slot*6,bytes([x,y,3,4,5,6]))
            else:
                # One-member column, terminating link and cached Y.
                c.write('SRAM',c.sym['s240_cache']+768+40+(x>>1),bytes([slot]))
                c.write('SRAM',c.sym['s240_cache']+(slot>>6)*256+40+(slot&63),b'\x80')
                c.write('SRAM',c.sym['s240_cache']+1024+(slot>>6)*256+40+(slot&63),bytes([y*4]))
                for a,value in [(0x100+(x>>1),slot),(0x380+slot,128),(0x480+slot,x*4),(0x500+slot,y*4)]:
                    c.write('SPIRAM',97088+a,bytes([value]))
            c.write('SPIRAM',15808+slot,bytes([kind]));c.write('SPIRAM',15680+slot,b'\x99')
            c.write('SPIRAM',97088+0x400+slot,bytes([kind]))
            for r in range(2):
                cell=(y+r)*64+x
                for base in [11840,88384,80704,84544]:c.write('SPIRAM',base+cell,b'\xaa\xbb')
            # Real neighboring wall bits exercise the full drain/redraw path.
            c.write('SPIRAM',97088+0x300+(y>>1)*4+(x>>4),b'\xff')
            c.put('interaction_work',170)
            _,cycles=c.call('EraseObject',[(24,slot,1)])
            assert c.api.memory('SRAM',c.sym['interaction_work'],1)==b'\x01'
            for r in range(2):
                for base in [11840,88384,80704,84544]:
                    assert c.api.memory('SPIRAM',base+(y+r)*64+x,2)==b'\0\0'
            state=b''.join(c.api.memory('SRAM',a,z) for n,a,z in schema)
            rows.append(dict(case=name,cycles=cycles,state_sha256=hashlib.sha256(state).hexdigest(),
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
