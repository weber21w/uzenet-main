#!/usr/bin/env python3
"""Compare linked AVR terrain/cache code with independent scalar semantics.

SPI/HUD calls are ABI-clobbering test doubles. The native two-game regression
separately executes actual SPI transfers with scanline interrupts enabled.
"""
import copy,hashlib,json,random,sys
from pathlib import Path
from avr_model import AVR

root=Path(__file__).resolve().parents[1]
out=root/'default/assembly-validation'
sym={v[-1]:int(v[0],16)&65535 for line in (root/'default/network-validation/MEGALEMM.sym').read_text().splitlines() if len(v:=line.split())==3}
template=AVR(None);rng=random.Random(91)
saved=[1,*range(2,18),28,29]
cases={'hazard_batch':0,'exit':0,'hazard_pixels':0,'hash':0,'contact':0,'occurrence':0,'paint':0,'cache':0,'init':0,'mask_tile':0,'circle_tile':0,'trigger':0,'probe':0,'wrapped_collision':0};cycles={};peak={}

def fixture():
    cpu=copy.copy(template);cpu.mem=bytearray(65536);cpu.r=[(i*17+11)&255 for i in range(32)]
    cpu.r[1]=0;cpu.calls=[0];cpu.stack=[];cpu.cycles=0
    cpu.c=cpu.z=cpu.t=cpu.s=0;cpu.spi={};cpu.traffic=[];cpu.peak=0
    def hook():
        cpu.peak=max(cpu.peak,len(cpu.stack)+2*(len(cpu.calls)-1))
        if cpu.pc not in (sym['HUD_BackScratch'],sym['SpiRamReadInto'],sym['SpiRamWriteFrom']):return False
        assert cpu.r[1]==0,'ABI zero register at call'
        pc=cpu.pc
        if pc!=sym['HUD_BackScratch']:
            bank=cpu.r[24];addr=cpu.word(22);dst=cpu.word(20);n=cpu.word(18)
            cpu.traffic.append((pc==sym['SpiRamWriteFrom'],bank,addr,n))
            for i in range(n):
                key=(bank,(addr+i)&65535)
                if pc==sym['SpiRamReadInto']:cpu.mem[dst+i]=cpu.spi.get(key,0)
                else:cpu.spi[key]=cpu.mem[dst+i]
        for r in [0,*range(18,28),30,31]:cpu.r[r]=(r*29+83)&255
        if pc==sym['HUD_BackScratch']:cpu.setword(24,0x600)
        cpu.pc=cpu.calls.pop();cpu.cycles+=4
        return False
    cpu.before_step=hook
    return cpu

def run(cpu,name):
    before={r:cpu.r[r] for r in saved}
    cpu.run(sym[name],0)
    assert all(cpu.r[r]==v for r,v in before.items()),('callee-saved register',name)
    assert not cpu.stack and not cpu.calls,name
    cycles.setdefault(name,[]).append(cpu.cycles)
    peak[name]=max(peak.get(name,0),cpu.peak)

