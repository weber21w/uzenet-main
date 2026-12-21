"""Proven floor IDs survive eligible probe/store without a second SPI read.

Synthetic packet bytes exercise both widths and circular seams; the direction
suite separately checks actual atlas pixels through Overlay and warm hits.
"""
import argparse,hashlib,json,struct
from pathlib import Path
from emulator_calls import Calls,ROOT
from full_color_word_assets import LAYOUT as L


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--game',type=Path,default=ROOT/'build/full-color-256k/game')
    parser.add_argument('--out',type=Path,default=ROOT/'build/full-color-256k/hero-floor-check')
    parser.add_argument('--baseline',action='store_true')
    args=parser.parse_args();args.out.mkdir(parents=True,exist_ok=True)
    image=(args.game/'GAUNT256.UZE').read_bytes();samples=[]
    tags=249344;keys=tags+64;data=keys+384;info=L['FC_WORD_SCENE_BASE']+L['FC_WORD_INFO_OFFSET']+2
    with Calls(args.game,args.out/'emulator',spiram_pages_mode=4,rom_name='GAUNT256.UZE') as c:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0']);assert c.call('SpiRamInitGetSize')[0]==4
        context=c.sym['hero_background']&4095
        for floor in (0,1,2,15,16,63,127,255):
            c.write('SPIRAM',L['FC_WORD_SCENE_BASE'],bytes([floor])*3840)
            for cx,cy,ax,ay in ((0,0,32,16),(503,223,504,392)):
                for fx,fy in ((0,0),(0,7),(7,0),(7,7)):
                    for frame in (396,530):
                        x,y=ax+fx,ay+fy;width=9 if fx else 6;slot=(frame*17+fx*7+fy*19)&63
                        payload=bytes((n*73+floor+frame)&255 for n in range(width*16));mask=(floor*17+frame)&511
                        c.write('SRAM',context,struct.pack('<HHHHHBBBBH',cx,cy,0,0,0,1,1,32,16,0))
                        c.write('SPIRAM',info,bytes([floor]));c.write('SPIRAM',tags,bytes(64));c.write('SPIRAM',L['FC_WORD_DIRTY_BASE'],bytes(100))
                        c.write('SPIRAM',keys+slot*6,b'\xa5'*6);c.write('SPIRAM',data+slot*144-1,b'\xa5'*146)
                        status,probe_cycles=c.call('FullColorWordHeroCacheProbe',[(24,x,2),(22,y,2),(20,frame,2),(18,context,2)])
                        regs=c.api.command('READ_REGS')['regs'];assert status==1,'Expected eligible miss'
                        if not args.baseline:assert regs[25]==floor,('Carried floor ID',floor,regs[25])
                        column=(x>>3)&31
                        if column<((cx>>3)&31):column+=32
                        addresses=[L['FC_WORD_VIEW_BASE']+((y+row)%200)*189+column*3 for row in range(16)]
                        for row,address in enumerate(addresses):c.write('SPIRAM',address,payload[row*width:(row+1)*width])
                        c.write('SRAM',0x599,mask.to_bytes(2,'little'))
                        # Deliberately poison the source metadata after Probe:
                        # the new Store must use its explicit argument. This
                        # isolates dataflow; real gameplay never changes rooms
                        # between the matching eligible Probe and Store.
                        if not args.baseline:c.write('SPIRAM',info,bytes([floor^255]))
                        c.api.commands(['PROFILE CLEAR','PROFILE ON'])
                        arguments=[(24,x,2),(22,y,2),(20,frame,2),(18,context,2)]
                        if not args.baseline:arguments.append((16,floor,1))
                        _,store_cycles=c.call('FullColorWordHeroCacheStore',arguments)
                        c.api.command('PROFILE OFF');profile=c.api.command(f"READ_PROFILE {c.sym['SpiRamReadU8']//2} 1")['samples'][0]
                        assert (profile['cycles']>0)==args.baseline,'Store floor reread profile'
                        key=struct.pack('<HBBH',frame,fx|(fy<<3),floor,mask)
                        assert c.api.memory('SPIRAM',keys+slot*6,6)==key,'Stored key/footprint'
                        assert c.api.memory('SPIRAM',data+slot*144-1,146)==b'\xa5'+payload+b'\xa5'*(145-len(payload)),'Stored packets/guards'
                        assert c.api.memory('SPIRAM',tags,64)==bytes(slot)+b'\x01'+bytes(63-slot),'Cache tag bounds'
                        c.write('SPIRAM',info,bytes([floor]))
                        for address in addresses:c.write('SPIRAM',address,b'\x69'*width)
                        hit,hit_cycles=c.call('FullColorWordHeroCacheProbe',[(24,x,2),(22,y,2),(20,frame,2),(18,context,2)])
                        assert hit==0,'Expected matching cache hit'
                        if not args.baseline:assert c.api.command('READ_REGS')['regs'][25]==0,'Hit high byte'
                        for row,address in enumerate(addresses):assert c.api.memory('SPIRAM',address,width)==payload[row*width:(row+1)*width],'Hit packet copy'
                        samples.append(dict(floor=floor,x=x,y=y,frame=frame,probe_cycles=probe_cycles,store_cycles=store_cycles,hit_cycles=hit_cycles))
        # Early returns must not expose the previous high-byte floor ID.
        c.write('SPIRAM',249136,bytes(100))
        for flag,y,expected in ((0,16,2),(32,465,2),(160,16,0)):
            c.write('SRAM',context,struct.pack('<HHHHHBBBBH',0,0,0,0,0,1,1,flag,16,0))
            status,_=c.call('FullColorWordHeroCacheProbe',[(24,32,2),(22,y,2),(20,396,2),(18,context,2)])
            assert status==expected
            if not args.baseline:assert c.api.command('READ_REGS')['regs'][25]==0,'Fallback high byte'
        guard=c.minimum_guard
    report=dict(passed=True,cartridge_sha256=hashlib.sha256(image).hexdigest(),cases=len(samples),early_return_cases=3,baseline=args.baseline,minimum_stack_guard=guard,samples=samples)
    (args.out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='samples'},indent=2))

if __name__=='__main__':main()
