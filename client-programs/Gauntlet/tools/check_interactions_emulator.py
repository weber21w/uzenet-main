"""Real pickup/chest SPI effects, ABI and timing against the prior build."""
import hashlib,json,struct
from emulator_calls import Calls,ROOT,OUT
from tas_checkpoint import fields
folder=ROOT/'build/interactions-asm'
# Name, routine, kind, contents, gate(work/attack/fire), keys, native sack slot
cases=[('plain', 'BumpObject',0,0,0,2,None),('bump-key','BumpObject',53,0,0,2,None),
 ('chest-no-key','BumpObject',47,53,0,0,None),('chest-busy','BumpObject',47,53,1,2,None),
 ('chest-attacking','BumpObject',47,53,2,2,None),('chest-firing','BumpObject',47,53,4,2,None),
 ('chest-key','BumpObject',47,53,0,2,None),('chest-empty','BumpObject',47,0,0,2,None),
 ('chest-enemy','BumpObject',47,18,0,2,None),('chest-equipment','BumpObject',47,64,0,2,None),
 ('empty-cell','CollectAt',0,0,0,2,None),('collect-key','CollectAt',53,0,0,2,None),
 ('collect-treasure','CollectAt',46,0,0,2,None),('ghost','CollectAt',18,0,0,2,None),
 ('protected-ghost','CollectAt',18,0,4,2,None),('sack-zero','CollectAt',74,0,0,2,0),
 ('sack-one','CollectAt',74,0,0,2,1)]
def capture(firmware,label):
    rows=[]
    with Calls(firmware,folder/('emulator-'+label)) as c:
        c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
        schema=fields(c.api,firmware);initial={n:c.api.memory('SRAM',a,z) for n,a,z in schema}
        for name,routine,kind,contents,gate,keys,sack in cases:
            for n,a,z in schema:c.write('SRAM',a,initial[n])
            c.write('SRAM',c.sym['s240_cache'],bytes(1952));c.write('SPIRAM',0,bytes(131072))
            c.write('SRAM',c.sym['s240_cache']+768+40,bytes([128])*32)
            for page in range(2):c.write('SRAM',c.sym['s240_cache']+40+page*256,bytes([128])*64)
            c.write('SPIRAM',97088+0x100,bytes([128])*32);c.write('SPIRAM',97088+0x380,bytes([128])*128)
            slot=7 if sack is None else sack;x,y=6,8
            if sack is None and kind:
                c.write('SRAM',c.sym['s240_cache']+768+40+3,bytes([slot]))
                c.write('SRAM',c.sym['s240_cache']+1024+40+slot,b'\x20')
                c.write('SPIRAM',97088+0x103,bytes([slot]))
                for a,v in [(0x480+slot,24),(0x500+slot,32)]:c.write('SPIRAM',97088+a,bytes([v]))
            c.write('SPIRAM',15808+slot,bytes([kind]));c.write('SPIRAM',15936+slot,bytes([contents]))
            c.write('SPIRAM',97088+0x400+slot,bytes([kind]))
            c.write('SPIRAM',96064+slot*8,struct.pack('<6BH',x,y,kind,0,1,1,16))
            for r in range(2):
                cell=(y+r)*64+x
                c.write('SPIRAM',11840+cell,bytes([slot+1 if kind else 0])*2)
                c.write('SPIRAM',88384+cell,bytes([int(bool(kind))])*2)
            if sack is not None:
                c.write('SPIRAM',120224+sack*6,struct.pack('<4BH',x,y,3,4,5))
                c.write('SPIRAM',120212+sack,b'\x01')
            c.put('interaction_work',gate&1);c.put('player_attack',gate&2);c.put('player_firing',gate&4)
            c.put('player_keys',keys);c.put('player_attacks',65535,2)
            c.put('player_health',9999,2);c.put('monster_active',1)
            args=[(24,slot+1,1)] if routine=='BumpObject' else [(24,24,1),(22,32,1)]
            _,cycles=c.call(routine,args)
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
