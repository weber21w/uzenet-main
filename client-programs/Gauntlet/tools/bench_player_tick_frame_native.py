"""Measure PlayerTick frame overhead on the real early-death path."""
import argparse,hashlib,json
from pathlib import Path
from emulator_calls import Calls,ROOT


def capture(game,out):
    samples=[]
    with Calls(game,out/'emulator') as c:
        c.api.command('WRITE_MEM IO 95 0')
        for seed in range(32):
            for name,value,size in (('player_px',seed*101,2),('player_py',seed*79,2),
                    ('player_health',0,2),('dead_players',0,1),('interaction_work',1,1),
                    ('player_notice',seed,1),('player_invulnerable',seed,1),
                    ('player_teleport',0,1),('player_attack',0,1),('bomb_held',seed&1,1)):
                c.put(name,value,size)
            for first,last in ((2,10),(10,18),(28,30)):
                c.api.commands([f'WRITE_REG R{r} {(r*73+seed)&255}' for r in range(first,last)])
            _,cycles=c.call('PlayerTick',[(24,(seed*37)&1023,2),(22,seed&1,1)])
            state={n:int.from_bytes(c.api.memory('SRAM',c.sym[n],size),'little') for n,size in
                (('player_health',2),('dead_players',1),('interaction_work',1),('collect_fraction',1),
                 ('player_notice',1),('player_invulnerable',1),('bomb_held',1),('player_firing',1))}
            samples.append(dict(seed=seed,cycles=cycles,state=state))
        report=dict(cases=len(samples),samples=samples,minimum_stack_guard=c.minimum_guard,
                    binary_sha256=hashlib.sha256((game/'GAUNT128.UZE').read_bytes()).hexdigest())
    (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    return report


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--baseline',required=True,type=Path)
    parser.add_argument('--out',type=Path,default=ROOT/'build/128k-player-frame/native')
    args=parser.parse_args();args.out.mkdir(parents=True,exist_ok=True)
    a=capture(args.baseline.resolve(),args.out/'baseline');b=capture(ROOT/'default',args.out/'candidate')
    assert all(x['state']==y['state'] and x['cycles']-y['cycles']==13 for x,y in zip(a['samples'],b['samples']))
    report=dict(passed=True,cases=32,cycles_saved_per_call=13,
                before_stack_guard=a['minimum_stack_guard'],after_stack_guard=b['minimum_stack_guard'],
                binary_sha256=b['binary_sha256'],
                scope='Actual early-death return with pickup work already pending; IRQ-off component timing, seeded C ABI registers. Full orchestration covered by C reference units and crowded replays.')
    (args.out/'comparison.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))


if __name__=='__main__':main()
