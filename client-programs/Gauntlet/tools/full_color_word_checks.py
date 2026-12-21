"""Native allocator boundary checks used by the streamed-renderer fixture."""
import struct


def check_row_keys(c):
    """Independent nibble packing and opacity oracle for every fine-X head."""
    rows=[[0]*16,[15]*16,[0,15]*8,[15,0]*8]
    for pixel in range(16):
        for value in range(1,16):
            row=[0]*16;row[pixel]=value;rows.append(row)
    # Reproducible mixed rows include transparent holes and every index.
    for seed in range(64):
        rows.append([0 if (seed+pixel)%3==0 else ((seed*7+pixel*11)^(seed>>2))&15 for pixel in range(16)])
    count=0
    for pixels in rows:
        source=bytes(pixels[n]<<4|pixels[n+1] for n in range(0,16,2))
        for fine in range(4):
            padded=[0]*fine+pixels+[0]*(4-fine);keys=[]
            for group in range(5):
                key=0
                for value in padded[group*4:group*4+4]:key=key<<4|value
                keys.append(key)
            expected=sum(1<<group for group,key in enumerate(keys) if key)
            c.write('SRAM',0x500,source)
            c.write('SRAM',0x59f,b'\xa5'+bytes([204])*10+b'\x5a')
            result,_=c.call('FullColorWordRowKeys',[(24,0x500,2),(22,fine,1)])
            assert result==expected,('Row opacity mask',pixels,fine,result,expected)
            assert c.api.memory('SRAM',0x59f,12)==b'\xa5'+struct.pack('<5H',*keys)+b'\x5a',('Row key packing/bounds',pixels,fine)
            count+=1
    return count


def check_physical_rows(c):
    """Exhaust the bounded world-to-circular-row helper, including both wraps."""
    for y in range(480):
        result,_=c.call('FullColorWordPhysicalRow',[(24,y,2)])
        assert result==y%200,('Physical pixel row',y,result)
    return 480


def check_floor_pairs(c,layout):
    """Compare both occupied cells across bitmap-byte and circular-row seams."""
    bitmap=bytes(((n*73)^(n>>1))&255 for n in range(100))
    c.write('SPIRAM',layout['FC_WORD_DIRTY_BASE'],bitmap)
    count=0
    for y in (0,24,25,49,50,58,59,255):
        for x in range(64):
            expected=any(bitmap[(y%25)*4+(((x+dx)>>3)&3)]&(1<<((x+dx)&7)) for dx in (0,1))
            result,_=c.call('FullColorWordOccupiedPair',[(24,x,1),(22,y,1)])
            assert bool(result)==expected,('Paired occupancy',x,y,result,expected)
            count+=1
    c.call('FullColorWordFrameInit')
    return count


def check_patch_masks(c):
    """Cover every native tile position, including byte/row seams and row59."""
    region=bytes(((n*73)^(n>>1))&255 for n in range(100))
    c.write('SRAM',0x500,region);count=0
    for y in range(60):
        for first in range(0,64,8):
            commands=bytearray();expected=[]
            for x in range(first,first+8):
                visible=(x+y)%5!=0
                commands.extend((x,y|(128 if visible else 0),18,0))
                mask=0
                if visible:
                    for dy in range(2):
                        if y+dy>=60:continue
                        for dx in range(2):
                            col=(x+dx)&31
                            if region[((y+dy)%25)*4+(col>>3)]&(1<<(col&7)):mask|=1<<(dy*3+dx)
                expected.append(mask)
            c.write('SRAM',0x5b0,commands)
            any_mask,_=c.call('FullColorWordPatchMasks')
            assert c.api.memory('SRAM',0x5d8,8)==bytes(expected),('Patch tile masks',y,first,expected)
            combined=0
            for mask in expected:combined|=mask
            assert any_mask==combined,('Patch mask aggregate',y,first)
            count+=8
    for commands in (bytes(32),bytes((0,188,18,0))*8,bytes((31,255,18,0))*8):
        c.write('SRAM',0x5b0,commands)
        status,_=c.call('FullColorWordPatchMasks')
        assert not status and c.api.memory('SRAM',0x5d8,8)==bytes(8),'Invisible/invalid patch masks'
        count+=8
    return count


