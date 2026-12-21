"""Real world-update checks of retained C versus assembly door queues."""
import hashlib,json
from emulator_calls import Calls,ROOT,OUT
from tas_checkpoint import fields
folder=ROOT/'build/door-queue-asm'
# Name, key ends, group, cursor, next link, draw head/tail
cases=[('empty',128,128,0,128,128,0,0),('sentinels',255,255,0,255,128,0,0),
 ('duplicate',7,7,0,128,128,0,0),('first-only',7,128,0,128,128,0,0),
 ('second-only',128,10,0,128,128,0,0),('both-ends',7,10,0,128,128,0,0),
 ('merge-after-first',7,8,0,128,128,0,0),('reverse-ends',10,7,0,128,128,0,0),
 ('trigger-continue',128,128,91,7,8,0,0),('trigger-end',128,128,91,7,128,0,0),
 ('trigger-exhausted',128,128,91,128,128,0,0),('trigger-busy',128,128,91,7,8,5,0),
 ('trigger-wrapped-busy',128,128,91,128,128,2,14),('both-queues',7,8,91,10,128,0,0)]
def capture(firmware,label):
    rows=[]
    with Calls(firmware,folder/('emulator-'+label)) as c:
        c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
        schema=fields(c.api,firmware);initial={n:c.api.memory('SRAM',a,z) for n,a,z in schema}
        for name,end0,end1,group,cursor,next_slot,head,tail in cases:
            for n,a,z in schema:c.write('SRAM',a,initial[n])
            c.write('SRAM',c.sym['s240_cache'],bytes(1952));c.write('SPIRAM',0,bytes(131072))
            c.write('SPIRAM',97088+0x100,bytes([128])*32);c.write('SPIRAM',97088+0x380,bytes([128])*128)
            for slot in range(7,11):
                x,y=6+(slot-7)*2,8
                for a,v in [(0x100+(x>>1),slot),(0x400+slot,13),(0x480+slot,x*4),(0x500+slot,y*4)]:
                    c.write('SPIRAM',97088+a,bytes([v]))
                c.write('SPIRAM',15808+slot,b'\x0d')
                for r in range(2):
                    c.write('SPIRAM',11840+(y+r)*64+x,bytes([slot+1])*2)
                    c.write('SPIRAM',88384+(y+r)*64+x,b'\x01\x01')
            for a,v in [(0x65,128),(0x6b,end0),(0x6c,end1),(0x6e,head),(0x6f,tail),(0x580+cursor,next_slot)]:
                c.write('SPIRAM',97088+a,bytes([v]))
            for n,v in [('player_enabled',0),('monster_paused',0),('monster_work_limit',0),('plate_present',0),
                ('player_transition',0),('door_group',group),('door_cursor',cursor),('nes_cache_prefix',64)]:c.put(n,v)
            c.put('room_frames',0,2);c.put('previous',0,2);c.put('player_doors',65535,2)
            _,cycles=c.call('MonstersTick',[(24,0,2)])
            state=b''.join(c.api.memory('SRAM',a,z) for n,a,z in schema)
            rows.append(dict(case=name,cycles=cycles,
                doors=int.from_bytes(c.api.memory('SRAM',c.sym['player_doors'],2),'little'),
                ends=list(c.api.memory('SPIRAM',97088+0x6b,2)),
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
