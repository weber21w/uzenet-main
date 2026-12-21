"""Independent per-row visibility oracle for real-game atlas fetches.

Transparent source rows isolate fetch/loop costs from dictionary allocation.
All other atlas bytes are poison, so incorrect frame/bank addresses fail.
Rendering colors and dirty footprints are covered by the full pixel suites.
"""
import argparse,hashlib,json,struct
from pathlib import Path
from emulator_calls import Calls,ROOT


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--game',type=Path,default=ROOT/'build/full-color-256k/game')
    parser.add_argument('--out',type=Path,default=ROOT/'build/full-color-256k/overlay-row-check')
    parser.add_argument('--full-fetch',action='store_true',help='Check the original renderer baseline')
    parser.add_argument('--palette-copy',action='store_true',help='Check a baseline that copies the room palette')
    options=parser.parse_args();options.out.mkdir(parents=True,exist_ok=True)
    cartridge=(options.game/'GAUNT256.UZE').read_bytes();samples=[]
    with Calls(options.game,options.out/'emulator',spiram_pages_mode=4,rom_name='GAUNT256.UZE') as c:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
        assert c.call('SpiRamInitGetSize')[0]==4
        context=c.sym['hero_background']&4095
        at=512+c.sym['fc_word_room_palette'];palette=cartridge[at:at+16]
        c.write('SPIRAM',131072,b'\x5a'*(616*128))
        c.write('SPIRAM',209920+16176,b'\0\0\xff\0'*2048)
        for frame in (0,511,512,615):
            c.write('SPIRAM',131072+frame*128,bytes(128))
            for cx,cy in ((0,0),(0,7),(503,193),(0,223),(503,479)):
                top=(cy//8)*8;bottom=min(480,top+200)
                positions=sorted({top-16,top-15,top-8,top-1,top,top+1,
                                  bottom-16,bottom-15,bottom-8,bottom-1,bottom,479,480,-15,-1})
                for y in positions:
                    y16=y&65535
                    rows=[row for row in range(16) if (wy:=((y16+row)&65535))<480 and 0<=wy//8-cy//8<25]
                    for fine in range(4):
                        x=((cx&~3)+32+fine)&511
                        state=struct.pack('<HHHHHBBBBH',cx,cy,512,0x1234,256,4,12,32,16,0)
                        c.write('SRAM',context,state);c.write('SRAM',0x4ff,b'\xa5'*145)
                        status,cycles=c.call('FullColorWordOverlay',[(24,x,2),(22,y16,2),(20,frame,2),(18,context,2)])
                        assert status==0,('Transparent overlay status',cx,cy,y,frame,fine,status)
                        expected=bytearray(b'\xa5'*128)
                        for row in (range(16) if rows and options.full_fetch else rows):expected[row*8:row*8+8]=bytes(8)
                        assert c.api.memory('SRAM',0x4ff,129)==b'\xa5'+expected,('Atlas row range/bounds',cx,cy,y,frame,fine,rows)
                        assert c.api.memory('SRAM',0x580,16)==(palette if rows and options.palette_copy else b'\xa5'*16),('Palette/cull',cx,cy,y,frame,fine)
                        assert c.api.memory('SRAM',context,16)==state,'Transparent overlay changed dictionary context'
                        samples.append(dict(camera=[cx,cy],y=y,frame=frame,fine=fine,visible_rows=len(rows),cycles=cycles))
            c.write('SPIRAM',131072+frame*128,b'\x5a'*128)
        c.write('SRAM',0x4ff,b'\xa5'*145)
        assert c.call('FullColorWordOverlay',[(24,32,2),(22,0,2),(20,616,2),(18,context,2)])[0]==3
        assert c.api.memory('SRAM',0x4ff,145)==b'\xa5'*145,'Invalid frame fetched data'
        guard=c.minimum_guard
    report=dict(passed=True,cartridge_sha256=hashlib.sha256(cartridge).hexdigest(),cases=len(samples),minimum_stack_guard=guard,full_fetch=options.full_fetch,samples=samples)
    (options.out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='samples'},indent=2))

if __name__=='__main__':main()