def check_restore_masks(c,layout):
    """Check sparse/dense run scans, byte seams and ownership intersections."""
    masks=(0,0xffffffff,1,1<<31,0x80000001,0x81818181,0x0ff80f07,0x00ff0ff0,0xaaaaaaaa)
    count=0
    for row in (0,24):
        for mask in masks:
            raw=mask.to_bytes(4,'little');c.write('SRAM',0x580+row*4,raw)
            for first in range(33):
                start=next((x for x in range(first,32) if mask&(1<<x)),None)
                width=0
                if start is not None:
                    while width<4 and start+width<32 and mask&(1<<(start+width)):width+=1
                c.call('FullColorWordRestoreSpan',[(24,row,1),(22,first,1)])
                actual=c.api.command('READ_REGS')['regs'][24:26]
                assert actual==([start,width] if width else [0,0]),('Restore span',row,hex(mask),first,actual)
                assert c.api.memory('SRAM',0x580+row*4,4)==raw,'Span scan changed ownership bits'
                count+=1
    for row in (25,255):
        c.call('FullColorWordRestoreSpan',[(24,row,1),(22,0,1)])
        assert c.api.command('READ_REGS')['regs'][24:26]==[0,0],'Out-of-range restore row'
        count+=1
    dirty=bytes((n*47+19)&255 for n in range(100));region=bytes((n*113+7)&255 for n in range(100))
    c.write('SPIRAM',layout['FC_WORD_DIRTY_BASE'],dirty)
    for row in range(25):
        c.write('SRAM',0x580,region);expected=bytearray(region);combined=0
        for n in range(row*4,row*4+4):expected[n]&=dirty[n];combined|=expected[n]
        actual,_=c.call('FullColorWordRestoreIntersect',[(24,row,1)])
        assert actual==combined and c.api.memory('SRAM',0x580,100)==expected,('Restore ownership intersection',row)
        count+=1
    assert c.api.memory('SPIRAM',layout['FC_WORD_DIRTY_BASE'],100)==dirty,'Intersection changed persistent ownership'
    for patch in (bytes(100),bytes([255])*100,region):
        for row in range(25):
            c.write('SPIRAM',layout['FC_WORD_DIRTY_BASE'],dirty)
            c.write('SRAM',0x580,patch)
            expected=bytearray(dirty);filtered=bytearray(patch);combined=0
            for n in range(row*4,row*4+4):
                filtered[n]&=dirty[n];combined|=filtered[n]
                expected[n]&=~patch[n]
            actual,_=c.call('FullColorWordRestoreIntersectRelease',[(24,row,1)])
            assert bool(actual)==bool(combined),('Release decision',row)
            assert c.api.memory('SRAM',0x580,100)==filtered,('Release patch intersection',row)
            assert c.api.memory('SPIRAM',layout['FC_WORD_DIRTY_BASE'],100)==expected,('Release changed other ownership cells',row)
            count+=1
    c.call('FullColorWordFrameInit')
    return count


def check_restore_copies(c,layout):
    """Check entire SPI backing, including bytes outside each selected span."""
    base=layout['FC_WORD_VIEW_BASE'];size=layout['FC_WORD_VIEW_BYTES']
    saved=c.api.memory('SPIRAM',base,size)
    original=bytes([165])*size
    templates=bytes((n*37+11)&255 for n in range(96))
    count=0
    for row in (0,24):
        for start,width in ((0,4),(14,4),(28,4),(31,1)):
            for selected in (0,1,16,32,33,48,64):
                cut=(selected-1)&31
                # The caller splits runs at the camera cut before this ABI.
                if selected and start<cut<start+width:continue
                expected=bytearray(original)
                for y in range(8):
                    for tile in range(width):
                        physical=start+tile
                        columns=[physical+32 if physical<cut else physical] if selected else [physical]+([physical+32] if physical<31 else [])
                        for column in columns:
                            at=(row*8+y)*189+column*3
                            expected[at:at+3]=templates[tile*24+y*3:tile*24+y*3+3]
                c.write('SPIRAM',base,original)
                c.write('SRAM',0x500,templates)
                c.write('SRAM',0x574,bytes((0,24,48,72)))
                c.call('FullColorWordRestoreRows',[(24,start,1),(22,row,1),(20,width,1),(18,selected,1)])
                assert c.api.memory('SPIRAM',base,size)==expected,('Restore copy/span',row,start,width,selected)
                count+=1
    c.write('SPIRAM',base,saved)
    return count