if not any(flag in sys.argv for flag in ('--hazard-batch-only','--exit-only','--hazard-pixels-only','--hash-only','--contact-only','--occurrence-only','--mask-only','--circle-only','--trigger-only','--collision-only')):
    # Every change mask, palette index, preservation choice and row position.
    for mask in range(256):
        for color in range(16):
            for preserve in range(2):
                cpu=fixture();tx=rng.randrange(76);ty=rng.randrange(25);row=(mask+color)&7
                ptr=0x700;cpu.mem[ptr+row]=mask
                initial=[rng.randrange(256) for _ in range(4)]
                triggers=[rng.randrange(256) for _ in range(2)]
                addr=(ty*8+row)*304+tx*4;taddr=0x82c0+(ty*76+tx)*16+row*2
                cpu.spi.update({(1,addr+i):b for i,b in enumerate(initial)})
                cpu.spi.update({(0,taddr+i):b for i,b in enumerate(triggers)})
                expected=initial.copy()
                for x in range(8):
                    if mask&(128>>x) and not (preserve and ((triggers[x//4]>>(6-2*(x%4)))&3)):
                        shift=0 if x&1 else 4
                        expected[x//2]=(expected[x//2]&~(15<<shift))|(color<<shift)
                cpu.r[24]=tx;cpu.r[22]=ty;cpu.setword(20,ptr);cpu.r[18]=color;cpu.r[16]=preserve
                run(cpu,'World_PaintChangedTile')
                assert [cpu.spi[(1,addr+i)] for i in range(4)]==expected,(mask,color,preserve)
                assert len(cpu.traffic)==((3 if preserve else 2) if mask else 0),cpu.traffic
                cases['paint']+=1

    # Multiple active rows, sparse rows, edge tiles, and high color bits.
    for case in range(1024):
        cpu=fixture();tx=(0,75,rng.randrange(76))[case%3];ty=(0,24,rng.randrange(25))[case%3]
        masks=[rng.randrange(256) if rng.randrange(2) else 0 for _ in range(8)]
        color=rng.randrange(256);preserve=case&1;ptr=0x700
        cpu.mem[ptr:ptr+8]=bytes(masks);expected={}
        for row,mask in enumerate(masks):
            addr=(ty*8+row)*304+tx*4;taddr=0x82c0+(ty*76+tx)*16+row*2
            pixels=[rng.randrange(256) for _ in range(4)];triggers=[rng.randrange(256) for _ in range(2)]
            cpu.spi.update({(1,addr+i):b for i,b in enumerate(pixels)})
            cpu.spi.update({(0,taddr+i):b for i,b in enumerate(triggers)})
            for x in range(8):
                if mask&(128>>x) and not (preserve and ((triggers[x//4]>>(6-2*(x%4)))&3)):
                    shift=0 if x&1 else 4
                    pixels[x//2]=(pixels[x//2]&~(15<<shift))|((color&15)<<shift)
            expected.update({(1,addr+i):b for i,b in enumerate(pixels)})
        cpu.r[24]=tx;cpu.r[22]=ty;cpu.setword(20,ptr);cpu.r[18]=color;cpu.r[16]=preserve
        run(cpu,'World_PaintChangedTile')
        assert all(cpu.spi[k]==v for k,v in expected.items()),case
        assert len(cpu.traffic)==sum(bool(m) for m in masks)*(3 if preserve else 2)
        cases['paint']+=1

    # Every tile, all bit/row offsets over the tile grid, both hit and miss paths.
    for ti in range(76*25):
        for hit in range(2):
            for pixel in range(8):
                cpu=fixture();cache=0x700;entry=cache+(ti&3)*10
                x=(ti%76)*8+pixel;y=(ti//76)*8+((ti+pixel)&7)
                rows=[rng.randrange(256) for _ in range(8)]
                cpu.mem[entry:entry+2]=(ti if hit else 65535).to_bytes(2,'little')
                cpu.mem[entry+2:entry+10]=bytes(rows if hit else [0]*8)
                cpu.spi.update({(0,0xc00+ti*8+i):v for i,v in enumerate(rows)})
                cpu.mem[sym['loadChunk']:sym['loadChunk']+4]=bytes([96,2,200,0])
                cpu.setword(24,cache);cpu.setword(22,x);cpu.setword(20,y)
                run(cpu,'World_CacheSolid')
                assert cpu.r[24]==int(bool(rows[y&7]&(128>>(x&7)))),(ti,hit,pixel)
                assert cpu.mem[entry:entry+2]==ti.to_bytes(2,'little')
                assert cpu.mem[entry+2:entry+10]==bytes(rows)
                assert len(cpu.traffic)==(0 if hit else 1)
                cases['cache']+=1
    for cache,x,y in ((0,0,0),(0x700,608,0),(0x700,65535,0),(0x700,0,200),(0x700,0,65535),(0x700,0,32768)):
        cpu=fixture();cpu.mem[sym['loadChunk']:sym['loadChunk']+4]=bytes([96,2,200,0])
        cpu.setword(24,cache);cpu.setword(22,x);cpu.setword(20,y)
        run(cpu,'World_CacheSolid');assert cpu.r[24]==0 and not cpu.traffic
        cases['cache']+=1
    for ptr in (0,0x700):
        cpu=fixture();cpu.mem[0x700:0x728]=bytes(range(40));cpu.setword(24,ptr)
        run(cpu,'World_SolidCacheInit')
        expected=bytearray(range(40))
        if ptr:
            for i in range(4):expected[i*10:i*10+2]=b'\xff\xff'
        assert cpu.mem[0x700:0x728]==expected;cases['init']+=1

def mask_case(width,height,dx,dy,flags,valid_w,valid_h,rows=None):
    cpu=fixture();ptr=0x700;flash=0x5000
    rows=rows if rows is not None else [rng.randrange(256) for _ in range(height)]
    solid=[rng.randrange(256) for _ in range(8)]
    steel=[rng.randrange(256) for _ in range(8)]
    cpu.mem[ptr-1:ptr+25]=bytes([0x39,*solid,*steel,*([0xaa]*8),0x93])
    cpu.flash=bytearray(65536);cpu.flash[flash:flash+height]=bytes(rows)
    expected=solid.copy();changed=[0]*8;count=0;hit=0
    for y in range(valid_h):
        for x in range(valid_w):
            mx=x-dx;my=y-dy
            if not (0<=mx<width and 0<=my<height):continue
            if flags&1:mx=width-1-mx
            if not rows[my]&(128>>mx):continue
            bit=128>>x
            if flags&2:
                edit=not (solid[y]&bit)
                if edit:expected[y]|=bit
            else:
                hit|=int(bool(solid[y]&steel[y]&bit))
                edit=bool(solid[y]&bit) and not (steel[y]&bit)
                if edit:expected[y]&=~bit
            if edit:changed[y]|=bit;count+=1
    cpu.setword(24,ptr);cpu.setword(22,flash);cpu.r[20]=dx&255;cpu.r[18]=dy&255
    cpu.r[16]=width;cpu.r[14]=height;cpu.r[12]=flags;cpu.r[10]=valid_w|(valid_h<<4)
    run(cpu,'World_ApplyMaskTile')
    assert cpu.r[24]==count|(hit<<7),(width,height,dx,dy,flags,cpu.r[24],count,hit)
    assert cpu.mem[ptr:ptr+8]==bytes(expected)
    assert cpu.mem[ptr+8:ptr+16]==bytes(steel)
    assert cpu.mem[ptr+16:ptr+24]==bytes(changed)
    assert cpu.mem[ptr-1]==0x39 and cpu.mem[ptr+24]==0x93
    assert not cpu.traffic
    cases['mask_tile']+=1

if not any(flag in sys.argv for flag in ('--hazard-batch-only','--exit-only','--hazard-pixels-only','--hash-only','--contact-only','--occurrence-only','--circle-only','--trigger-only','--collision-only')):
    # Every source-row bit pattern and operation/orientation combination.
    for mask in range(256):
        for flags in range(4):mask_case(8,8,0,0,flags,8,8,[mask]*8)
    # All supported dimensions, edge alignments and partial destination tiles.
    for width in range(1,9):
        for height in range(1,9):
            for flags in range(4):
                for dx in (-7,0,7):
                    for dy in (-7,0,7):mask_case(width,height,dx,dy,flags,1+(width+flags)%8,1+(height+flags)%8)
    for _ in range(2048):
        mask_case(rng.randrange(1,9),rng.randrange(1,9),rng.randrange(-7,8),rng.randrange(-7,8),
                  rng.randrange(4),rng.randrange(1,9),rng.randrange(1,9))

def circle_case(radius,cx,cy,valid_w,valid_h):
    cpu=fixture();ptr=0x700
    solid=[rng.randrange(256) for _ in range(8)]
    steel=[rng.randrange(256) for _ in range(8)]
    cpu.mem[ptr-1:ptr+25]=bytes([0x39,*solid,*steel,*([0xaa]*8),0x93])
    expected=solid.copy();changed=[0]*8;count=0
    for y in range(valid_h):
        for x in range(valid_w):
            bit=128>>x
            if (x-cx)**2+(y-cy)**2<=radius**2 and solid[y]&bit and not steel[y]&bit:
                expected[y]&=~bit;changed[y]|=bit;count+=1
    cpu.setword(24,ptr);cpu.r[22]=cx&255;cpu.r[20]=cy&255;cpu.r[18]=radius
    cpu.r[16]=valid_w|(valid_h<<4)
    run(cpu,'World_ApplyCircleTile')
    assert cpu.r[24]==count,(radius,cx,cy,valid_w,valid_h,cpu.r[24],count)
    assert cpu.mem[ptr:ptr+8]==bytes(expected)
    assert cpu.mem[ptr+8:ptr+16]==bytes(steel)
    assert cpu.mem[ptr+16:ptr+24]==bytes(changed)
    assert cpu.mem[ptr-1]==0x39 and cpu.mem[ptr+24]==0x93
    assert not cpu.traffic
    cases['circle_tile']+=1

if not any(flag in sys.argv for flag in ('--hazard-batch-only','--exit-only','--hazard-pixels-only','--hash-only','--contact-only','--occurrence-only','--mask-only','--trigger-only','--collision-only')):
    for radius in range(1,12):
        for cx in range(-radius,8+radius):
            for cy in range(-radius,8+radius):circle_case(radius,cx,cy,8,8)
        for w in range(1,9):
            for h in range(1,9):
                for cx,cy in ((-11,-11),(0,0),(7,7),(18,18)):circle_case(radius,cx,cy,w,h)

def trigger_case(x,y,mode,occupied,raw,cached=0,width=608,height=200):
    cpu=fixture();base=sym['loadChunk'];flags=rng.randrange(256)&0xc3
    ti=(y//8)*76+x//8;group=(ti//8)&255;want_low=((y&7)<<5)|((x&7)<<2)
    want_high=0x20|((ti&7)<<2);v=rng.randrange(256)
    v=(v|(1<<(ti&7))) if occupied else (v&~(1<<(ti&7)))
    old=bytearray([width&255,width>>8,height&255,height>>8,flags,group,v,rng.randrange(256)])
    if mode==0:
        old[5]=(group+1)&255;old[6]=rng.randrange(256);old[4]|=rng.randrange(16)<<2
    elif mode==2:
        old[4]|=want_high;old[7]=want_low|(cached&3)
    expected=old.copy();traffic=[];result=0
    if x<width and y<height:
        if old[5]!=group:
            expected[5]=group;expected[6]=v;expected[4]&=0xc3;expected[7]=0
            traffic.append((False,1,0xf7e8+group,1))
        if v&(1<<(ti&7)):
            if (expected[4]&0x3c)==want_high and (expected[7]&0xfc)==want_low:
                result=expected[7]&3
            else:
                addr=0x82c0+ti*16+(y&7)*2+((x&7)//4)
                traffic.append((False,0,addr,1))
                result=(raw>>(6-2*(x&3)))&3
                expected[4]=(expected[4]&0xc3)|want_high;expected[7]=want_low|result
    cpu.mem[base:base+8]=old
    cpu.spi[(1,0xf7e8+group)]=v
    cpu.spi[(0,(0x82c0+ti*16+(y&7)*2+((x&7)//4))&65535)]=raw
    cpu.setword(24,x);cpu.setword(22,y)
    run(cpu,'World_TriggerAt')
    assert cpu.r[24]==result,(x,y,mode,occupied,raw,cpu.r[24],result)
    assert cpu.mem[base:base+8]==expected,(x,y,mode,list(cpu.mem[base:base+8]),list(expected))
    assert cpu.traffic==traffic,(cpu.traffic,traffic)
    cases['trigger']+=1

if not any(flag in sys.argv for flag in ('--hazard-batch-only','--exit-only','--hazard-pixels-only','--hash-only','--contact-only','--occurrence-only','--mask-only','--circle-only','--collision-only')):
    # Every resident tile and both empty/occupied states across all cache paths.
    for ti in range(76*25):
        for mode in range(3):
            for occupied in range(2):
                trigger_case((ti%76)*8+(ti&7),(ti//76)*8+((ti//8)&7),mode,occupied,rng.randrange(256),ti&3)
    # All packed byte values, pixel positions, rows, and decode-shift values.
    for raw in range(256):
        for x in range(8):
            trigger_case(x,raw&7,raw%2,True,raw)
    for width,height in ((1,1),(7,9),(608,200),(0,0)):
        for x,y in ((width,0),(0,height),(65535,0),(0,65535)):
            trigger_case(x,y,0,True,255,width=width,height=height)

def collision_case(name,width,height,flags,x,y,hit,front=0,pointer=0x700):
    cpu=fixture();base=sym['loadChunk'];hud=sym['hudVram']
    cpu.mem[base:base+5]=bytes([width&255,width>>8,height&255,height>>8,flags|0xc0])
    cpu.mem[sym['hudFrontPage']]=front;cpu.mem[hud:hud+114]=bytes([0x91]*114)
    physics=name=='World_PhysicsSolidAt'
    cache=hud+57*(front^1)+10 if physics else pointer
    if physics:
        for i in range(4):cpu.mem[cache+i*10:cache+i*10+2]=b'\xff\xff'
    elif cache:cpu.mem[cache-1:cache+11]=bytes([0x39,255,255,*([0x55]*8),0x93])
    nx=x%width if flags&1 else x;ny=y%height if flags&2 else y
    valid=bool(cache and 0<=nx<width and 0<=ny<height)
    if valid:
        ti=(ny//8)*76+nx//8;entry=cache+((ti&3)*10 if physics else 0)
        rows=bytes(rng.randrange(256) for _ in range(8))
        cpu.mem[entry:entry+2]=(ti if hit else 65535).to_bytes(2,'little')
        cpu.mem[entry+2:entry+10]=rows if hit else bytes([0x55]*8)
        cpu.spi.update({(0,0xc00+ti*8+i):b for i,b in enumerate(rows)})
    expected=cpu.mem.copy()
    if valid:
        expected[entry:entry+2]=ti.to_bytes(2,'little');expected[entry+2:entry+10]=rows
        result=int(bool(rows[ny&7]&(128>>(nx&7))))
    else:result=0
    if physics:cpu.setword(24,x);cpu.setword(22,y)
    else:cpu.setword(24,cache);cpu.setword(22,x);cpu.setword(20,y)
    run(cpu,name)
    assert cpu.r[24]==result,(name,width,height,flags,x,y,hit,front,cpu.r[24],result)
    assert cpu.mem==expected,(name,width,height,flags,x,y,hit,front)
    assert len(cpu.traffic)==int(valid and not hit),cpu.traffic
    cases['wrapped_collision' if 'Wrapped' in name or physics else 'probe']+=1

if not any(flag in sys.argv for flag in ('--hazard-batch-only','--exit-only','--hazard-pixels-only','--hash-only','--contact-only','--occurrence-only','--mask-only','--circle-only','--trigger-only')):
    for ti in range(76*25):
        for hit in range(2):
            collision_case('World_ProbeSolid',608,200,0,(ti%76)*8+(ti&7),(ti//76)*8+((ti//8)&7),hit)
    for width,height in ((1,1),(7,9),(96,64),(303,127),(608,200)):
        xs=(-2*width-1,-1,0,1,width-1,width,width+1,2*width+3)
        ys=(-2*height-1,-1,0,1,height-1,height,height+1,2*height+3)
        for flags in range(4):
            for x in xs:
                for y in ys:
                    for hit in range(2):
                        collision_case('World_ProbeSolidWrapped',width,height,flags,x,y,hit)
                        for front in range(2):collision_case('World_PhysicsSolidAt',width,height,flags,x,y,hit,front)
    for flags in range(4):
        for x in (-32768,-1,32767):
            for y in (-32768,-1,32767):
                collision_case('World_ProbeSolidWrapped',608,200,flags,x,y,False)
                for front in range(2):collision_case('World_PhysicsSolidAt',608,200,flags,x,y,False,front)
        collision_case('World_ProbeSolidWrapped',608,200,flags,9,9,False,pointer=0)

if len(sys.argv)==1 or '--occurrence-only' in sys.argv:
    def occurrence_case(h,index,packed,meta,pointer=0x780):
        cpu=fixture();hp=0x700
        cpu.mem[hp:hp+8]=bytes(h)
        cpu.mem[0x780:0x787]=bytes([0xa5]*7)
        expected=cpu.mem.copy()
        valid=bool(pointer and h[6]>=3 and index<h[7])
        addr=(0xf988+h[4]*5+h[5]*4+index*5)&65535
        raw=packed.to_bytes(4,'little')+bytes([meta])
        cpu.spi.update({(0,(addr+i)&65535):b for i,b in enumerate(raw)})
        if valid:
            expected[pointer:pointer+7]=bytes([packed&255,(packed>>8)&3,(packed>>10)&255,
                ((packed>>18)&31)+1,((packed>>23)&31)+1,(packed>>28)&3,meta])
        cpu.setword(24,hp);cpu.r[22]=index;cpu.setword(20,pointer)
        run(cpu,'World_ReadOccurrence')
        assert cpu.r[24]==int(valid and ((packed>>28)&3)<=2),(h,index,packed)
        assert cpu.mem==expected,(h,index,hex(packed),list(cpu.mem[0x780:0x787]),list(expected[0x780:0x787]))
        assert cpu.traffic==([(False,0,addr,5)] if valid else []),cpu.traffic
        cases['occurrence']+=1
    # Field boundaries, every possible byte in each packed position and metadata.
    for lane in range(4):
        for value in range(256):
            for background in (0,0xffffffff,0xa55aa55a):
                packed=(background&~(255<<(lane*8)))|(value<<(lane*8))
                occurrence_case([71,82,51,52,7,9,3,63],value%63,packed,value)
    # Header offsets, index boundaries, invalid versions/pointers, wrapping addresses.
    for hc in (0,1,63,255):
        for ec in (0,1,63,255):
            for version in (0,1,2,3,4,255):
                for index in (0,1,62,63,254,255):
                    for count in (0,1,63,255):
                        occurrence_case([0,0,0,0,hc,ec,version,count],index,rng.getrandbits(32),rng.randrange(256))
    occurrence_case([0,0,0,0,0,0,3,1],0,0,0,pointer=0)

if len(sys.argv)==1 or '--contact-only' in sys.argv:
    def contact_case(width,height,flags,ox,oy,ow,oh,x,y):
        cpu=fixture();ptr=0x700;desc=sym['loadChunk']
        cpu.mem[ptr:ptr+7]=bytes([ox&255,ox>>8,oy,ow,oh,2,0xa5])
        cpu.mem[desc:desc+8]=bytes([width&255,width>>8,height&255,height>>8,flags,0,0,0])
        expected=cpu.mem.copy()
        dx=((x+width-ox)&65535)%width if flags&1 and width else x-ox
        dy=((y+height-oy)&65535)%height if flags&2 and height else y-oy
        result=int(0<=dx<ow and 0<=dy<oh)
        if (flags&1 and not width) or (flags&2 and not height):result=0
        cpu.setword(24,ptr);cpu.setword(22,x);cpu.setword(20,y)
        run(cpu,'World_OccurrenceContains')
        assert cpu.r[24]==result,(width,height,flags,ox,oy,ow,oh,x,y,result,cpu.r[24])
        assert cpu.mem==expected and not cpu.traffic
        cases['contact']+=1
    for width,height in ((1,1),(7,9),(96,64),(303,127),(608,200)):
        for flags in range(4):
            for ox,oy in ((0,0),(width-1,height-1),(1023,255)):
                for ow,oh in ((1,1),(3,7),(32,32)):
                    for x in (0,1,width-1,width,65535,ox,(ox+ow-1)&65535,(ox+ow)&65535):
                        for y in (0,1,height-1,height,65535,oy,oy+oh-1,oy+oh):
                            contact_case(width,height,flags,ox,oy,ow,oh,x,y)
    for _ in range(4096):
        contact_case(rng.randrange(1,609),rng.randrange(1,201),rng.randrange(256),
            rng.randrange(1024),rng.randrange(256),rng.randrange(1,33),rng.randrange(1,33),
            rng.randrange(65536),rng.randrange(65536))
    contact_case(0,200,1,0,0,1,1,0,0)
    contact_case(608,0,2,0,0,1,1,0,0)

if len(sys.argv)==1 or '--hash-only' in sys.argv:
    def hash_case(ti,depth,first,second,overflow,found=True,full=False,pointer=0x700):
        cpu=fixture();cpu.mem[0x6ff:0x704]=bytes([0x99,0x12,0x34,0x56,0x88])
        expected=cpu.mem.copy();slot=((ti*37)^(ti>>3))&255;key=(ti+1)&65535
        count=256 if full else depth+1;traffic=[]
        other=((key+1)&2047) or 1
        for n in range(count):
            addr=0xf8d6+((slot+n)&255)*3
            packed=other|(rng.randrange(64)<<11)|(rng.randrange(64)<<17)|(rng.randrange(2)<<23)
            if n==depth and not full:
                packed=(key|(first<<11)|(second<<17)|(overflow<<23)) if found else (first<<11)|(second<<17)|(overflow<<23)
            cpu.spi.update({(1,addr+i):b for i,b in enumerate(packed.to_bytes(3,'little'))})
            traffic.append((False,1,addr,3))
        result=int(found and not full and pointer!=0)
        if pointer:expected[pointer:pointer+3]=bytes([first,255 if second==63 else second,overflow]) if result else bytes([255,255,0])
        cpu.setword(24,ti);cpu.setword(22,pointer)
        run(cpu,'World_FindTriggerHash')
        assert cpu.r[24]==result,(ti,depth,first,second,overflow,found,full)
        assert cpu.mem==expected,(ti,depth,list(cpu.mem[0x700:0x703]),list(expected[0x700:0x703]))
        assert cpu.traffic==(traffic if pointer else []),(ti,depth,cpu.traffic,traffic)
        cases['hash']+=1
    # Every resident tile and slot-hash contribution, populated and empty.
    for ti in range(1900):
        hash_case(ti,0,ti&63,(ti*7)&63,ti&1)
        hash_case(ti,0,ti&63,63,ti&1,found=False)
    # Exhaust all packed result fields, including second-occurrence sentinel.
    for first in range(64):
        for second in range(64):
            for overflow in range(2):hash_case(123,0,first,second,overflow)
    # Every initial hash slot, collision chains and wrap at slot 255.
    starts={}
    for ti in range(1900):starts.setdefault(((ti*37)^(ti>>3))&255,ti)
    assert len(starts)==256
    for ti in starts.values():
        for depth in (1,7,255):
            hash_case(ti,depth,17,62,1)
        hash_case(ti,0,0,0,0,found=False,full=True)
    for ti in (1900,2046):hash_case(ti,255,63,63,1)
    hash_case(0,0,0,0,0,pointer=0)

if len(sys.argv)==1 or '--hazard-pixels-only' in sys.argv:
    def hazard_pixels_case(y,phase,records,fill=None,pointer=0x700):
        cpu=fixture();rec=0x780
        cpu.mem[rec:rec+len(records)*2]=bytes(v for pair in records for v in pair)
        row=bytes([fill]*48) if fill is not None else bytes(rng.randrange(256) for _ in range(48))
        cpu.mem[0x700:0x730]=row
        expected=cpu.mem.copy();phase&=3
        if pointer:
            for packed,length in records:
                x=packed&127;fire=bool(packed&128)
                off=(phase+2*y)&7 if fire else (2*phase+y)&7
                color=(8 if phase&1 else 10) if fire else (7 if phase&1 else 12)
                if x>=96:continue
                length=min(length,96-x)
                for k in range(off,length,8):
                    px=x+k;at=pointer+px//2;shift=0 if px&1 else 4
                    if ((expected[at]>>shift)&15)!=1:
                        expected[at]=(expected[at]&~(15<<shift))|(color<<shift)
        cpu.setword(24,pointer);cpu.r[22]=y;cpu.r[20]=phase;cpu.setword(18,rec);cpu.r[16]=len(records)
        run(cpu,'World_AnimateHazardRuns')
        assert cpu.mem==expected,(y,phase,records,fill)
        assert not cpu.traffic
        cases['hazard_pixels']+=1
    for value in range(256):
        for fire in (0,128):
            for phase in range(4):
                for y in range(8):
                    for x in (0,1):hazard_pixels_case(y,phase,[(fire|x,96)],value)
    for x in (0,1,7,8,87,88,94,95,96,127):
        for length in range(256):
            for fire in (0,128):
                for phase in range(4):hazard_pixels_case((length*3)&63,phase,[(fire|x,length)])
    for _ in range(2048):
        hazard_pixels_case(rng.randrange(64),rng.randrange(256),[(rng.randrange(256),rng.randrange(256)) for _ in range(rng.randrange(9))])
    hazard_pixels_case(0,0,[])
    hazard_pixels_case(0,0,[(0,96)],pointer=0)

if len(sys.argv)==1 or '--exit-only' in sys.argv:
    def signed16(v):return ((v+32768)&65535)-32768
    def exit_delta(a,b,span,wrap):
        d=signed16(a-b)
        if wrap and span:
            half=span//2
            if d>half:d=signed16(d-span)
            elif d < -half:d=signed16(d+span)
        return d
    def exit_case(width,height,flags,x,y,exits,hatches=0,pointer=0x700):
        cpu=fixture();desc=sym['loadChunk']
        cpu.mem[0x6ff:0x709]=bytes([0xa5,71,82,51,52,hatches,len(exits),3,17,0x5a])
        cpu.mem[desc:desc+8]=bytes([width&255,width>>8,height&255,height>>8,flags,0x98,0x76,0x54])
        expected=cpu.mem.copy();base=(0xf988+hatches*5)&65535;traffic=[];result=0
        for i,(ex,ey) in enumerate(exits):
            raw=ex.to_bytes(2,'little')+ey.to_bytes(2,'little')
            addr=(base+i*4)&65535
            cpu.spi.update({(0,(addr+k)&65535):b for k,b in enumerate(raw)})
            if pointer and not result:
                expected[pointer:pointer+4]=raw;traffic.append((False,0,addr,4))
                dx=exit_delta(x,ex,width,flags&1);dy=exit_delta(y,ey,height,flags&2)
                if -3<=dx<3 and -3<=dy<3:result=min(i+1,3)
        cpu.setword(24,x);cpu.setword(22,y);cpu.setword(20,pointer)
        run(cpu,'World_ExitFromHeader')
        assert cpu.r[24]==result,(width,height,flags,x,y,exits,result,cpu.r[24])
        assert cpu.mem==expected,(width,height,flags,x,y,exits)
        assert cpu.traffic==traffic,(exits,cpu.traffic,traffic)
        cases['exit']+=1
    for width,height in ((1,1),(7,9),(96,64),(303,127),(608,200)):
        xs=(-width-1,-width,-4,-3,0,2,3,width,width+1,-(width//2),width//2,-(width//2)-1,width//2+1)
        ys=(-height-1,-height,-4,-3,0,2,3,height,height+1,-(height//2),height//2,-(height//2)-1,height//2+1)
        for flags in range(4):
            for ex,ey in ((0,0),(width-1,height-1),(32768,65535)):
                for dx in xs:
                    for dy in ys:exit_case(width,height,flags,(ex+dx)&65535,(ey+dy)&65535,[(ex,ey)])
    for hatches in (0,1,63,255):
        for count in (0,1,2,3,8,255):
            exits=[(200+i,100) for i in range(count)]
            exit_case(608,200,0,0,0,exits,hatches)
            for hit in sorted({0,1,count-1}):
                if hit<0 or hit>=count:continue
                row=exits.copy();row[hit]=(0,0)
                exit_case(608,200,0,0,0,row,hatches)
            if count:exit_case(608,200,0,0,0,[(0,0)]*count,hatches)
    for _ in range(4096):
        width=rng.randrange(609);height=rng.randrange(201);flags=rng.randrange(256)
        x=rng.randrange(65536);y=rng.randrange(65536)
        exits=[(rng.randrange(65536),rng.randrange(65536)) for _ in range(rng.randrange(9))]
        if exits and rng.randrange(2):exits[rng.randrange(len(exits))]=((x+rng.randrange(-5,6))&65535,(y+rng.randrange(-9,10))&65535)
        exit_case(width,height,flags,x,y,exits,rng.randrange(256))
    exit_case(0,0,3,0,0,[(0,0)])
    exit_case(608,200,3,0,0,[(0,0)],pointer=0)

if len(sys.argv)==1 or '--hazard-batch-only' in sys.argv:
    def hazard_batch_case(kind,start,length,used,count,address,overflow=0,pointer=0x700):
        cpu=fixture();oc=0x920;cp=0x922;ap=0x924;op=0x926
        initial=bytes(rng.randrange(256) for _ in range(16));cpu.mem[pointer:pointer+16]=initial
        cpu.mem[oc]=used;cpu.mem[cp:cp+2]=count.to_bytes(2,'little')
        cpu.mem[ap:ap+2]=address.to_bytes(2,'little');cpu.mem[op]=overflow
        for i in range(-1,17):cpu.spi[(1,(address+i)&65535)]=0xa5
        cpu.spi[(0,address)]=0x3c
        expected=cpu.mem.copy();spi=cpu.spi.copy();traffic=[]
        if kind in (1,2):
            if count>=497:expected[op]=1
            else:
                expected[pointer+used*2]=start|(128 if kind==2 else 0)
                expected[pointer+used*2+1]=length
                expected[oc]=used+1;expected[cp:cp+2]=(count+1).to_bytes(2,'little')
                if used==7:
                    for i in range(16):spi[(1,(address+i)&65535)]=expected[pointer+i]
                    expected[ap:ap+2]=((address+16)&65535).to_bytes(2,'little');expected[oc]=0
                    traffic=[(True,1,address,16)]
        cpu.r[24]=kind;cpu.r[22]=start;cpu.r[20]=length;cpu.setword(18,pointer)
        cpu.setword(16,oc);cpu.setword(14,cp);cpu.setword(12,ap);cpu.setword(10,op)
        run(cpu,'World_HazardFlushRun')
        assert cpu.mem==expected,(kind,start,length,used,count,address,overflow)
        assert cpu.spi==spi and cpu.traffic==traffic,(kind,used,count,address,cpu.traffic)
        cases['hazard_batch']+=1
    for kind in range(256):
        for count in (0,495,496,497,65535):
            for used in range(8):hazard_batch_case(kind,rng.randrange(256),rng.randrange(256),used,count,0xfff8)
    for kind in (1,2):
        for start in range(256):
            for length in (0,1,8,96,255):
                for used in range(8):hazard_batch_case(kind,start,length,used,496,(0,0xfff0,0xfff8,65535)[used&3],pointer=0x7f9)
    for _ in range(4096):
        hazard_batch_case(rng.randrange(1,3),rng.randrange(256),rng.randrange(256),rng.randrange(8),
            rng.choice((0,1,254,255,256,494,495,496,497,498,32767,32768,65535)),
            rng.randrange(65536),rng.choice((0,1,255)),pointer=rng.choice((0x700,0x7f9,0x8ff)))
    # Repeated calls through every batch boundary, capacity and overflow.
    cpu=fixture();pointer=0x700;oc=0x920;cp=0x922;ap=0x924;op=0x926
    cpu.mem[ap:ap+2]=(0xfff8).to_bytes(2,'little');expected=cpu.mem.copy();spi={};traffic=[]
    for i in range(505):
        kind=1+(i&1);start=(i*7)%96;length=1+i%32
        count=int.from_bytes(expected[cp:cp+2],'little');used=expected[oc]
        if count>=497:expected[op]=1
        else:
            expected[pointer+used*2]=start|(128 if kind==2 else 0);expected[pointer+used*2+1]=length
            expected[oc]=used+1;expected[cp:cp+2]=(count+1).to_bytes(2,'little')
            if used==7:
                address=int.from_bytes(expected[ap:ap+2],'little')
                for j in range(16):spi[(1,(address+j)&65535)]=expected[pointer+j]
                traffic.append((True,1,address,16))
                expected[ap:ap+2]=((address+16)&65535).to_bytes(2,'little');expected[oc]=0
        cpu.r[24]=kind;cpu.r[22]=start;cpu.r[20]=length;cpu.setword(18,pointer)
        cpu.setword(16,oc);cpu.setword(14,cp);cpu.setword(12,ap);cpu.setword(10,op)
        cpu.calls=[0];cpu.stack=[];cpu.cycles=0
        run(cpu,'World_HazardFlushRun')
        assert cpu.mem==expected and cpu.spi==spi and cpu.traffic==traffic,i
        cases['hazard_batch']+=1
    assert len(traffic)==62 and expected[oc]==1 and expected[op]==1
    # Relocated initializer still changes only the four cache tags.
    for pointer in (0,0x700,0x7f9):
        cpu=fixture();cpu.mem[0x700:0x830]=bytes(rng.randrange(256) for _ in range(0x130));expected=cpu.mem.copy()
        if pointer:
            for i in range(4):expected[pointer+i*10:pointer+i*10+2]=b'\xff\xff'
        cpu.setword(24,pointer);run(cpu,'World_SolidCacheInit')
        assert cpu.mem==expected and not cpu.traffic
        cases['init']+=1

report=dict(passed=True,cases=cases,cycles_excluding_spi_and_hud={k:[min(v),max(v)] for k,v in cycles.items()},
    maximum_stack_bytes_excluding_spi_and_hud=peak,
    rom_sha256=hashlib.sha256((root/'default/MEGALEMM.uze').read_bytes()).hexdigest())
(out/('hazard-batch.json' if '--hazard-batch-only' in sys.argv else 'exit.json' if '--exit-only' in sys.argv else 'hazard-pixels.json' if '--hazard-pixels-only' in sys.argv else 'hash.json' if '--hash-only' in sys.argv else 'contact.json' if '--contact-only' in sys.argv else 'occurrence.json' if '--occurrence-only' in sys.argv else 'collision.json' if '--collision-only' in sys.argv else 'trigger.json' if '--trigger-only' in sys.argv else 'circle-tile.json' if '--circle-only' in sys.argv else 'mask-tile.json' if '--mask-only' in sys.argv else 'world-assembly.json')).write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
