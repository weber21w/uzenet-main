"""Actual 128K DrawShots: rendered bytes, clipping, budget, SPI work and ABI.

Run against original and candidate cartridges, then compare case digests.
The fixture stages identical tiles/art; the original renderer is the pixel
oracle. It includes guard cells beyond the visible raster, not just screen
coordinates, so a partly clipped projectile must retain its original cells.
"""
import argparse,hashlib,json,struct
from pathlib import Path
from emulator_calls import Calls,ROOT


def fixtures():
    cases=[]
    for players in (1,2):
        for phase in (0,9):
            for budget in (0,1,2):
                cases.append(dict(label=f'empty-{players}-{phase}-{budget}',camera=[0,0],players=players,
                    phase=phase,budget=budget,capacity=0,shots=[],enemies=[]))
    for cx,cy in ((0,0),(31,35),(63,0)):
        for dx in (-2,-1,0,30,31):
            for dy in (-2,0,1,24,25):
                for fine in (0,7):
                    shot=(((cx+dx)*8+fine+2)&65535,((cy+dy)*8+fine+2)&65535,3,90)
                    cases.append(dict(label=f'edge-{cx}-{cy}-{dx}-{dy}-{fine}',camera=[cx,cy],players=1,
                        phase=0,budget=0,capacity=0,shots=[shot],enemies=[]))
    for players in (1,2):
        for phase in (0,1,9,10,65535):
            for budget in (0,1,2):
                # The first enemy of either parity is offscreen and must
                # still consume budget, preserving which later shots appear.
                enemies=[(360 if n<2 else 120+n*8,88,n&7,90) for n in range(6)]
                cases.append(dict(label=f'priority-{players}-{phase}-{budget}',camera=[0,0],players=players,
                    phase=phase,budget=budget,capacity=0,shots=[(96,88,2,90),(104,96,5,90)],enemies=enemies))
    for capacity in (24,25,26):
        for x in (0,2,248,256,511,65535):
            cases.append(dict(label=f'capacity-{capacity}-{x}',camera=[0,0],players=2,phase=0,budget=2,
                capacity=capacity,shots=[(x,88,7,90),(100,96,0,90)],enemies=[(360,88,0,90),(360,88,0,90),(112,88,0,90)]))
    return cases


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--game',type=Path,default=ROOT/'default')
    parser.add_argument('--out',type=Path,default=ROOT/'build/128k-projectile-cull/check')
    parser.add_argument('--empty-only',action='store_true')
    args=parser.parse_args();args.out.mkdir(parents=True,exist_ok=True)
    image=(args.game/'GAUNT128.UZE').read_bytes();samples=[]
    with Calls(args.game,args.out/'emulator') as c:
        assert Path(c.api.command('GET_ROM_INFO')['path']).resolve()==c.rom.resolve(),'API belongs to a different cartridge'
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0','WRITE_MEM IO 76 80','WRITE_MEM IO 77 1'])
        assert c.call('SpiRamInitGetSize')[0]==2
        cache=c.sym['s240_cache']&4095;lut=c.sym['s240_pair_lut']&4095
        table=image[512+c.sym['s240_map_rows']:512+c.sym['s240_map_rows']+50]
        rows=struct.unpack('<25H',table);encode=image[512+c.sym['pair_encode']:512+c.sym['pair_encode']+256]
        background=bytes(encode[((n>>2)<<4)|(n&3)] for n in range(16))
        c.write('SRAM',c.sym['hero_background'],background*2)
        c.write('SPIRAM',32,bytes([0x1b,0xe4])*8)
        c.write('SPIRAM',4128,bytes(7680))
        arrows=b''.join(bytes([0x12 if d&1 else 0x21,0,0xf0,0x01])*8 for d in range(16))
        c.write('SPIRAM',126400,arrows)
        c.write('SPIRAM',106836,bytes([0x7e]*8+[0x81]*8))
        c.write('SPIRAM',97088+0x39,b'\x80'*4) # LobRead reads SPI directly.
        for index,f in enumerate(fixtures()):
            if args.empty_only and not f['label'].startswith('empty-'):continue
            c.write('SRAM',cache,bytes(0xe00-cache));c.write('SRAM',lut,bytes(257))
            for address in rows:c.write('SRAM',address,bytes([1])*32)
            c.write('SRAM',c.sym['sprite_cells'],bytes(39))
            c.write('SRAM',c.sym['shots'],b''.join(struct.pack('<HHBB',*s) for s in f['shots'])+bytes((2-len(f['shots']))*6))
            c.write('SPIRAM',120160,b''.join(struct.pack('<HHBB',*s) for s in f['enemies'])+bytes((6-len(f['enemies']))*6))
            for name,value,size in (('cached_x',f['camera'][0],1),('cached_y',f['camera'][1],1),
                ('player_count',f['players'],1),('monster_tick',f['phase'],2),('sprite_count',f['capacity'],1)):
                c.put(name,value,size)
            for start in (2,10,28):
                c.api.commands([f'WRITE_REG R{r} {(r*73+index*19)&255}' for r in range(start,min(start+8,18) if start<28 else 30)])
            c.api.commands(['PROFILE CLEAR','PROFILE ON'])
            _,cycles=c.call('DrawShots',[(24,f['budget'],1)])
            c.api.command('PROFILE OFF')
            count=c.api.memory('SRAM',c.sym['sprite_count'],1)[0]
            pixels=b''.join(c.api.memory('SRAM',cache+row*256,104) for row in range(8))
            descriptors=b''.join(c.api.memory('SRAM',address,32) for address in rows)
            cells=c.api.memory('SRAM',c.sym['sprite_cells'],39)
            counts={}
            for name in ('FireballArt','SpiReadSmall1','ComposeProjectile','ProjectileCompose'):
                if name in c.sym:counts[name]=c.api.command(f"READ_PROFILE {c.sym[name]//2} 1")['samples'][0]['hits']
            assert not c.api.memory('IO',77,1)[0]&64,'SPI write collision'
            samples.append(dict(label=f['label'],digest=hashlib.sha256(bytes([count])+pixels+descriptors+cells).hexdigest(),
                sprite_count=count,budget_remaining=c.api.memory('SRAM',lut+254,1)[0],cycles=cycles,calls=counts))
        report=dict(passed=True,cartridge_sha256=hashlib.sha256(image).hexdigest(),cases=len(samples),
                    minimum_stack_guard=c.minimum_guard,samples=samples)
    (args.out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k!='samples'},indent=2))


if __name__=='__main__':main()