def check_live_repair(c,layout,context,pages):
    """Repair exactly the live borrowed bands, leaving unused pages untouched."""
    saved=c.api.memory('SRAM',context,16)
    shadow=c.api.memory('SPIRAM',layout['FC_WORD_SCENE_BASE']+layout['FC_WORD_LUT_OFFSET'],3072)
    original={p:c.api.memory('SRAM',p*256,256) for p in pages}
    samples=[]
    cases=[(first,11,0,max(0,first-4)) for first in range(13)]
    cases += [(4,last,used,last-3) for used in (1,256) for last in range(4,12)]
    for first,last,used,count in cases:
        expected={p:bytearray(data) for p,data in original.items()}
        for logical,page in enumerate(pages):
            if page<6:continue
            pattern=bytes((page*17+n)&255 for n in range(64))
            c.write('SRAM',page*256+136,pattern)
            expected[page][136:200]=shadow[logical*256+136:logical*256+200] if logical<4+count else pattern
        c.write('SRAM',context+4,used.to_bytes(2,'little'))
        c.write('SRAM',context+10,bytes([first,last]))
        _,cycles=c.call('FullColorWordLutRepairLive',[(24,context,2)])
        for page in pages:
            assert c.api.memory('SRAM',page*256,256)==expected[page],('Live LUT repair bounds',first,last,used,page)
        samples.append(dict(first_page=first,last_page=last,used=used,repaired_bytes=count*64,cycles=cycles))
    c.write('SRAM',context,saved);c.call('FullColorWordLutLoad')
    return samples


