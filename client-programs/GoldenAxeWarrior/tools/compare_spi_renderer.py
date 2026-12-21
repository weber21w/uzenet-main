"""Read-only renderer investigation; private AVR fixture, production ROM unchanged."""
import argparse,ast,json,os,re,socket,struct,subprocess,sys,time
from pathlib import Path
from build import ROOT,BUILD,tool
from bl5_fixture import prepare
from check_network import Api
OUT=BUILD/'renderer-review'
REF=ROOT.parent/'SpiRamTiles'


def array(name):
    text=(BUILD/'game_assets.h').read_text()
    return ast.literal_eval(re.search(name+r'\[\].*?=(\{.*?\});',text)[1].replace('{','[').replace('}',']'))


def native(frame_budget=False,cadence=False,text_checks=False):
    OUT.mkdir(exist_ok=True);prepare(OUT)
    raw=subprocess.check_output([tool('avr-nm'),'-n',str(BUILD/'GoldenAxeWarrior.elf')],text=True)
    symbols={n:int(a,16)-(0x800000 if int(a,16)>=0x800000 else 0) for a,t,n in re.findall(r'^([0-9a-f]+) (\w) ([\w.]+)$',raw,re.M)}
    def sym(n):return symbols[n] if n in symbols else next(v for k,v in symbols.items() if k.startswith(n+'.lto_priv.') or k.startswith(n+'.constprop.'))
    layout=json.loads((BUILD/'game_layout.json').read_text())
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (OUT/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nResidentBootloader=0\nSpiRamPagesMode=3\n')
    api=None;records=[]
    with (OUT/'emulator.log').open('w') as log:
        env=dict(os.environ,SDL_AUDIODRIVER='dummy',SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software')
        env['PATH']='C:/mingw32/bin;'+env.get('PATH','')
        proc=subprocess.Popen([str(BUILD/'network-test/emulator/cuzebox.exe'),'services.hex'],cwd=OUT,env=env,stdout=log,stderr=log,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
        try:
            for _ in range(150):
                try:api=Api(port);break
                except OSError:assert proc.poll() is None;time.sleep(.1)
            assert api
            def write(at,data,region='SRAM'):
                data=bytes(data)
                for off in range(0,len(data),128):api.command(f'WRITE_MEM {region} {at+off} '+' '.join(map(str,data[off:off+128])))
            def val(n):return api.memory(sym(n),1)[0]
            def until_pc(pc):
                api.command(f'RUN_TO {pc//2}')
                for _ in range(2000):
                    state=api.command('GET_STATE')
                    if state['paused']:
                        regs=api.command('READ_REGS')
                        # CUzeBox can expose an unmasked high PC after a
                        # backward RCALL although execution/breakpoints use
                        # the device address. ATmega644 has 32768 flash words.
                        if regs['pc']&0x7fff==pc//2:return regs
                    time.sleep(.001)
                raise AssertionError(('breakpoint',hex(pc),api.command('READ_REGS')))
            def measure(mask_interrupts=True):
                regs=api.command('READ_REGS');sp=regs['sp']
                ret=int.from_bytes(api.memory((sp+1)&4095,2),'big')*2
                assert ret<61440,(regs,ret)
                if mask_interrupts:
                    write(95,[regs['sreg']&127],'IO')
                    assert api.command('READ_REGS')['sreg']&128==0
                begin=api.command('READ_REGS')['cycle'];end=until_pc(ret)
                assert end['sp']==sp+2,(sp,end)
                cycles=(end['cycle']-begin)&0xffffffff
                if mask_interrupts:write(95,[end['sreg']|128],'IO')
                return cycles
            api.command('LOAD_ROM WAIT services.hex')
            write(131068,[71,70,16,239],'SPIRAM')
            write(0,[0,0],'EEPROM');api.frames(180)
            for _ in range(80):
                api.frames(60)
                if val('music_status')==0 and val('music_command')==0x81:break
            else:raise AssertionError('startup')
            for _ in range(2):
                api.command('SET_INPUT 0 256 1');api.frames(4);api.command('CLEAR_INPUT 0');api.frames(4)
            for _ in range(20):
                if val('asset_status')==0:break
                api.frames(5)
            game=bytearray(layout['size']);game[:4]=bytes([136,0,112,0])
            for k,v in [('room',3),('health',24),('mana',24),('room_changed',1),('peer_room',255)]:game[layout[k]]=v
            write(sym('game'),game);api.command('SET_INPUT 0 256 2');api.frames(30);api.command('CLEAR_INPUT 0');api.frames(5)
            assert val('asset_status')==0,('assets',val('asset_status'))
            if text_checks:
                reference=memoryview((BUILD/'ui_text_reference.bin').read_bytes())
                assert reference[:8]==b'GAWUI2\0\0'
                count=struct.unpack_from('<H',reference,8)[0];at=10+4096
                active=int.from_bytes(api.memory(sym('active_base'),2),'little')
                font=array('font_tiles');rows=[]
                for index in range(count):
                    identifier,length=struct.unpack_from('<HH',reference,at);at+=4
                    raw=bytes(reference[at:at+length]);at+=length
                    expected=bytearray([(font[0]-active+30)&255]*768);x=y=0
                    for c in raw:
                        if c==10:x=0;y+=1;continue
                        assert 32<=c<=95 and x<32 and y<24
                        expected[y*32+x]=(font[c-32]-active+30)&255;x+=1
                    until_pc(sym('text'))
                    for reg,value in ((24,0),(22,0),(20,identifier&255),(21,identifier>>8)):
                        api.command(f'WRITE_REG R{reg} {value}')
                    write(sym('vram'),bytes([(font[0]-active+30)&255])*768)
                    cycles=measure()
                    actual=b''.join(api.memory(sym('vram')+offset,256) for offset in (0,256,512))
                    assert actual==expected,('linked UI text',index,identifier)
                    rows.append(dict(index=index,spi=bool(identifier&32768),cycles=cycles))
                assert at==len(reference)
                return dict(scope='All packed messages executed through the linked AVR text function, real BL5-loaded SPI metadata and active tile window, compared with independent readable-text glyph positions. Interrupts disabled only within each measured call.',messages=count,spi_messages=sum(row['spi'] for row in rows),cases=rows)
            if cadence:
                results=[];spawns=array('world_spawns')
                hp={32:6,33:10,35:2,36:4,38:2,39:6,41:8,42:12,43:14,44:6,46:12,51:6,58:2}
                for room,stress,dialog in [(r,stress,0) for r,stress in [(20,False),(16,False),(26,False),(36,False),(38,False),(39,False),(40,False),(41,False),(1,True)]]+[(20,False,3),(1,True,23)]:
                    scene=bytearray(layout['size']);scene[:4]=bytes([129,0,89,0])
                    for k,v in [('room',room),('health',24),('mana',24),('invincible',255),('room_changed',1),('peer_room',room),('net_mode',1),('dialog',dialog)]:scene[layout[k]]=v
                    scene[layout['peer_room']+1:layout['peer_room']+5]=bytes([65,89,0,21])
                    for j,(x,y,kind) in enumerate(spawns[room] if not stress else [(40+j*24,32+j*16,32) for j in range(7)]):
                        if not kind:continue
                        off=layout['enemies']+j*10
                        scene[off:off+10]=bytes([x,0,y,0,kind,hp[kind],3,0,16,0])
                        scene[layout['enemy_state']+j]=1
                    for j,(x,y) in enumerate([(40,50),(200,50),(40,130),(200,130)]):
                        off=layout['projectiles']+j*layout['projectile_size']
                        scene[off:off+layout['projectile_size']]=bytes([x,0,y,0,3,128,0,0])
                    write(sym('game'),scene);api.frames(12);scene[layout['room_changed']]=0
                    api.command('SET_INPUT 0 128 10000')
                    starts=[]
                    for sample in range(17):
                        regs=until_pc(sym('game_render'));starts.append(regs['cycle'])
                        write(sym('game'),scene);measure(False)
                    api.command('CLEAR_INPUT 0')
                    intervals=[(b-a)&0xffffffff for a,b in zip(starts,starts[1:])]
                    results.append(dict(room=room,artificial_seven_axe_stress=stress,dialogue=dialog,render_intervals_cycles=intervals,maximum_fields=max(intervals)/476840))
                return dict(scope='Actual main-loop render-to-render cadence including moving enemies, four moving shots, repeated movement collision checks, peer attack rendering, music and video/audio IRQs. Fixtures reset at each render entry; no active UART connection. Eight original encounters, including metadata-heavy terrain and the southern road extensions, plus a synthetic seven-axe stress scene and two SPI dialogue overlays while battles continue. Dialogue blocks player movement. Includes idle time; not a pure function benchmark or universal FPS bound.',cycles_per_field=476840,scenes=results)
            if frame_budget:
                spawns=array('world_spawns');results=[]
                hp={32:6,33:10,35:2,36:4,38:2,39:6,41:8,42:12,43:14,44:6,46:12,51:6,58:2}
                scenes=[(r,False,0,0) for r in range(len(spawns))]+[(20,True,0,0)]
                scenes += [(20,True,timer,0) for timer in (16,12,8,4)]
                scenes += [(20,True,0,timer) for timer in (48,32,16)]
                for room,extra,death_timer,appear_timer in scenes:
                    scene=bytearray(layout['size']);scene[:4]=bytes([129,0,89,0])
                    for k,v in [('room',room),('health',24),('mana',24),('invincible',1),('room_changed',1),('peer_room',255),('net_mode',1)]:scene[layout[k]]=v
                    for j,(x,y,kind) in enumerate(spawns[room]):
                        if not kind:continue
                        if extra:x,y=[(41,41),(89,41),(137,41),(185,41),(233,41),(41,121),(233,121)][j]
                        off=layout['enemies']+j*10
                        scene[off:off+10]=bytes([x,0,y,0,kind,hp[kind],0,0,48 if kind==46 else 32 if kind==51 else 0,255])
                        scene[layout['enemy_state']+j]=2 if kind==46 else 4 if kind==51 else 0
                        if death_timer:
                            scene[off+5]=0;scene[off+8]=death_timer;scene[off+9]=8
                            scene[layout['enemy_state']+j]=8
                        if appear_timer:
                            scene[off+8]=appear_timer
                            scene[layout['enemy_state']+j]=10
                    if extra:
                        scene[layout['peer_room']]=room
                        # The peer pose fields are contiguous after peer_room.
                        scene[layout['peer_room']+1:layout['peer_room']+5]=bytes([65,89,0,21])
                        for j,(x,y) in enumerate([(40,50),(200,50),(40,130),(200,130)]):
                            off=layout['projectiles']+j*layout['projectile_size']
                            scene[off:off+layout['projectile_size']]=bytes([x,0,y,0,0,128,2,0])
                    write(sym('game'),scene);api.frames(12)
                    scene[layout['room_changed']]=0
                    samples=[]
                    for _ in range(3):
                        until_pc(sym('game_render'));write(sym('game'),scene)
                        begin_tick=val('sms_audio_ticks');cycles=measure(False)
                        assert val('render_lines_count')==184,('gameplay raster',val('render_lines_count'))
                        samples.append(dict(cycles=cycles,fields=cycles/476840,audio_ticks=(val('sms_audio_ticks')-begin_tick)&255,used_tiles=val('used')))
                    results.append(dict(room=room,extra_peer_and_four_shots=extra,defeat_timer=death_timer,appearance_timer=appear_timer,samples=samples))
                return dict(scope='Complete warm game_render() entry-to-return with normal video/audio interrupts enabled. Original encounter fixtures frozen and visible; extra scene has peer attack and four shots. Excludes simulation, UART foreground service and cold SD loads.',active_scanlines=184,playfield_scanlines=160,cycles_per_field=476840,ram_tile_capacity=30,scenes=results)
            poses=array('sprite_pose_offsets');data=array('sprite_pose_data');palette=array('sprite_palette')
            base=(int(re.search(r'MUSIC_BYTES (\d+)',(BUILD/'music_meta.h').read_text())[1])+31)&~31
            for pose,size in ((36,8),(0,16)):
              at=poses[pose];cells=[data[at+1+j*3:at+4+j*3] for j in range(data[at]&127)]
              for _,_,pattern in cells:write(base+((pattern&255)+(data[at]&128))*32,bytes([0x33])*32,'SPIRAM')
              for fx,fy in ((0,0),(1,0),(0,1),(1,1),(7,7)):
                until_pc(sym('sprite'))
                for reg,value in ((24,128+fx),(25,0),(22,(76 if size==8 else 80)+fy),(23,0),(20,pose),(18,0)):
                    api.command(f'WRITE_REG R{reg} {value}')
                write(sym('used'),[0]);write(sym('vram'),bytes([30])*768)
                cost=measure();used=val('used')
                expected=((size+fx+7)//8)*((size+fy+7)//8);assert used==expected,(size,fx,fy,used,expected)
                vr=api.memory(sym('vram'),256)+api.memory(sym('vram')+256,256)+api.memory(sym('vram')+512,256)
                ram=b''.join(api.memory(sym('ram_tiles')+a,min(256,1920-a)) for a in range(0,1920,256))
                for py in range(64+fy,64+fy+size):
                    for px in range(120+fx,120+fx+size):
                        slot=vr[(py//8)*32+px//8];assert slot<30
                        assert ram[slot*64+(py&7)*8+(px&7)]==palette[3]
                records.append(dict(size=size,fine_x=fx,fine_y=fy,cycles=cost,tiles=used,opaque_pixels=size*size))
            # Restore the real SPI artwork and check the full linked sprite path
            # with mixed transparent pixels, both tints, all poses and edges.
            bank=(BUILD/'GAWAST.DAT').read_bytes();off,n,_=struct.unpack_from('<HHH',bank,16)
            artwork=bank[off*512:off*512+n];write(base,artwork,'SPIRAM')
            active=int.from_bytes(api.memory(sym('active_base'),2),'little')
            background=bytes(array('world_tiles')[active]);pose_checks=0
            edges=[(-1,11),(0,0),(255,159),(256,160),(1,-1),(248,152),(128,159),(-12,80)]
            for pose in range(len(poses)):
              at=poses[pose];cells=[data[at+1+j*3:at+4+j*3] for j in range(data[at]&127)]
              for remote in (0,1):
                x,y=edges[pose%len(edges)] if remote else (120+pose%8,72+(pose//8)%8)
                expected={};admitted=set()
                for packed,dy,pattern in cells:
                    packed&=255;dx=packed&63;dx=dx-64 if dx&32 else dx
                    sx=x+dx;sy=y+dy
                    for ty in range(sy//8,(sy+7)//8+1):
                        for tx in range(sx//8,(sx+7)//8+1):
                            if 0<=tx<32 and 0<=ty<20:admitted.add(ty*32+tx)
                    for yy in range(8):
                        for xx in range(8):
                            px=sx+xx;py=sy+yy
                            if not(0<=px<256 and 0<=py<160):continue
                            col=7-xx if packed&64 else xx;row=7-yy if packed&128 else yy
                            byte=artwork[((pattern&255)+(data[at]&128))*32+row*4+col//2]
                            index=(byte>>(0 if col&1 else 4))&15
                            if index:expected[px,py]=(palette[index]&63)|128 if remote else palette[index]
                until_pc(sym('sprite'))
                for reg,value in ((24,x&255),(25,(x>>8)&255),(22,y&255),(23,(y>>8)&255),(20,pose),(18,remote)):
                    api.command(f'WRITE_REG R{reg} {value}')
                write(sym('used'),[0]);write(sym('vram'),bytes([30])*768)
                measure();used=val('used');assert used==len(admitted),(pose,remote,used,len(admitted))
                vr=b''.join(api.memory(sym('vram')+a,256) for a in (0,256,512))
                ram=b''.join(api.memory(sym('ram_tiles')+a,min(256,1920-a)) for a in range(0,1920,256))
                assert {pos for pos,tile in enumerate(vr) if tile<30}==admitted
                for pos in admitted:
                    for yy in range(8):
                        for xx in range(8):
                            px=(pos%32)*8+xx;py=(pos//32)*8+yy
                            assert ram[vr[pos]*64+yy*8+xx]==expected.get((px,py),background[yy*8+xx]),(pose,remote,px,py)
                pose_checks+=1
            # Isolate the actual 64-byte flash background copy on a natural call.
            until_pc(sym('sprite'));write(sym('used'),[0]);write(sym('vram'),bytes([30])*768)
            regs=until_pc(sym('game_sprite_copy_tile'))
            copy=measure()
            regs=until_pc(sym('SpiRamReadInto'));assert regs['regs'][18]|regs['regs'][19]<<8==32
            pattern_read=measure()
            return dict(scope='Actual linked production sprite() entry-to-return, interrupts disabled only during measurement; includes admission/background copy/SPI art/decode/composite, excludes outer render cleanup.',cases=records,flash_tile_copy_cycles=copy,pattern_read32_cycles=pattern_read,real_artwork_pose_checks=pose_checks)
        finally:
            if api:
                try:api.command('QUIT')
                except (OSError,AssertionError):pass
                api.close()
            try:proc.wait(timeout=5)
            except subprocess.TimeoutExpired:proc.kill();proc.wait()


def reference():
    sys.path.insert(0,str(REF/'tools'))
    from check_spi_scanout import SPI
    from test_scanout import symbols
    symbols=symbols('smb3');rom=(REF/'default/smb3/smb3.bin').read_bytes()
    codec=json.loads((REF/'default/scroll240sprites/codec.json').read_text())
    def cpu():
        c=SPI('smb3');c.flash[:len(rom)]=rom;return c
    c=cpu();address=0x1200;dst=symbols['s240_cache'];lut=symbols['s240_bg_pairs']
    raw=bytes(range(16));c.ram[address:address+16]=raw;c.setword(24,address);c.setword(22,dst);c.setword(20,lut)
    c.run(symbols['S240ReadExpand'],-1);bg=c.cycles+4
    # Validate all 64 packed destination pixels against the linked lookup.
    for y in range(8):
        want=bytes(rom[lut+((v>>shift)&15)] for v in raw[y*2:y*2+2] for shift in (4,0))
        assert c.mem[dst+y*256:dst+y*256+4]==want
    c=cpu();address=0x1200;raw=bytes([0x33])*128;c.ram[address:address+128]=raw
    c.r[24]=0;c.setword(22,address);c.setword(20,0x2100);c.setword(18,128)
    c.run(symbols['SpiRamReadInto'],-1);assert c.mem[0x2100:0x2180]==raw
    read128=c.cycles+4
    c=cpu();source=bytes([0x33])*128;c.mem[0x2100:0x2180]=source;c.setword(24,0x2100)
    c.run(symbols['S240Align'],-1)
    assert c.mem[0x2100:0x2190]==bytes([3]+[0x33]*7+[0x30])*16
    align16=c.cycles+4
    rows=[]
    for size in (8,16):
      for fx,fy in ((0,0),(1,0),(0,1),(1,1),(7,7)):
        c=cpu();width=(size+fx%2+1)//2;stride=width
        first=(fx//2)%4;slots=list(range(9));c.mem[0x2000:0x2009]=bytes(slots)
        source=bytearray([0x33])*(stride*size)
        if fx&1:
            for y in range(size):source[y*stride]&=15;source[y*stride+stride-1]&=240
        c.mem[0x2100:0x2100+len(source)]=source
        c.setword(24,0x2000);c.setword(22,0x2100);c.r[20]=fy;c.r[18]=size;c.r[16]=first;c.r[14]=width;c.r[12]=stride
        c.run(symbols['S240BlitSprite'],-1)
        for y in range(size):
            for col in range(width):
                slot=slots[((y+fy)//8)*3+(first+col)//4]
                dest=symbols['s240_cache']+((y+fy)&7)*256+slot*4+(first+col)%4
                want=source[y*stride+col];assert codec['s240_pair_decode'][c.mem[dest]]==want
        rows.append(dict(size=size,fine_x=fx,fine_y=fy,cycles=c.cycles+4))
    return dict(scope='Fresh execution of current SMB3 linked assembly in its SPI instruction model; no interrupts or C caller overhead. Row compositor excludes art fetch/coverage/admission/background restore.',background_read_expand_cycles=bg,precolored_art_read128_cycles=read128,odd_x_align16_cycles=align16,row_compositor=rows)


if __name__=='__main__':
    from collections import Counter
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--native-only',action='store_true',help='Measure GAW without depending on the changing linked SMB3 reference build')
    parser.add_argument('--frame-budget',action='store_true',help='Audit full warm renderer timing with video/audio IRQs enabled')
    parser.add_argument('--cadence',action='store_true',help='Measure active battle main-loop cadence including SPI collision queries')
    parser.add_argument('--text-only',action='store_true',help='Compare every linked AVR flash/SPI UI message with its readable source')
    args=parser.parse_args()
    if args.text_only:
        result=native(text_checks=True)
        (OUT/'text.json').write_text(json.dumps(result,indent=2)+'\n')
        print(json.dumps(result,indent=2));sys.exit(0)
    if args.cadence:
        result=native(cadence=True)
        (OUT/'battle-cadence.json').write_text(json.dumps(result,indent=2)+'\n')
        print(json.dumps(result,indent=2));sys.exit(0)
    if args.frame_budget:
        result=native(True)
        (OUT/'frame-budget.json').write_text(json.dumps(result,indent=2)+'\n')
        samples=[s for scene in result['scenes'] for s in scene['samples']]
        print(json.dumps(dict(scenes=len(result['scenes']),maximum_cycles=max(s['cycles'] for s in samples),maximum_fields=max(s['fields'] for s in samples),maximum_used_tiles=max(s['used_tiles'] for s in samples),report=str(OUT/'frame-budget.json')),indent=2))
        sys.exit(0)
    result={'native':native()}
    # Preserve the complete native measurement even if an independently
    # rebuilt reference no longer exposes the reviewed function ABI/symbols.
    (OUT/'native.json').write_text(json.dumps(result['native'],indent=2)+'\n')
    if not args.native_only:result['smb3']=reference()
    catalog=json.loads((BUILD/'music_catalog.json').read_text())
    static_sram=json.loads((BUILD/'symbols.json').read_text())['__bss_end']-256
    result['constraints']={'reference_constraints_scope':'SMB3 layout values from the original renderer review; not remeasured against independently changing reference builds',
        'background_colors_per_8x8_tile':dict(sorted(Counter(len(set(t)) for t in array('world_tiles')).items())),
        'current_background_flash_bytes':len(array('world_tiles'))*64,
        'current_music_spi_bytes':catalog['bytes'],'largest_music_track_bytes':max(t.get('resident_bytes',t['bytes']) for t in catalog['tracks']),
        'smb3_core_renderer_sram_bytes':3328,'gaw_renderer_vram_tiles_dirty_bytes':2748,
        'current_gaw_static_sram_bytes':static_sram,'unchanged_gaw_plus_reference_workspace_lower_bound':static_sram-2748+3328,
        'smb3_background_bits_per_pixel':2,'smb3_ram_tile_bits_per_pixel':4,
        'smb3_view':[240,192],'gaw_view':[256,184],
        'raw_4bpp_256px_spi_transfer_cycles_per_line':2048,'scanline_cycles':1820}

    (OUT/'report.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
