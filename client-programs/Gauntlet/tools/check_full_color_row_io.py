"""Real-cartridge row spans: copy selection, packets, SPI bounds and ABI.

All nonzero three-cell masks run at every camera cut, plus physical row and
horizontal seams. Poison call-clobbered registers between reading/writing.
"""
import argparse,hashlib,json
from pathlib import Path
from emulator_calls import Calls,ROOT

BASE=16384
SIZE=37800


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--game',type=Path,default=ROOT/'build/full-color-256k/game')
    parser.add_argument('--out',type=Path,default=ROOT/'build/full-color-256k/row-io-check')
    parser.add_argument('--cell-span',action='store_true',help='Original cell-count metadata baseline')
    options=parser.parse_args();options.out.mkdir(parents=True,exist_ok=True)
    cartridge=(options.game/'GAUNT256.UZE').read_bytes()
    samples=[];fixtures=set()
    for cut in range(32):
        for mask in range(1,8):
            tile=(cut+11+mask%3)&31
            fixtures.update((cut,tile,mask,row) for row in (0,199))
    for cut in (0,1,15,31):
        for tile in (0,30,31,(cut-1)&31):
            for mask in range(1,8):fixtures.update((cut,tile,mask,row) for row in (0,1,198,199))
    original=bytes((n*73+(n>>5)*19+31)&255 for n in range(SIZE))
    padded=b'\xa5'*3+original+b'\xa5'*3
    with Calls(options.game,options.out/'emulator',spiram_pages_mode=4,rom_name='GAUNT256.UZE') as c:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
        assert c.call('SpiRamInitGetSize')[0]==4
        c.write('SPIRAM',BASE-3,padded);context=c.sym['hero_background']&4095
        for index,(cut,tile,mask,row) in enumerate(sorted(fixtures)):
            cells=[n for n in range(3) if mask>>n&1];begin=min(cells);width=max(cells)-begin+1
            # Unique alias of the first physical cell within the camera's
            # 32-column window; production callers clip spans at its edges.
            column=next(n for n in range(cut,cut+32) if n%32==(tile+begin)%32)
            if column+width>cut+32:continue
            address=BASE+row*189+column*3;offset=begin*3;count=width*3
            camera=cut*8+(cut&7)+(256 if cut&1 else 0)
            c.write('SRAM',context,camera.to_bytes(2,'little')+bytes(14))
            c.write('SRAM',0x58f,b'\xa5'*14)
            for start in (2,8,14,28):
                c.api.commands([f'WRITE_REG R{r} {(r*73+index*19)&255}' for r in range(start,min(start+6,18) if start<28 else 30)])
            _,read_cycles=c.call('FullColorWordRowRead',[(24,context,2),(22,row,1),(20,tile,1),(18,mask,1)])
            packets=bytearray(b'\xa5'*9);packets[offset:offset+count]=original[address-BASE:address-BASE+count]
            span=begin|(width<<2) if options.cell_span else offset|(count<<4)
            metadata=address.to_bytes(2,'little')+bytes([span])
            assert c.api.memory('SRAM',0x58f,14)==b'\xa5'+packets+metadata+b'\xa5',('Row read bytes/guards',cut,tile,mask,row)
            assert c.api.memory('SRAM',context,2)==camera.to_bytes(2,'little'),'Row read changed camera'
            # Every written byte differs from SPI; unused packet bytes also
            # change, exposing an incorrectly widened write span.
            modified=bytearray(b'\x69'*9)
            modified[offset:offset+count]=bytes(v^255 for v in original[address-BASE:address-BASE+count])
            c.write('SRAM',0x590,modified)
            commands=[f'WRITE_REG R{r} {(r*41+index*17)&255}' for r in (0,*range(18,28),30,31)]
            for start in range(0,len(commands),8):c.api.commands(commands[start:start+8])
            _,write_cycles=c.call('FullColorWordRowWrite')
            around=bytearray(padded[address-BASE:address-BASE+count+6]);around[3:3+count]=modified[offset:offset+count]
            assert c.api.memory('SPIRAM',address-3,count+6)==around,('Row write bytes/bounds',cut,tile,mask,row)
            assert c.api.memory('SRAM',0x58f,14)==b'\xa5'+modified+metadata+b'\xa5','Write changed staged packets/metadata/guards'
            c.write('SPIRAM',address,original[address-BASE:address-BASE+count])
            samples.append(dict(cut=cut,tile=tile,mask=mask,row=row,read_cycles=read_cycles,write_cycles=write_cycles))
        assert c.api.memory('SPIRAM',BASE-3,SIZE+6)==padded,'Row I/O corrupted backing outside staged spans'
        guard=c.minimum_guard
    report=dict(passed=True,cartridge_sha256=hashlib.sha256(cartridge).hexdigest(),cases=len(samples),minimum_stack_guard=guard,cell_span=options.cell_span,samples=samples)
    (options.out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='samples'},indent=2))

if __name__=='__main__':main()
