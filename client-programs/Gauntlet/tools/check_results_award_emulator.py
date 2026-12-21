"""Real HealthLimit and complete PlayerSwap contexts across results awards."""
import hashlib,json
from emulator_calls import Calls,ROOT,OUT
from tas_checkpoint import fields
folder=ROOT/'build/results-award-asm'
def limit(hero,rank):return min(80,[49,45,40,41][hero]+min(rank,8)*[4,5,5,6][hero])*20
# name, count, pending, hero, rank, health, other health, exit flags
cases=[]
for hero in range(4):
    for rank in (0,8):
        for pending in (0,3):
            cases.append((f'hero{hero}-rank{rank}-pending{pending}',2,pending,hero,rank,
                          limit(hero,rank)-1,limit(hero^1,rank)-1,3))
cases += [('no-players',0,3,3,0,819,899,3),('single',1,3,3,0,819,899,3),
    ('timeout',2,3,3,0,819,899,0),('only-primary-escaped',2,0,3,0,111,222,1),
    ('only-secondary-escaped',2,0,3,0,111,222,2),('only-primary-pending',2,1,3,0,819,899,3),
    ('only-secondary-pending',2,2,3,0,819,899,3),('wrap',2,3,3,0,65535,65535,3),
    ('difference255',2,3,3,0,820+255,900+255,3),('difference256',2,3,3,0,820+256,900+256,3),
    ('unused-pending-bits',2,252,3,0,819,899,3),('clamped-rank',2,3,2,255,1599,1599,3)]
def capture(firmware,label):
    rows=[]
    with Calls(firmware,folder/('emulator-'+label)) as c:
        c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
        schema=fields(c.api,firmware);initial={n:c.api.memory('SRAM',a,z) for n,a,z in schema}
        c.write('SPIRAM',0,bytes(131072))
        for name,count,pending,hero,rank,health,hp2,exits in cases:
            for n,a,z in schema:c.write('SRAM',a,initial[n])
            c.write('SRAM',c.sym['s240_cache'],bytes(1952))
            for n,v in [('player_count',count),('player_class',hero),('player_rank',rank),('player_exit',exits&1)]:c.put(n,v)
            c.put('player_health',health,2)
            other=bytearray((i*7+3)&255 for i in range(33));other[4:6]=hp2.to_bytes(2,'little')
            other[25]=rank;other[27]=exits&2;other[28]=hero^1;c.write('SRAM',c.sym['other'],other)
            result,cycles=c.call('PlayerResults',[(24,pending,1)])
            state=b''.join(c.api.memory('SRAM',a,z) for n,a,z in schema)
            rows.append(dict(case=name,result=result,cycles=cycles,
                health=int.from_bytes(c.api.memory('SRAM',c.sym['player_health'],2),'little'),
                other_health=int.from_bytes(c.api.memory('SRAM',c.sym['other']+4,2),'little'),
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
