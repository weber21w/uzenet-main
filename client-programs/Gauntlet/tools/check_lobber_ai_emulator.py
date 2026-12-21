"""Compare real lobber Move effects and timing with the inlined C baseline."""
import argparse,hashlib,json,struct
from pathlib import Path
from emulator_calls import Calls,ROOT,OUT
from tas_checkpoint import fields
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--folder',type=Path,default=ROOT/'build/lobber-ai-asm',
                    help='Evidence directory containing the before cartridge')
folder=parser.parse_args().folder.resolve()
# name, monster tile x/y, wrapped half-pixel target delta x/y, occupied mask, solid floor
cases=[('far-walk',20,20,100,0,15,False),('far-blocked',20,20,100,0,15,True),
 ('shot-right',20,20,32,0,0,False),('shot-left',20,20,-32,0,0,False),
 ('shot-up',20,20,0,-32,0,False),('shot-down',20,20,0,32,0,False),
 ('shot-diagonal',20,20,24,24,0,False),('slot-two',20,20,32,0,8,False),
 ('all-slots-full',20,20,32,0,15,False),('retreat',20,20,0,0,15,False),
 ('near-blocked',20,20,0,0,15,True),('unsigned-seam-hold',63,59,0,32,0,False),
 ('unsigned-seam-move',63,59,24,0,0,False),('signed-minus128',20,20,128,0,15,False),
 ('range40',20,20,40,0,0,False),('range42',20,20,42,0,0,False)]
def capture(firmware,label):
    rows=[]
    with Calls(firmware,folder/('emulator-'+label)) as c:
        c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
        schema=fields(c.api,firmware)
        initial={n:c.api.memory('SRAM',a,z) for n,a,z in schema}
        pointer=c.sym['s240_pair_lut']+200;slot=7
        for name,x,y,rx,ry,mask,solid in cases:
            for n,a,z in schema:c.write('SRAM',a,initial[n])
            c.write('SRAM',c.sym['s240_cache'],bytes(1952));c.write('SPIRAM',0,bytes(131072))
            c.write('SRAM',c.sym['s240_cache']+768+40,bytes([128])*32)
            for cache,nes in [(40,0x380),(1024+40,0x500),(1536+40,0x600)]:
                for page in range(2):c.write('SRAM',c.sym['s240_cache']+cache+page*256,bytes([128 if nes==0x380 else 0])*64)
            c.write('SPIRAM',97088+0x100,bytes([128])*32);c.write('SPIRAM',97088+0x380,bytes([128])*128)
            c.write('SRAM',c.sym['s240_cache']+768+40+(x>>1),bytes([slot]))
            c.write('SRAM',c.sym['s240_cache']+1024+40+slot,bytes([y*4]))
            for a,v in [(0x100+(x>>1),slot),(0x400+slot,21),(0x480+slot,x*4),(0x500+slot,y*4)]:
                c.write('SPIRAM',97088+a,bytes([v]))
            c.write('SPIRAM',88384,bytes([int(solid)])*3840)
            for i in range(4):c.write('SPIRAM',97088+0x39+i,bytes([i*31 if mask&(1<<i) else 128+i]))
            c.put('player_px',(((x*4+rx)&255)*2)|1,2);c.put('player_py',(((y*4+ry)&255)*2)|1,2)
            c.put('player_enabled',1);c.put('player_health',9999,2);c.put('monster_active',1)
            record=struct.pack('<6BH',x,y,21,77,3,1,0x9abc)
            c.write('SRAM',pointer,record);c.write('SPIRAM',96064+slot*8,record)
            _,cycles=c.call('Move',[(24,slot,1),(22,pointer,2)])
            state=b''.join(c.api.memory('SRAM',a,z) for n,a,z in schema)
            rows.append(dict(case=name,cycles=cycles,record=c.api.memory('SRAM',pointer,8).hex(),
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
