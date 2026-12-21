"""Actual normal Stamp output/ABI/SPI timing against a saved cartridge."""
import argparse,hashlib,json,struct
from pathlib import Path
from emulator_calls import Calls,ROOT


def capture(game,out,quick=False):
    image=(game/'GAUNT128.UZE').read_bytes();samples=[]
    with Calls(game,out/'emulator') as c:
        assert Path(c.api.command('GET_ROM_INFO')['path']).resolve()==c.rom.resolve()
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0','WRITE_MEM IO 76 80','WRITE_MEM IO 77 1'])
        assert c.call('SpiRamInitGetSize')[0]==2
        c.put('s240_busy',1)
        art=c.sym['s240_pair_lut'];cache=c.sym['s240_cache']
        rows=struct.unpack('<25H',image[512+c.sym['s240_map_rows']:512+c.sym['s240_map_rows']+50])
        c.write('SPIRAM',32,bytes((i*73+i//16*19)&255 for i in range(4096)))
        c.write('SPIRAM',127258,bytes((i*37+i//16*7+23)&255 for i in range(2048)))
        for x,y in ((0,0),(0,58),(63,0),(63,58)):
            for mask in ((0,3,12,15) if quick else range(16)):
                for pattern in range(4):
                    label=f'{x}-{y}-{mask}-{pattern}'
                    refs=bytes([128]*4 if pattern<3 else [128,129,130,131])
                    pal=bytes((i&3)|(4 if pattern==1 or pattern==2 and i&1 else 0) for i in range(4))
                    c.put('cached_x',(x-1)&63);c.put('cached_y',max(0,y-23))
                    c.put('sprite_count',0)
                    c.write('SRAM',cache,bytes([0xa5])*1952)
                    for address in rows:c.write('SRAM',address,bytes([1])*32)
                    c.write('SRAM',art,bytes([0xa5])*257)
                    c.write('SRAM',art+200,refs+pal)
                    panorama=16384+y*8*134
                    c.write('SPIRAM',panorama,bytes([0xa5])*(16*134))
                    for base in (4128,7968):c.write('SPIRAM',base+y*64,bytes([0xa5])*128)
                    c.api.commands(['PROFILE CLEAR','PROFILE ON'])
                    _,cycles=c.call('Stamp',[(24,x,1),(22,y,1),(20,art+200,2),(18,art+204,2),(16,mask,1)])
                    c.api.command('PROFILE OFF')
                    reads=c.api.command(f"READ_PROFILE {c.sym['ReadTile']//2} 1")['samples'][0]['hits']
                    payload=c.api.memory('SPIRAM',panorama,16*134)
                    payload+=b''.join(c.api.memory('SPIRAM',base+y*64,128) for base in (4128,7968))
                    payload+=b''.join(c.api.memory('SRAM',address,32) for address in rows)
                    payload+=c.api.memory('SRAM',art,257)
                    assert not c.api.memory('IO',77,1)[0]&64,'SPI write collision'
                    samples.append(dict(label=label,digest=hashlib.sha256(payload).hexdigest(),cycles=cycles,read_tile_calls=reads))
        report=dict(passed=True,cartridge_sha256=hashlib.sha256(image).hexdigest(),cases=len(samples),minimum_stack_guard=c.minimum_guard,samples=samples)
    (out/'result.json').write_text(json.dumps(report,indent=2)+'\n');return report


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--baseline',required=True,type=Path)
    parser.add_argument('--quick',action='store_true',help='64 zero/row/full masks at both seams and vertical limits');parser.add_argument('--out',type=Path,default=ROOT/'build/128k-busy-stalls/stamp-native');args=parser.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    a=capture(args.baseline.resolve(),args.out/'baseline',args.quick);b=capture(ROOT/'default',args.out/'candidate',args.quick)
    deltas=[]
    for x,y in zip(a['samples'],b['samples']):
        for key in ('label','digest','read_tile_calls'):assert x[key]==y[key],(key,x['label'])
        assert y['cycles']<=x['cycles'],(x,y)
        deltas.append(dict(label=x['label'],delta=y['cycles']-x['cycles']))
    report=dict(passed=True,cases=len(deltas),baseline_sha256=a['cartridge_sha256'],cartridge_sha256=b['cartridge_sha256'],
        minimum_delta=min(s['delta'] for s in deltas),maximum_delta=max(s['delta'] for s in deltas),improved_cases=sum(s['delta']<0 for s in deltas),samples=deltas,
        scope='Actual Stamp, ReadTile, Descriptor, SPI panorama/map writes and scratch: selected masks, repeated/distinct references, three phase patterns, circular seam and world bottom. ISR-free component timings and ABI/stack/SPI collision checks; no frame-rate claim.')
    (args.out/'comparison.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k!='samples'},indent=2))


if __name__=='__main__':main()
