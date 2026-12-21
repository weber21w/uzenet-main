"""Check linked AVR blitters using the read-only SpiRamTiles instruction model.

All expected pixels are calculated independently from packed SMS nibbles.
The complete sprite/admission path is separately timed in compare_spi_renderer.
"""
import re,subprocess,sys,json
from build import ROOT,BUILD,tool

def check():
    sys.path.insert(0,str(ROOT.parent/'SpiRamTiles/tools'))
    from test_scanout import AVR
    c=AVR('smb3')
    dump=subprocess.check_output([tool('avr-objdump'),'-dz',str(BUILD/'GoldenAxeWarrior.elf')],text=True)
    symbols={n:int(a,16) for a,n in re.findall(r'^([0-9a-f]+) <([^>]+)>:',dump,re.M)}
    c.code={}
    for line in dump.splitlines():
        m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)\s*(\w+)\s*(.*)',line)
        if m:
            pc,raw,op,args=m.groups();target=re.search(r';\s*0x([0-9a-f]+)',args)
            c.code[int(pc,16)]=(len(raw.split()),op,args.split(';')[0].strip(),int(target[1],16) if target else None)
    c.flash[:len((BUILD/'GoldenAxeWarrior.bin').read_bytes())]=(BUILD/'GoldenAxeWarrior.bin').read_bytes()
    data=json.loads((BUILD/'symbols.json').read_text());vr=data['vram'];ram=data['ram_tiles']
    palette_at=0xf100;src=0x3000;dst=0x3200
    saved=list(range(2,18))+[28,29]
    def reset():
        c.r=[(i*13+7)&255 for i in range(32)];c.r[1]=0
        c.stack=[];c.calls=[];c.cycles=0
    def run(name):
        before=[c.r[r] for r in saved]
        c.run(symbols[name],-1)
        assert c.r[1]==0 and not c.stack and [c.r[r] for r in saved]==before,(name,'ABI')
    spans=0
    for seed in range(256):
        raw=bytes((seed+73*i)&255 for i in range(4))
        pal=bytes((seed+29*i)&255 for i in range(16))
        c.flash[palette_at:palette_at+16]=pal;c.mem[src:src+4]=raw
        for mode in range(4):
            for start in range(8):
                for count in range(1,(start+1 if mode&1 else 8-start)+1):
                    reset();c.mem[dst-1:dst+9]=bytes([0xa5])*10
                    c.setword(24,dst);c.setword(22,src);c.setword(20,palette_at)
                    c.r[18]=start;c.r[16]=count;c.r[14]=mode
                    expected=bytearray([0xa5])*10
                    for i in range(count):
                        col=start+(-i if mode&1 else i);index=(raw[col//2]>>(0 if col&1 else 4))&15
                        if index:expected[1+i]=(pal[index]&63)|128 if mode&2 else pal[index]
                    run('game_sprite_span')
                    assert c.mem[dst-1:dst+9]==expected,(seed,mode,start,count)
                    assert c.mem[src:src+4]==raw
                    spans+=1
    cells=0
    positions=[(120+x,64+y) for y in range(8) for x in range(8)]+[(0,0),(248,0),(0,152),(248,152)]
    for seed in (0,17,255):
        raw=bytes((seed+73*i)&255 for i in range(32));pal=bytes((seed+29*i)&255 for i in range(16))
        c.flash[palette_at:palette_at+16]=pal;c.mem[src:src+32]=raw
        tilemap=bytes((i*7+3)%30 for i in range(768));c.mem[vr:vr+768]=tilemap
        for mode in range(8):
            for x,y in positions:
                reset();original=bytes((i*11+seed)&255 for i in range(1920))
                # VRAM immediately precedes the tile pool in the linked image.
                prefix=bytes([tilemap[-1]]) if ram==vr+768 else b'\x5a'
                c.mem[ram-1:ram+1921]=prefix+original+b'\xa5';expected=bytearray(original)
                c.r[24]=x;c.r[22]=y;c.setword(20,src);c.setword(18,palette_at);c.r[16]=mode
                for yy in range(8):
                    for xx in range(8):
                        col=7-xx if mode&1 else xx;row=7-yy if mode&2 else yy
                        index=(raw[row*4+col//2]>>(0 if col&1 else 4))&15
                        at=tilemap[((y+yy)//8)*32+(x+xx)//8]*64+((y+yy)&7)*8+((x+xx)&7)
                        if index:expected[at]=(pal[index]&63)|128 if mode&4 else pal[index]
                run('game_sprite_cell')
                assert c.mem[ram-1:ram+1921]==prefix+expected+b'\xa5',(seed,mode,x,y)
                assert c.mem[vr:vr+768]==tilemap and c.mem[src:src+32]==raw
                cells+=1
    copies=0
    for source in (0x20ff,0x7fe0,0xefc0):
        for target in (0x30ff,0x31e0):
            reset();raw=bytes((i*73+source)&255 for i in range(64))
            c.flash[source:source+64]=raw;c.mem[target-1:target+65]=bytes([0xa5])*66
            c.setword(24,target);c.setword(22,source);run('game_sprite_copy_tile')
            assert c.mem[target-1:target+65]==b'\xa5'+raw+b'\xa5'
            copies+=1
    # Synthetic poses exercise duplicates, already-resident tiles, clipping,
    # signed six-bit X, signed Y, empty/fully off-screen and 24-entry coverage.
    # This uses the production linked instructions, not the host C fallback.
    pose_at=0x3300;needed_at=0x3400;admissions=0;max_admitted=0
    shapes=[[],[(0,0)],[(0,0),(0,0),(8,0),(0,8)],
            [(-32,-32),(24,24),(-8,0),(0,-8)],
            [(x,y) for y in (0,16) for x in (-16,0,16)]]
    positions=[(120+x,64+y) for y in range(8) for x in range(8)]
    positions += [(x,y) for x in (-64,-33,-8,-7,-1,0,248,249,255,256,288,320)
                  for y in (-64,-8,-7,-1,0,152,153,159,160,192)]
    for resident in (False,True):
        tilemap=bytes((i%30 if resident and i%3==0 else 30+(i%226)) for i in range(768))
        c.mem[vr:vr+768]=tilemap
        for shape in shapes:
            pose=bytes([len(shape)|(128 if resident else 0)])+b''.join(bytes([(x&63)|((i&3)<<6),y&255,0]) for i,(x,y) in enumerate(shape))
            c.mem[pose_at:pose_at+len(pose)]=pose
            for x,y in positions:
                expected=[]
                for dx,dy in shape:
                    for ty in range((y+dy)//8,(y+dy+7)//8+1):
                        for tx in range((x+dx)//8,(x+dx+7)//8+1):
                            pos=ty*32+tx
                            if 0<=tx<32 and 0<=ty<20 and tilemap[pos]>=30 and pos not in expected:expected.append(pos)
                assert len(expected)<=24
                max_admitted=max(max_admitted,len(expected))
                reset();c.mem[needed_at-1:needed_at+49]=bytes([0xa5])*50
                c.setword(24,x);c.setword(22,y);c.setword(20,pose_at);c.setword(18,needed_at)
                run('game_sprite_needed');assert c.r[24]==len(expected),(shape,x,y,c.r[24],expected)
                raw=b''.join(pos.to_bytes(2,'little') for pos in expected)
                assert c.mem[needed_at-1:needed_at+49]==b'\xa5'+raw+bytes([0xa5])*(49-len(raw)),(shape,x,y)
                assert c.mem[vr:vr+768]==tilemap
                admissions+=1
    assert max_admitted==24
    # Already-admitted lists: every legal used/count pair, all source-tile
    # indices, two flash windows and page-crossing list/dirty pointers.
    preparations=0;dirty_at=0x35ff;needed_at=0x33ff
    for flash_base in (0x4000,0x6000):
        artwork=bytes((i*73+(i>>6)*19)&255 for i in range(226*64))
        c.flash[flash_base:flash_base+len(artwork)]=artwork
        for count in range(25):
            for used in range(31-count):
                reset();tilemap=bytearray((i*37)%226+30 for i in range(768))
                positions=[(i*127+used*19)%768 for i in range(count)]
                assert len(set(positions))==count
                raw=b''.join(pos.to_bytes(2,'little') for pos in positions)
                original=bytes((i*11+17)&255 for i in range(1920));expected=bytearray(original)
                expected_dirty=bytearray([0xa5])*62
                c.mem[vr:vr+768]=tilemap
                c.mem[ram:ram+1921]=original+b'\xa5'
                prefix=bytes([tilemap[-1]]) if ram==vr+768 else b'\x5a'
                c.mem[ram-1]=prefix[0]
                c.mem[needed_at:needed_at+len(raw)]=raw
                c.mem[dirty_at-1:dirty_at+61]=expected_dirty
                for i,pos in enumerate(positions):
                    source=tilemap[pos]-30;slot=used+i
                    expected[slot*64:slot*64+64]=artwork[source*64:source*64+64]
                    expected_dirty[1+slot*2:3+slot*2]=pos.to_bytes(2,'little')
                    tilemap[pos]=slot
                c.setword(24,needed_at);c.r[22]=count;c.r[20]=used
                c.setword(18,dirty_at);c.setword(16,flash_base)
                run('game_sprite_prepare')
                assert c.r[24]==used+count and c.mem[vr:vr+768]==tilemap,(count,used)
                assert c.mem[ram:ram+1921]==expected+b'\xa5',(count,used)
                # The byte preceding RAM tiles is the last VRAM entry; the
                # prepare list may legitimately update it.
                assert c.mem[ram-1]==(tilemap[-1] if ram==vr+768 else prefix[0])
                assert c.mem[dirty_at-1:dirty_at+61]==expected_dirty,(count,used)
                assert c.mem[needed_at:needed_at+len(raw)]==raw
                preparations+=1
    result=dict(spans=spans,cells=cells,background_copies=copies,admissions=admissions,preparations=preparations,max_admitted=max_admitted,all_alignments=True,all_flips=True,peer_tint=True,transparency=True,guards_and_abi=True)
    (BUILD/'sprite-blitter-check.json').write_text(json.dumps(result,indent=2)+'\n')
    print('PASS linked AVR blitters:',result)

if __name__=='__main__':check()