def check_find_interrupts(c,dictionary,lookup=None,generation=16):
    # Choose a first-probe hit with distinct bytes, so losing a receive byte
    # cannot accidentally produce the same key/result. A supplied lookup
    # can instead require collision traversal after the interrupted receive.
    choices=[]
    for slot in range(2048):
        lo,hi,page,code=dictionary[slot*4:slot*4+4];key=lo|hi<<8
        if page!=255 and ((key*40503)&65535)>>5==slot and len({lo,hi,page,code})>=3:
            choices.append((key,slot,page,code))
    assert choices or lookup is not None
    key,slot,page,code=lookup if lookup is not None else choices[0];samples=[]
    boundaries=[(f'fc_word_find_clock{n}',n) for n in (1,2,3)]
    boundaries += [(name,name) for name in ('fc_word_find_restore_yh','fc_word_find_restore_yl',
        'fc_word_find_restore_hi','fc_word_find_restore_lo','fc_word_find_return_wait') if name in c.sym]
    for symbol,boundary in boundaries:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
        for name,value in {'sync_phase':1,'sync_pulse':250,'first_render_line':36,'render_lines_count':0,
            'SpeechEnabled':0,'link_rx_large':0,'link_rx_head':0,'link_tx_left':0}.items():c.put(name,value)
        for name in ('pre_vsync_user_callback','post_vsync_user_callback'):c.put(name,0,2)
        c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
        guard=c.sym['__bss_end']&65535
        c.write('SRAM',guard,b'\xa5'*(c.sp+1-guard))
        c.write('SRAM',c.sp+1,(c.sym['FullColorWordFind']//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
        for start in (2,10,28):
            c.api.commands([f'WRITE_REG R{n} {(n*73+len(samples)*19)&255}' for n in range(start,min(start+8,18) if start<28 else 30)])
        c.api.commands([f'WRITE_REG R24 {key&255}',f'WRITE_REG R25 {key>>8}',f'WRITE_REG R22 {generation}'])
        before=c.api.command('READ_REGS')
        c.api.command('STEP_INTO')
        c.api.command(f'RUN_TO {c.sym[symbol]//2}');c.api.wait()
        sreg=c.api.memory('IO',95,1)[0]
        for command in ('WRITE_MEM IO 128 0','WRITE_MEM IO 136 27 7','WRITE_MEM IO 132 26 7',
                        'WRITE_MEM IO 54 7','WRITE_MEM IO 111 2','WRITE_MEM IO 129 9',f'WRITE_MEM IO 95 {sreg|128}'):
            c.api.command(command)
        c.api.command('STEP_INTO')
        c.api.command(f'RUN_TO {c.sym["update_sound"]//2}');c.api.wait()
        assert not c.api.memory('IO',95,1)[0]&128,'Expected an actual interrupt handler'
        c.api.command('STEP_INTO')
        c.api.command(f'RUN_TO {c.gate//2}');c.api.wait()
        after=c.api.command('READ_REGS')
        assert after['regs'][22:26]==[slot&255,slot>>8,page,code],('Interrupted SPI lookup',boundary)
        assert after['sp']==c.sp+4 and after['regs'][1]==0
        assert all(before['regs'][n]==after['regs'][n] for n in (*range(2,18),28,29))
        assert not c.api.memory('IO',77,1)[0]&64,'SPI write collision'
        untouched=c.api.memory('SRAM',guard,c.sp+1-guard)
        untouched=next((n for n,value in enumerate(untouched) if value!=165),len(untouched))
        assert untouched>=24,('Interrupted lookup stack guard',boundary,untouched)
        c.minimum_guard=min(c.minimum_guard,untouched)
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0','WRITE_MEM IO 54 7'])
        samples.append(dict(boundary=boundary,cycles=after['cycle']-before['cycle'],actual_hsync_interrupt=True,stack_guard=untouched))
    return samples


def paint_overlay(expected,atlas,palette,cx,cy,x,y,frame):
    """Pixel oracle, independent of the word dictionary and SPI packets."""
    for sy in range(16):
        wy=(y+sy)&65535
        if wy>=480 or not 0<=((wy>>3)-(cy>>3))<25:continue
        for sx in range(16):
            wx=(x+sx)&511
            if (((wx>>3)-(cx>>3))&63)>=32:continue
            packed=atlas[frame*128+sy*8+sx//2];alpha=packed&15 if sx&1 else packed>>4
            if not alpha:continue
            px=wx&255;py=wy%200
            expected[py*504+px]=palette[alpha]
            if px<248:expected[py*504+px+256]=palette[alpha]
    return expected


def camera_window(image,x):
    """All cells the fine-scrolled raster can sample; excludes unused aliases."""
    start=((x>>3)&31)*8
    return b''.join(image[row*504+start:row*504+start+256] for row in range(200))


def check_monsters(c,scene,layout,x,y,context,atlas,palette,decoded_view,background,point,visible_only=False):
    from full_color_words import ACTOR_STARTS
    cx=x>>3;cy=y>>3
    bx,by=point or ((cx+4)&63,cy+4)
    at=layout['FC_WORD_INFO_OFFSET'];mask=int.from_bytes(scene[at+4:at+6],'little')
    rare=next((kind for kind in range(18,27) if not mask&(1<<(kind-18))),20)
    actors={2:(bx,by,18,0,10,1,0),3:((bx+1)&63,by,19,2,10,5,0),
            5:((cx+40)&63,cy+2,22,3,10,1,0),126:((cx+12)&63,cy+4,25,5,10,0,0),
            127:((cx+20)&63,cy+8,rare,7,10,5,0)}
    samples=[]
    for tick in range(2):
        c.call('FullColorWordFrameRestore',[(24,context,2)])
        assert decoded_view()==background,'Actor-plane previous-frame restore'
        c.call('FullColorWordComposeReset',[(24,context,2)])
        if tick:
            actors[2]=(bx,by,18,0,10,5,0)
            actors[3]=((bx+2)&63,by+1,19,2,10,1,0)
            del actors[127]
        kinds=bytearray(128);records=bytearray(1024)
        for slot,record in actors.items():
            kinds[slot]=record[2];struct.pack_into('<6BH',records,slot*8,*record)
        c.write('SPIRAM',15808,kinds);c.write('SPIRAM',96064,records)
        status,cycles=c.call('FullColorWordMonsters',[(24,context,2)])
        assert status==0,('Native actor-plane render',tick,status)
        expected=background.copy()
        for slot,(mx,my,kind,direction,hp,flags,due) in sorted(actors.items()):
            if not flags&1:continue
            frame=ACTOR_STARTS[kind]+((4-direction)&7)+(8 if flags&4 else 0)
            if slot==127:before_last=expected.copy()
            paint_overlay(expected,atlas,palette,x,y,mx*8,my*8,frame)
            if slot==127:assert expected!=before_last,'Last-slot test must contain visible pixels'
        actual=decoded_view()
        assert (camera_window(actual,x)==camera_window(expected,x) if visible_only else actual==expected),('Native actor-plane pixels',tick)
        samples.append(dict(tick=tick,cycles=cycles,last_slot_drawn=not tick,fallback_kind=rare))
    c.call('FullColorWordFrameRestore',[(24,context,2)])
    assert decoded_view()==background,'Removed monster footprint'
    c.call('FullColorWordComposeReset',[(24,context,2)])
    c.write('SPIRAM',15808,bytes(128))
    status,cycles=c.call('FullColorWordMonsters',[(24,context,2)])
    assert not status and decoded_view()==background,'Empty actor plane changed the picture'
    samples[-1]['empty_plane_cycles']=cycles
    # Paint the old, wider backing-buffer oracle without the optimized cull.
    # Compare every real240x184 raster at all64 fine-scroll positions, so
    # tightening the cull cannot hide pixels at any displayed edge.
    edges=[(-2,3),(-1,6),(0,9),(29,12),(30,15),(31,18),(32,3),
           (3,-2),(6,-1),(9,0),(12,22),(15,23),(18,24),(21,25)]
    kinds=bytearray(128);records=bytearray(1024);expected=background.copy()
    for slot,(dx,dy) in enumerate(edges):
        mx,my=(cx+dx)&63,cy+dy
        if not 0<=my<60:continue
        kind=18+(slot&1);kinds[slot]=kind
        struct.pack_into('<6BH',records,slot*8,mx,my,kind,2,10,1,0)
        paint_overlay(expected,atlas,palette,x,y,mx*8,my*8,ACTOR_STARTS[kind]+2)
    c.write('SPIRAM',15808,kinds);c.write('SPIRAM',96064,records)
    status,cycles=c.call('FullColorWordMonsters',[(24,context,2)])
    assert not status,('Edge actor render',status)
    actual=decoded_view()
    for fy in range(8):
        for fx in range(8):
            start=(cx&31)*8+fx
            for line in range(184):
                at=((cy*8+fy+line)%200)*504+start
                assert actual[at:at+240]==expected[at:at+240],('Visible actor edge pixels',fx,fy,line)
    samples[-1].update(edge_raster_views_checked=64,edge_render_cycles=cycles)
    c.call('FullColorWordFrameRestore',[(24,context,2)])
    assert decoded_view()==background,'Edge actor restoration'
    c.write('SPIRAM',15808,bytes(128))
    return samples


def check_encoder(c,scene,layout,pages):
    context=0x5f1;first=scene[layout['FC_WORD_INFO_OFFSET']]
    palette=scene[3840:3856];hash_at=layout['FC_WORD_HASH_OFFSET']
    original_hash=scene[hash_at:hash_at+8192]
    occupied={int.from_bytes(original_hash[at:at+2],'little') for at in range(0,8192,4) if original_hash[at+2]!=255}
    key=next(key for key in range(65536) if key not in occupied)
    shadow_at=layout['FC_WORD_SCENE_BASE']+layout['FC_WORD_LUT_OFFSET']
    cases=[]
    def colors(value):return bytes(palette[(value>>shift)&15] for shift in (12,8,4,0))
    def state(next_code,last=0,valid=0,page=first,used=0):
        c.write('SRAM',context,struct.pack('<HHHHHBBB',0,0,used,last,next_code,first,page,valid))
    def result():return c.api.command('READ_REGS')['regs'][22:26]
    c.write('SRAM',0x580,palette)
    c.write('SRAM',context+13,b'\x10\0\0')
    for next_code,overlap in [(n,0) for n in (133,134,135,136,196,197,198,199,200,252,253,256)]+[(100,n) for n in (1,2,3)]:
        last=0
        if overlap:
            def match(value):
                return next((n for n in (3,2,1) if value&((1<<(n*4))-1)==key>>(16-n*4)),0)
            last=next(value for value in range(65536) if match(value)==overlap)
            c.write('SRAM',pages[first]*256+next_code-4,colors(last))
        state(next_code,last,bool(overlap))
        before=c.api.memory('SPIRAM',shadow_at,3072)
        status,cycles=c.call('FullColorWordEncode',[(24,context,2),(22,key,2)])
        assert status==0,('Allocator status',next_code,overlap,status)
        logical=first+(next_code+4-overlap>256)
        code=0 if logical!=first else next_code-overlap
        assert result()==[code,pages[logical],0,0],('Allocator result',next_code,overlap,result())
        assert c.api.memory('SRAM',pages[logical]*256+code,4)==colors(key)
        expected=bytearray(before)
        for n,color in enumerate(colors(key)):
            if pages[logical]>=6 and 136<=code+n<200:expected[logical*256+code+n]=color
        assert c.api.memory('SPIRAM',shadow_at,3072)==expected,('Shadow bounds',next_code,overlap)
        assert c.api.memory('SRAM',context+8,2)==(code+4).to_bytes(2,'little')
        generation=c.api.memory('SRAM',context+13,1)[0]
        c.call('FullColorWordFind',[(24,key,2),(22,generation,1)])
        assert result()[2:]==[pages[logical],code],'Inserted word cannot be found'
        c.call('FullColorWordComposeReset',[(24,context,2)])
        assert c.api.memory('SRAM',context+4,2)==b'\0\0'
        cases.append(dict(next_code=next_code,overlap=overlap,page=pages[logical],code=code,cycles=cycles))
    for next_code,page,used,expected_status in ((0,12,0,1),(256,11,0,1),(0,first,512,2)):
        state(next_code,page=page,used=used)
        before=c.api.memory('SPIRAM',0,262144)
        status,_=c.call('FullColorWordEncode',[(24,context,2),(22,key,2)])
        assert status==expected_status,('Allocator capacity',next_code,page,used,status)
        assert c.api.memory('SPIRAM',0,262144)==before,'Failed allocation changed SPI state'
    # An odd stride must terminate after probing every slot in a full table.
    c.write('SPIRAM',layout['FC_WORD_SCENE_BASE']+hash_at,b'\1\0\1\0'*2048)
    _,full_cycles=c.call('FullColorWordFind',[(24,0,2)])
    assert result()==[255,255,255,0],('Full dictionary termination',result())
    c.write('SPIRAM',layout['FC_WORD_SCENE_BASE'],scene)
    c.call('FullColorWordLutLoad')
    interrupted=check_find_interrupts(c,original_hash)
    generations=check_generations(c,scene,layout,pages,occupied)
    return dict(passed=True,allocations=cases,capacity_rejections=3,full_hash_cycles=full_cycles,
                interrupted_reads=interrupted,generation_recycling=generations)


def check_generations(c,scene,layout,pages,occupied):
    """Expire dense stale tables before tag reuse; then allocate across wraps."""
    context=0x5f1;first=scene[layout['FC_WORD_INFO_OFFSET']]
    hash_at=layout['FC_WORD_HASH_OFFSET'];original=scene[hash_at:hash_at+8192]
    dense=bytearray(original);reset_cycles=[]
    for at in range(0,8192,4):
        if dense[at+2]==255:dense[at:at+4]=b'\x34\x12\x11\0'
    for cursor in (0,17,2000):
        c.write('SPIRAM',layout['FC_WORD_SCENE_BASE']+hash_at,dense)
        c.write('SRAM',context,struct.pack('<HHHHHBBBBH',0,0,0,0,0,first,first,0,16,cursor))
        for _ in range(15):
            _,cycles=c.call('FullColorWordComposeReset',[(24,context,2)])
            reset_cycles.append(cycles)
        table=c.api.memory('SPIRAM',layout['FC_WORD_SCENE_BASE']+hash_at,8192)
        for at in range(0,8192,4):
            if original[at+2]==255:assert table[at+2]==255,('stale tag survived wrap',cursor,at)
            else:assert table[at:at+4]==original[at:at+4],'Static word was reclaimed'
        assert c.api.memory('SRAM',context+13,1)==b'\x10'
    c.write('SPIRAM',layout['FC_WORD_SCENE_BASE'],scene)
    c.call('FullColorWordLutLoad');c.write('SRAM',0x580,scene[3840:3856])
    c.write('SRAM',context,struct.pack('<HHHHHBBBBH',0,0,0,0,0,first,first,0,0,0))
    keys=[value for value in range(65536) if value not in occupied][:68]
    for tick in range(48):
        c.call('FullColorWordComposeReset',[(24,context,2)])
        for key in keys[(tick%15)*4:(tick%15)*4+4]:
            for repeat in range(2):
                status,_=c.call('FullColorWordEncode',[(24,context,2),(22,key,2)])
                assert not status,('Generation allocation',tick,key,status)
                regs=c.api.command('READ_REGS')['regs'];code,page=regs[22:24]
                colors=bytes(scene[3840+((key>>shift)&15)] for shift in (12,8,4,0))
                assert c.api.memory('SRAM',page*256+code,4)==colors,('Stale code reused',tick,key)
        assert c.api.memory('SRAM',context+4,2)==b'\4\0','Duplicate word was allocated twice'
    c.write('SPIRAM',layout['FC_WORD_SCENE_BASE'],scene);c.call('FullColorWordLutLoad')
    return dict(dense_sweep_cursors=[0,17,2000],live_generations=48,allocations=192,
                duplicate_lookups=192,dense_reset_max_cycles=max(reset_cycles))
