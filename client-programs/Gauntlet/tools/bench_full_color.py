"""Real AVR/SPI component costs for full-color heroes, enemies and tiles.

Runs the existing assembly compositor and SPI routines, verifies every
result against a pixel oracle, and measures actual emulator CPU cycles.
These are component costs, not whole-game frame rates. No new executable.
"""
import json,re,statistics
from emulator_calls import Calls,ROOT,OUT as FIRMWARE
from full_color_assets import export,OUT,BASE
from alternate_heroes import NAMES

def table(name):
    text=(ROOT/'player_codec.h').read_text()
    return list(map(int,re.search(name+r'\[\d+\].*?=\{([^}]+)',text)[1].split(',')))

def main():
    frames,assets=export()
    encode,decode=table('pair_encode'),table('pair_decode')
    samples=[];transfers=[]
    with Calls(FIRMWARE,OUT/'emulator',spiram_pages_mode=4) as c:
        pages,_=c.call('SpiRamInitGetSize')
        assert pages==4,('256 KiB not detected',pages)
        c.api.command('WRITE_MEM IO 95 0')
        c.put('s240_enabled',0);c.put('s240_busy',1)
        # Upper-bank upload must not alias the existing 128 KiB map.
        sentinel=bytes((i*73+19)&255 for i in range(64))
        c.write('SPIRAM',0,sentinel)
        c.write('SPIRAM',BASE,b''.join(frames))
        assert c.api.memory('SPIRAM',0,64)==sentinel
        assert c.api.memory('SPIRAM',BASE,616*128)==b''.join(frames)
        scratch=c.sym['s240_lut']
        cache=c.sym['s240_cache']
        for count in (8,16,32,64,128,256,512):
            data=bytes((i*37+count)&255 for i in range(count))
            c.write('SPIRAM',240000,data)
            _,read=c.call('SpiRamReadInto',[(24,3,1),(22,240000&65535,2),(20,scratch,2),(18,count,2)])
            assert c.api.memory('SRAM',scratch,count)==data
            _,write=c.call('SpiRamWriteFrom',[(24,3,1),(22,241000&65535,2),(20,scratch,2),(18,count,2)])
            assert c.api.memory('SPIRAM',241000,count)==data
            transfers.append(dict(bytes=count,read_cycles=read,write_cycles=write))
        original=(ROOT/'default/HEROES.DAT').read_bytes()
        cases=[]
        for hero,name in enumerate(NAMES):
            for pose in range(24):
                cell=(396+37*hero)+(pose//8)*8+((pose%8+4)&7)
                at=16+hero*3204+4+pose*128
                cases.append((f'{name}-{pose}',frames[cell],original[at:at+128],cell))
        # Representative cells from every atlas row, including enemies,
        # generators, projectiles, objects and terrain. Labels stay cell IDs
        # until semantic mapping for the complete port has been reviewed.
        for row in range(14):
            for col in (0,11,22,33):
                cell=row*44+col
                cases.append((f'atlas-{row}-{col}',frames[cell],None,cell))
        slots=bytes(range(9));c.write('SRAM',scratch+128,slots)
        for name,rich,nes,cell in cases:
            for fx,fy in ((0,0),(1,1),(6,6)):
                for variant,data in [('full-color',rich)]+([('nes',nes)] if nes is not None else []):
                    # Identical nonzero backgrounds detect accidental clearing
                    # of transparent cells and writing beyond the nine slots.
                    initial=bytearray([encode[0x22]]*1952)
                    expected=initial[:]
                    for y in range(16):
                        for x in range(16):
                            b=data[y*8+x//2];color=(b>>4) if not x&1 else b&15
                            if not color:continue
                            xx,yy=x+fx,y+fy;slot=(yy//8)*3+xx//8
                            at=(yy&7)*256+slot*4+(xx&7)//2
                            pair=decode[expected[at]]
                            pair=((pair&15)|(color<<4)) if not xx&1 else ((pair&240)|color)
                            expected[at]=encode[pair]
                    c.write('SRAM',scratch,data)
                    c.write('SRAM',cache,initial)
                    _,cycles=c.call('ComposeHeroRows',[(24,scratch,2),(22,scratch+128,2),
                        (20,fx,1),(18,fy,1),(16,0,1),(14,16,1)])
                    assert c.api.memory('SRAM',cache,1952)==expected,(name,variant,fx,fy)
                    samples.append(dict(name=name,cell=cell,variant=variant,fx=fx,fy=fy,cycles=cycles))
        guard=c.minimum_guard
    pairs={}
    for row in samples:
        if not row['name'].startswith('atlas-'):
            pairs.setdefault((row['name'],row['fx'],row['fy']),{})[row['variant']]=row['cycles']
    changes=[p['full-color']-p['nes'] for p in pairs.values()]
    rich=[r['cycles'] for r in samples if r['variant']=='full-color']
    report=dict(passed=True,spi_pages=pages,upper_bank_does_not_alias=True,
        composition_cases=len(samples),all_pixels_and_guards_match=True,minimum_stack_guard=guard,
        transfers=transfers,hero_composition_delta=dict(min=min(changes),max=max(changes),mean=statistics.mean(changes)),
        full_color_composition_cycles=dict(min=min(rich),max=max(rich),mean=statistics.mean(rich)),
        samples=samples,scope='Component timing only; excludes allocation, game logic, scanout and network',assets=assets)
    (OUT/'benchmark.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k not in ('samples','assets')},indent=2))

if __name__=='__main__':main()
