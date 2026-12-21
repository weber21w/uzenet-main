"""Actual motion: immutable collision reads, exact state/SPI, call counts."""
import argparse,hashlib,json
from pathlib import Path
from emulator_calls import Calls,ROOT


def capture(game,out):
    samples=[]
    with Calls(game,out/'emulator') as c:
        for a,v in ((95,0),(129,0),(76,80),(77,1)):
            c.api.command(f'WRITE_MEM IO {a} {v}')
        assert c.call('SpiRamInitGetSize')[0]==2
        c.write('SPIRAM',11840,bytes(3840))
        c.write('SPIRAM',96064,bytes(1024))
        for hero in range(4):
            for upgrade in (0,4):
                for dx,dy in ((-1,-1),(-1,1),(1,-1),(1,1)):
                    for solid in (0,1):
                        mem=bytearray(2048);mem[0x100:0x120]=bytes([128])*32
                        mem[0x380:0x400]=bytes([128])*128
                        c.write('SPIRAM',97088,mem)
                        c.write('SPIRAM',88384,bytes([solid])*3840)
                        c.call('NesCache',[(24,1,1)])
                        px=511 if dx==1 and hero&1 else 200
                        py=0 if dy==-1 and upgrade else 176
                        fields=[('player_px',px,2),('player_py',py,2),('player_x',px//8,1),
                                ('player_y',py//8,1),('player_moves',250,2),('player_attack',0,1),
                                ('player_class',hero,1),('player_upgrades',upgrade,1),('player_direction',6,1),
                                ('player_transition',0,1),('interaction_work',0,1),('player_keys',0,1),
                                ('player_health',1000,2),('player_enabled',1,1),('player_count',1,1),
                                ('player_teleport',0,1),('player_exit',0,1),('player_dirty',0,1)]
                        for name,value,size in fields:c.put(name,value,size)
                        for first,last in ((2,10),(10,18),(28,30)):
                            c.api.commands([f'WRITE_REG R{r} {(r*73+hero+upgrade)&255}' for r in range(first,last)])
                        c.api.commands(['PROFILE CLEAR','PROFILE ON'])
                        _,cycles=c.call('PlayerMotion',[(24,dx&255,1),(22,dy&255,1),(20,0,1),(18,0,1)])
                        c.api.command('PROFILE OFF')
                        reads=c.api.command(f"READ_PROFILE {c.sym['PlayerObstruction']//2} 1")['samples'][0]['hits']
                        regs=c.api.command('READ_REGS')['regs']
                        state={name:int.from_bytes(c.api.memory('SRAM',c.sym[name],size),'little') for name,_,size in fields}
                        payload=c.api.memory('SRAM',c.sym['s240_cache'],1952)
                        payload+=c.api.memory('SPIRAM',97088,2048)+c.api.memory('SPIRAM',96064,1024)
                        samples.append(dict(hero=hero,upgrade=upgrade,dx=dx,dy=dy,solid=solid,state=state,
                                            result=regs[24]+256*regs[25],digest=hashlib.sha256(payload).hexdigest(),
                                            cycles=cycles,collision_calls=reads))
        r=dict(binary_sha256=hashlib.sha256((game/'GAUNT128.UZE').read_bytes()).hexdigest(),
               minimum_stack_guard=c.minimum_guard,samples=samples)
    (out/'result.json').write_text(json.dumps(r,indent=2)+'\n');return r


def main():
    p=argparse.ArgumentParser();p.add_argument('--baseline',required=True,type=Path)
    p.add_argument('--out',type=Path,default=ROOT/'build/128k-terrain-pass/native');a=p.parse_args()
    a.out.mkdir(parents=True,exist_ok=True)
    before=capture(a.baseline.resolve(),a.out/'baseline')
    after=capture(ROOT/'default',a.out/'candidate')
    deltas=[];removed=0
    for x,y in zip(before['samples'],after['samples']):
        assert {k:v for k,v in x.items() if k not in ('cycles','collision_calls')}=={k:v for k,v in y.items() if k not in ('cycles','collision_calls')}
        assert x['collision_calls']>=y['collision_calls']
        removed+=x['collision_calls']-y['collision_calls'];deltas.append(x['cycles']-y['cycles'])
    r=dict(passed=True,cases=len(deltas),binary_sha256=after['binary_sha256'],
           collision_calls_removed=removed,cycles_saved_min=min(deltas),cycles_saved_max=max(deltas),
           stack_guards=[before['minimum_stack_guard'],after['minimum_stack_guard']],
           scope='IRQ-off actual motion/collision/axis/relink; all hero speeds, diagonals, open/blocked terrain and boundary coordinates. Exact fields/cache/NES/actor state and C ABI; no whole-game stack bound.')
    (a.out/'comparison.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))


if __name__=='__main__':main()
