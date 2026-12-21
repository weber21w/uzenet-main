"""Door search with actual cached arrays, SPI readers and moving actors."""
import hashlib,json
from emulator_calls import Calls,ROOT,OUT
folder=ROOT/'build/door-neighbor-asm'
cases=[('exhausted',32,32,0,13,False,False),('up',32,32,4,13,False,False),
 ('right',32,32,3,14,False,False),('down',32,32,2,13,False,False),('left',32,32,1,14,False,False),
 ('solid',32,32,4,13,True,False),('odd-solid',36,36,4,13,True,False),
 ('static-blocker',32,32,4,53,False,False),('native-blocker',32,32,4,18,False,False),
 ('native-off-axis',32,32,4,18,False,True),('kind3-off-axis',32,32,4,3,False,True),
 ('kind26-blocker',32,32,4,26,False,False),('x-wrap',0,32,1,13,False,False),
 ('y-wrap',32,0,4,14,False,False),('both-wrap',255,255,3,13,False,False)]
def capture(firmware,label):
    rows=[]
    with Calls(firmware,folder/('search-'+label)) as c:
        c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
        for name,sx,sy,d,kind,solid,off_axis in cases:
            c.write('SRAM',c.sym['s240_cache'],bytes(1952))
            ram=bytearray(131072);nes=97088
            ram[nes+0x100:nes+0x120]=bytes([128])*32
            ram[nes+0x380:nes+0x400]=bytes([128])*128
            if solid:ram[nes+0x300:nes+0x380]=bytes([255])*128
            x=((sx+(-8 if d==1 else 8 if d==3 else 0))&255)>>2
            y=((sy+(8 if d==2 else -8 if d==4 else 0))&255)>>2
            ram[nes+0x480+7]=sx;ram[nes+0x500+7]=sy
            ram[nes+0x100+(x>>1)]=0
            # Skip player slots, wrong Y, wrong X, then find or stop at slot 11.
            chain=[0,1,8,9,11,12]
            for a,b in zip(chain,chain[1:]):ram[nes+0x380+a]=b
            for slot in (8,9,11,12):
                ram[nes+0x480+slot]=(x*4)&255;ram[nes+0x500+slot]=y*4
                ram[nes+0x400+slot]=13;ram[96064+slot*8]=x
            ram[nes+0x500+8]=(y*4+4)&255;ram[nes+0x480+9]=(x*4+4)&255
            ram[nes+0x400+11]=kind;ram[96064+11*8]=(x+int(off_axis))&255
            c.write('SPIRAM',0,ram);c.call('NesCache',[(24,1,1)])
            pointer=c.sym['s240_workspace'];c.write('SRAM',pointer,bytes([d]))
            result,cycles=c.call('DoorNeighbor',[(24,7,1),(22,pointer&65535,2)])
            rows.append(dict(case=name,result=result,direction=c.api.memory('SRAM',pointer,1)[0],cycles=cycles,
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
