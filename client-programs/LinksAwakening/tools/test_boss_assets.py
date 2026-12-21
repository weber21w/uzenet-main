"""Independent source OAM and linked LUT checks for the native boss arena."""
import json,os,re,unittest
from unittest.mock import patch
import test_scanout
from pathlib import Path
from compile_rooms import load
from room_pack import read_pack,render_pack
from room_assets import pixels
from export_ladx import dac
from test_scanout import symbols
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/boss'
PROGRAM=ROOT/'default'/os.environ.get('BOSS_BUILD','boss')
CAPACITY=int(re.search(r'#define CAPACITY (\d+)',(ROOT/'cache.h').read_text())[1])

class BossAssets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        original=test_scanout.artifact
        cls.redirect=patch('test_scanout.artifact',lambda profile,suffix:PROGRAM/('boss'+suffix) if profile=='boss' else original(profile,suffix))
        cls.redirect.start()
        global CAPACITY
        CAPACITY=symbols('boss')['scratch_capacity']
    @classmethod
    def tearDownClass(cls):
        cls.redirect.stop()

    def test_cached_segments_match_original_history_offsets_and_wrap(self):
        from check_spi_scanout import SPI
        sy=symbols('boss');flash=(PROGRAM/'boss.bin').read_bytes()
        source=(ROOT/'disassembly/src/code/entities/04_moldorm.asm').read_text()
        delays=[int(v,16) for v in re.findall(r'^\s*sub\s+\$(0C|18|24|2E)\b',source,re.M)]
        self.assertEqual(delays,[12,24,36,46])
        for index in range(128):
            cpu=SPI('boss');cpu.flash[:len(flash)]=flash
            values=[(i*511+0x2301)&65535 for i in range(128)]
            cpu.ram[0x14d00:0x14e00]=b''.join(v.to_bytes(2,'little') for v in values)
            cpu.mem[sy['boss_index']]=index
            saved={i:(i*7)&255 for i in (*range(2,18),28,29)}
            for i,v in saved.items():cpu.r[i]=v
            cpu.run(sy['BossParts'],-1)
            expected=b''.join(values[(index-delay)&127].to_bytes(2,'little') for delay in delays)
            self.assertEqual(cpu.mem[sy['boss_parts']:sy['boss_parts']+8],expected,index)
            self.assertEqual({i:cpu.r[i] for i in saved},saved)
            self.assertEqual(cpu.r[1],0);self.assertFalse(cpu.selected)

    def test_packed_spi_reader_actual_instruction_cycles_and_guards(self):
        from check_spi_scanout import SPI
        class Receiver(SPI):
            def io_read(self,port):
                # CUzeBox's receive latch needs the following clock after
                # serial completion. Keep this guard in every packed reader.
                assert self.cycles>self.ready,('Receive latch guard',self.cycles,self.ready)
                return super().io_read(port)
        flash=(PROGRAM/'boss.bin').read_bytes();s=symbols('boss')
        for routine,count in [('ReadPacked',64),('ReadPackedTile',16)]:
            for table in ('boss_expand','link_expand','blade_expand'):
                for bank,address in ((0,0x4f80),(1,0xa000),(0,0xfff0),(1,0xfff0)):
                    cpu=Receiver('boss');cpu.flash[:len(flash)]=flash;at=(bank<<16)|address
                    v=bytes((i*29+73)&255 for i in range(count))
                    for i,c in enumerate(v):cpu.ram[(at+i)%131072]=c
                    cpu.mem[0xfff:0x1081]=bytes([165])*130;cpu.r[24]=bank;cpu.setword(22,address);cpu.setword(20,0x1000);cpu.setword(18,s[table])
                    cpu.run(s[routine],-1)
                    expected=bytes(c for b in v for c in (flash[s[table]+2*b],flash[s[table]+2*b+1]))
                    self.assertEqual(cpu.mem[0x1000:0x1000+count*2],expected)
                    self.assertEqual(cpu.mem[0xfff],165);self.assertEqual(cpu.mem[0x1000+count*2],165)
                    self.assertEqual(cpu.r[1],0);self.assertFalse(cpu.selected)

    def test_partial_packed_rows_spi_latch_bounds_and_saved_registers(self):
        from check_spi_scanout import SPI
        class Receiver(SPI):
            def io_read(self,port):
                self.assert_latch_ready()
                return super().io_read(port)
            def assert_latch_ready(self):
                assert self.cycles>self.ready,('Receive latch guard',self.cycles,self.ready)
        sy=symbols('boss');flash=(PROGRAM/'boss.bin').read_bytes()
        for rows in range(1,17):
            count=rows*4
            for table in ('boss_expand','link_expand','blade_expand'):
                for bank,address in ((0,0x4f80),(1,0x1000),(1,0xfff0)):
                    cpu=Receiver('boss');cpu.flash[:len(flash)]=flash
                    data=bytes((i*29+73)&255 for i in range(count))
                    for i,c in enumerate(data):cpu.ram[((bank<<16)+address+i)%131072]=c
                    cpu.mem[0xfff:0x1081]=bytes([165])*130
                    for i in (*range(2,18),28,29):cpu.r[i]=(i*7)&255
                    cpu.r[16]=rows;cpu.r[24]=bank;cpu.setword(22,address)
                    cpu.setword(20,0x1000);cpu.setword(18,sy[table])
                    saved={i:cpu.r[i] for i in (*range(2,18),28,29)}
                    cpu.run(sy['ReadPackedRows'],-1)
                    expected=bytes(c for v in data for c in (flash[sy[table]+v*2],flash[sy[table]+v*2+1]))
                    self.assertEqual(cpu.mem[0x1000:0x1000+count*2],expected)
                    self.assertEqual(cpu.mem[0xfff],165)
                    self.assertEqual(cpu.mem[0x1000+count*2:0x1081],bytes([165])*(129-count*2))
                    self.assertEqual({i:cpu.r[i] for i in saved},saved)
                    self.assertEqual(cpu.r[1],0);self.assertFalse(cpu.selected)

    def test_blitter_all_valid_spans_rows_strides_and_registers(self):
        from test_scanout import AVR
        cpu=AVR('boss');sy=symbols('boss');cpu.flash[:]=bytes(65536)
        flash=(PROGRAM/'boss.bin').read_bytes();cpu.flash[:len(flash)]=flash
        source=bytes((0 if i%3==0 else (i*37+11)&255) for i in range(128))
        backdrop=bytes((i*13+71)&255 for i in range(32));cases=0
        for stride in (4,8):
            for start in range(stride*2):
                for dest in range(8):
                    for count in range(1,min(8-dest,stride*2-start)+1):
                        for rows in (1,3,8):
                            cpu.r=[0]*32;cpu.stack=[];cpu.calls=[];cpu.cycles=0;cpu.c=cpu.z=0
                            cpu.mem[0x1100:0x1180]=source;cpu.mem[0x11ff:0x1221]=bytes([165])+backdrop+bytes([165])
                            for i in (*range(2,18),28,29):cpu.r[i]=(i*7)&255
                            cpu.setword(24,0x1100);cpu.setword(22,0x1200)
                            cpu.r[20]=start;cpu.r[18]=dest;cpu.r[16]=count;cpu.r[14]=0;cpu.r[12]=rows;cpu.r[10]=stride
                            saved={i:cpu.r[i] for i in (*range(2,18),28,29)}
                            cpu.run(sy['BlitBossRows'],-1)
                            expected=bytearray(backdrop)
                            for y in range(rows):
                                for x in range(count):
                                    p=start+x;b=source[y*stride+p//2];c=(b>>(0 if p&1 else 4))&15
                                    if c:
                                        p=dest+x;at=y*4+p//2;shift=0 if p&1 else 4
                                        expected[at]=(expected[at]&~(15<<shift))|(c<<shift)
                            self.assertEqual(cpu.mem[0x1200:0x1220],expected,(stride,start,dest,count,rows))
                            self.assertEqual(cpu.mem[0x11ff],165);self.assertEqual(cpu.mem[0x1220],165)
                            self.assertEqual({i:cpu.r[i] for i in saved},saved)
                            self.assertEqual(cpu.r[1],0);cases+=1
        self.assertGreater(cases,2000)

    def test_assembly_directory_restore_arguments_and_finish_guards(self):
        from test_scanout import AVR
        sy=symbols('boss');cpu=AVR('boss');base=sy['vram']
        markers=bytes((253,254,255,0,51,128)[(i*17)%6] for i in range(320))
        cpu.mem[base-1:base+361]=bytes([165])+markers+bytes([71])*41
        # Stub only Cache: record its ABI arguments and return a resident slot.
        # Actual full-cache drains are exercised by the native pixel sweep.
        stub=[('out','0x00,r24'),('out','0x01,r25'),('ldi','r24,7'),('ldi','r30,255'),('ldi','r31,255'),('ret','')]
        for i,(op,arg) in enumerate(stub):cpu.code[sy['Cache']+i*2]=(2,op,arg,None)
        saved={i:(i*7)&255 for i in (*range(2,18),28,29)}
        for i,v in saved.items():cpu.r[i]=v
        cpu.mem[sy['arena_current']]=254
        cpu.run(sy['ArenaRestore'],-1)
        calls=[lo[2]|hi[2]<<8 for lo,hi in zip(cpu.outputs[::2],cpu.outputs[1::2])]
        self.assertEqual(calls,[i for i,v in enumerate(markers) if v==253])
        self.assertEqual(cpu.mem[base:base+320],bytes(135 if v==253 else v for v in markers))
        self.assertEqual({i:cpu.r[i] for i in saved},saved)
        self.assertEqual(cpu.mem[base-1],165);self.assertEqual(cpu.mem[base+320:base+361],bytes([71])*41)
        cpu=AVR('boss');values=bytes(254 if (i*13)%7<3 else 255 for i in range(320))
        cpu.mem[base-1:base+361]=bytes([165])+values+bytes([71])*41
        cpu.mem[sy['arena_current']]=254
        cpu.run(sy['ArenaFinish'],-1)
        self.assertEqual(cpu.mem[sy['arena_current']],253)
        self.assertEqual(cpu.mem[base:base+320],values)
        cpu.run(sy['ArenaFinish'],-1)
        self.assertEqual(cpu.mem[sy['arena_current']],254)
        self.assertEqual(cpu.mem[base:base+320],values)
        self.assertEqual(cpu.mem[base-1],165);self.assertEqual(cpu.mem[base+320:base+361],bytes([71])*41)
        self.assertEqual(cpu.r[1],0)

    def test_assembly_cache_hits_misses_spills_and_registers(self):
        from test_scanout import AVR
        cpu=AVR('boss');sy=symbols('boss');flash=(PROGRAM/'boss.bin').read_bytes();cpu.flash[:len(flash)]=flash
        def stub(name,ops):
            for i,(op,arg) in enumerate(ops):cpu.code[sy[name]+i*2]=(2,op,arg,None)
        for name,port in (('Fetch',0),('ArenaRead',3)):
            stub(name,[('out',f'{port},r24'),('out',f'{port+1},r22'),('out',f'{port+2},r23')]+[('ldi',f'r{i},255') for i in (*range(18,28),30,31)]+[('ret','')])
        stub('ArenaDrain',[('ldi',f"r30,{(sy['actors']+18)&255}"),('ldi',f"r31,{(sy['actors']+18)>>8}"),('ldi','r18,240')]+[('st','Z+,r18')]*18+[('sts',f"{sy['live_count']},r1"),('ret','')])
        saved={i:(i*7)&255 for i in (*range(2,18),28,29)}
        def reset():
            cpu.r=[0]*32;cpu.mem[:]=bytes(65536);cpu.stack=[];cpu.calls=[];cpu.cycles=0;cpu.c=cpu.z=0;cpu.outputs=[]
            cpu.mem[sy['arena_current']]=254
            for i,v in saved.items():cpu.r[i]=v
        for mapped in range(253):
            reset();cpu.mem[sy['vram']+279]=mapped;cpu.setword(24,279);cpu.run(sy['Cache'],-1)
            self.assertEqual(cpu.r[24],mapped&63);self.assertEqual(cpu.mem[sy['vram']+279],mapped&127)
            self.assertEqual({i:cpu.r[i] for i in saved},saved);self.assertEqual(cpu.r[1],0)
        for current in (253,254):
            for cell in (0,19,20,159,319,359):
                for mapped in (253,254,255):
                    for count in (0,17,CAPACITY-1,CAPACITY):
                        for restoring in (0,1):
                            reset();cpu.mem[sy['arena_current']]=current;cpu.mem[sy['vram']+cell]=mapped;cpu.mem[sy['live_count']]=count
                            cpu.mem[sy['arena_restoring']]=restoring;cpu.mem[sy['arena_used']]=9
                            bounds=bytes((240,21,55,9,85)[i%5] for i in range(18))
                            cpu.mem[sy['actors']+18:sy['actors']+36]=bounds
                            cpu.setword(24,cell);cpu.run(sy['Cache'],-1);slot=0 if count==CAPACITY else count
                            self.assertEqual(cpu.r[24],slot);self.assertEqual(cpu.mem[sy['live_count']],slot+1)
                            self.assertEqual(cpu.mem[sy['vram']+cell],slot|(64 if mapped==current else 0))
                            self.assertEqual(cpu.mem[sy['cells']+slot*2:sy['cells']+slot*2+2],cell.to_bytes(2,'little'))
                            self.assertEqual(cpu.mem[sy['arena_used']],9+(not restoring and mapped!=current))
                            expected=bytearray([240]*18 if count==CAPACITY else bounds);row=cell//20;pair=cell%20//2
                            expected[row]=(min(expected[row]>>4,pair)<<4)|max(expected[row]&15,pair+1)
                            self.assertEqual(cpu.mem[sy['actors']+18:sy['actors']+36],expected)
                            self.assertEqual([v for t,p,v in cpu.outputs],[slot,cell&255,cell>>8])
                            self.assertEqual([p for t,p,v in cpu.outputs],[3,4,5] if mapped==current else [0,1,2])
                            self.assertEqual({i:cpu.r[i] for i in saved},saved);self.assertEqual(cpu.r[1],0)
    
    def test_assembly_background_fetch_and_raw_hud_arguments(self):
        from check_spi_scanout import SPI
        from test_scanout import AVR
        sy=symbols('boss');flash=(PROGRAM/'boss.bin').read_bytes()
        for scene in ((0,1) if 'CelloUpdate' in sy else (0,)):
            for cell in (0,19,20,159,255,256,319):
                for slot in (0,CAPACITY-1):
                    cpu=SPI('boss');cpu.flash[:len(flash)]=flash
                    packed=bytes((i*29+cell)&255 for i in range(16));cpu.ram[cell*32:cell*32+16]=packed;cpu.mem[sy['boss_scene']]=scene
                    dest=sy['pixels']+slot*32;cpu.mem[dest-1:dest+33]=bytes([165])*34
                    saved={i:(i*7)&255 for i in (*range(2,18),28,29)}
                    for i,v in saved.items():cpu.r[i]=v
                    cpu.r[24]=slot;cpu.setword(22,cell);cpu.run(sy['Fetch'],-1)
                    table=sy['arena_bg_expand']+flash[sy['arena_bg_index']+scene*320+cell]*512
                    expected=bytes(c for b in packed for c in (flash[table+2*b],flash[table+2*b+1]))
                    self.assertEqual(cpu.mem[dest:dest+32],expected,(cell,slot))
                    self.assertEqual(cpu.mem[dest-1],165);self.assertEqual(cpu.mem[dest+32],165)
                    self.assertEqual({i:cpu.r[i] for i in saved},saved);self.assertEqual(cpu.r[1],0)
        for cell in (320,339,359):
            cpu=AVR('boss');stub=sy['SpiRamReadInto']
            ops=[('out',f'{i},r{r}') for i,r in enumerate((24,22,23,20,21,18,19))]+[('ret','')]
            for i,(op,arg) in enumerate(ops):cpu.code[stub+i*2]=(2,op,arg,None)
            cpu.r[24]=CAPACITY-1;cpu.setword(22,cell);cpu.run(sy['Fetch'],-1)
            addr=cell*32;dest=sy['pixels']+(CAPACITY-1)*32
            self.assertEqual([v for t,p,v in cpu.outputs],[0,addr&255,addr>>8,dest&255,dest>>8,32,0])
            self.assertEqual(cpu.r[1],0)

    def test_flush_rows_actual_spi_cycles_and_masked_slots(self):
        from check_spi_scanout import SPI
        class Writer(SPI):
            def io_write(self,port,value):
                if port!=0x2e or not self.selected:return
                assert self.cycles>=self.ready,('SPI write collision',self.cycles,self.ready)
                if self.phase==0:assert value==2
                elif self.phase<4:self.addr=(self.addr<<8)|value
                else:self.ram[self.addr%131072]=value;self.addr+=1
                self.phase+=1;self.ready=self.cycles+16
        sy=symbols('boss')
        for count in (1,2,3,10,20):
            cpu=Writer('boss');cpu.ram[:]=bytes([165])*131072
            slots=bytes(((i*17+count)%CAPACITY)|((i%3)*64) for i in range(count))
            data=bytes((i*29+i//32*13)&255 for i in range(CAPACITY*32))
            cpu.mem[sy['pixels']:sy['pixels']+len(data)]=data
            cpu.mem[0x1100:0x1100+count]=slots
            cpu.setword(24,0x234c);cpu.setword(22,0x1100);cpu.r[20]=count
            saved={i:(i*7)&255 for i in (*range(2,18),28,29)}
            for i,v in saved.items():cpu.r[i]=v
            cpu.run(sy['FlushRows'],-1)
            expected=bytearray([165])*131072
            for row in range(8):
                at=0x1234c+row*80
                expected[at:at+count*4]=b''.join(data[(slot&63)*32+row*4:(slot&63)*32+row*4+4] for slot in slots)
            self.assertEqual(cpu.ram,expected,count)
            self.assertEqual({i:cpu.r[i] for i in saved},saved)
            self.assertEqual(cpu.r[1],0);self.assertFalse(cpu.selected)

    def test_original_head_oam_all_eight_directions(self):
        rooms=json.loads((ROOT/'default/rooms/manifest.json').read_text())['rooms']
        r=next(r for r in rooms if r['name']=='1_06_00_0')
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        entry=next(s for s in world['slots'] if s['group']=='indoors_a' and s['index']==6)
        a=load((ROOT/'assets/linksawakening.gbc').read_bytes(),world['rooms'][entry['record']],1,6,0,0,equipped=False);g=a['g']
        atlas=(OUT/'BOSSREF.DAT').read_bytes()
        for pose in range(8):
            for addr,v in {0xdbaf:4,0xffee:88,0xffec:40,0xffed:0,0xfff5:0,0xfff9:0,0xc2d0:4,0xc3b0:pose,0xc3c0:0,0xc123:0,0xc124:0,0xc155:0}.items():g.mem[addr]=v
            g.setpair(0,0);g.r[0]=0
            try:g.call(0x5902,4)
            except Exception as e:raise AssertionError((pose,g.bank,hex(g.pc),hex(g.sp),str(e)))
            expected=[0]*1024
            for i in reversed(range(8)):
                sy,sx,tile,attr=g.mem[0xc030+i*4:0xc034+i*4]
                v=[*pixels(g.vram[0][tile*16:tile*16+16]),*pixels(g.vram[0][tile*16+16:tile*16+32])]
                for y in range(16):
                    for x in range(8):
                        c=v[(15-y if attr&64 else y)*8+(7-x if attr&32 else x)]
                        if c:expected[(sy-32+y)*32+sx-80+x]=(0,12,13,15)[c]
            for q in range(4):
                record=(pose*4+q)*150;at=int.from_bytes(atlas[record+148:record+150],'little')-0xa000
                actual=[c for b in atlas[at:at+128] for c in (b>>4,b&15)]
                self.assertEqual(actual,[expected[(q//2*16+y)*32+q%2*16+x] for y in range(16) for x in range(16)],(pose,q))

    def test_linked_packed_sprite_expansion_and_all_background_tiles(self):
        flash=(PROGRAM/'boss.bin').read_bytes();s=symbols('boss')
        def decode(data,at,table,count):
            result=bytearray()
            for b in data[at:at+count]:result.extend((flash[table+2*b],flash[table+2*b+1]))
            return bytes(result)
        for name,reference,base,indices in [('BOSS.DAT',OUT/'BOSSREF.DAT',0xa000,range(36)),('ARENART.DAT',ROOT/'default/combat/SPRITES.DAT',0x6c00,[*range(29),*range(69,95)]),('FALL.DAT',OUT/'FALLREF.DAT',0x1000,range(8))]:
            packed=(OUT/name).read_bytes();original=reference.read_bytes()
            for graphic in indices:
                table=s['boss_expand'] if name=='BOSS.DAT' or (name=='FALL.DAT' and graphic in (3,5)) else s['link_expand'] if graphic<29 or (graphic<93 and graphic&1) else s['blade_expand']
                for at in (graphic*150+20,int.from_bytes(original[graphic*150+148:graphic*150+150],'little')-base):self.assertEqual(decode(packed,at,table,64),original[at:at+128],(name,graphic,at))
        packed=(OUT/'ARENA.DAT').read_bytes();reference=(OUT/'ARENAREF.DAT').read_bytes()
        for cell in range(320):
            table=s['arena_bg_expand']+flash[s['arena_bg_index']+cell]*512
            self.assertEqual(decode(packed,cell*32,table,16),reference[cell*32:cell*32+32],cell)
        self.assertEqual(packed[10240:],reference[10240:])
        packed=(OUT/'CELLO.DAT').read_bytes();reference=(OUT/'CELLOREF.DAT').read_bytes()
        for cell in range(320):
            table=s['arena_bg_expand']+flash[s['arena_bg_index']+320+cell]*512
            self.assertEqual(decode(packed,cell*32,table,16),reference[cell*32:cell*32+32],cell)
        self.assertEqual(packed[10240:],reference[10240:])

    def test_cello_source_oam_cycle_and_both_dialogs(self):
        from room_assets import rgb555
        from pack_sprites import unpack
        from ladx_rooms import assembly_bytes
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        source=(ROOT/'disassembly/src/code/entities/bank3.asm').read_text()
        oam=assembly_bytes(source.split('SirensInstrument2SpriteVariants::')[1].split('SirensInstrumentEntityHandler::')[0])
        self.assertEqual(oam[:4],bytes([0x70,1,0x72,1]))
        parts=read_pack((ROOT/'default/rooms/packs/1_02_00_0.RPK').read_bytes())['parts']
        atlas=(OUT/'FALLREF.DAT').read_bytes()
        for graphic,tiles,palette in ((5,(0x70,0x72),(0,12,13,15)),(6,(0x6c,None),(0,5,6,7)),(7,(0x6c,0x6e),(0,5,6,7))):
            halves=[unpack(parts['sprites_4bpp'][tile*32:(tile+2)*32]) if tile else [0]*128 for tile in tiles]
            expected=[palette[halves[x//8][y*8+x%8]] for y in range(16) for x in range(16)]
            pointer=int.from_bytes(atlas[graphic*150+148:graphic*150+150],'little')-0x1000
            self.assertEqual(unpack(atlas[pointer:pointer+128]),expected,graphic)
        sy=symbols('boss');flash=(PROGRAM/'boss.bin').read_bytes()
        original=bytes(map(dac,rgb555(rom[0x36*0x4000+0x3096:0x36*0x4000+0x30d6])))
        self.assertEqual(flash[sy['cello_colors']:sy['cello_colors']+32],original)
        room=(OUT/'CELLOREF.DAT').read_bytes()
        mapping=assembly_bytes(re.sub(r'(?<![\w$])0(?!\w)','$00',(ROOT/'disassembly/src/data/codepoint_to_tile.asm').read_text()))
        for i,text in enumerate(("You've got the Full Moon Cello!",'...SWAMP... A path opens... in the blooms...')):
            at=16000+i*160;n=room[at]
            data=room[at+1:at+1+n*32];space=bytes([mapping[32]])
            words=[v for v in space.join(data[i:i+16] for i in range(0,len(data),16)).split(space) if v]
            self.assertEqual(words,[bytes(mapping[ord(c)] for c in word) for word in text.split()])

    def test_flash_sprite_headers_match_spi_atlases(self):
        flash=(PROGRAM/'boss.bin').read_bytes();s=symbols('boss');headers=[]
        normal=(ROOT/'default/combat/SPRITES.DAT').read_bytes();boss=(OUT/'BOSSREF.DAT').read_bytes()
        for data,indices in ((normal,[*range(29),*range(69,95)]),(boss,range(36)),((OUT/'FALLREF.DAT').read_bytes(),range(8))):
            for i in indices:headers.append(data[i*150:i*150+20]+data[i*150+148:i*150+150])
        self.assertEqual(len(headers),99)
        self.assertEqual(flash[s['arena_meta']:s['arena_meta']+99*22],b''.join(headers))

    def test_spi_bounds_and_resident_music(self):
        h=(OUT/'boss.h').read_text();n=int(re.search(r'BOSS_BYTES (\d+)',h)[1])
        self.assertLessEqual(0xa000+n,0xc000)
        self.assertLessEqual(0xc000+(OUT/'MOLDORM.GBR').stat().st_size,0xdb00)
        self.assertLessEqual(0xdb00+(OUT/'DEFEAT.GBR').stat().st_size,0xf000)
        self.assertLessEqual(0x1000+(OUT/'FALL.DAT').stat().st_size,0x1900)
        self.assertEqual((OUT/'MOLDORM.GBR').read_bytes(),(ROOT/'default/music/19.GBR').read_bytes())
        self.assertEqual((OUT/'DEFEAT.GBR').read_bytes(),(ROOT/'default/music/5E.GBR').read_bytes())
        self.assertLessEqual(0x7800+(OUT/'HEART.GBR').stat().st_size,0x8800)
        self.assertLessEqual(0x8800+(OUT/'AFTER.GBR').stat().st_size,0x9000)
        self.assertEqual((OUT/'HEART.GBR').read_bytes(),(ROOT/'default/music/25.GBR').read_bytes())
        self.assertEqual((OUT/'AFTER.GBR').read_bytes(),(ROOT/'default/music/18.GBR').read_bytes())
        for filename,track,base,end in (('OBTAIN.GBR','1B',0x9200,0xa000),('CELLO.GBR','20',0xa000,0xc000)):
            data=(OUT/filename).read_bytes()
            self.assertEqual(data,(ROOT/f'default/music/{track}.GBR').read_bytes())
            self.assertLessEqual(base+len(data),end)

    def test_respawn_health_matches_original_table_for_every_file_and_container(self):
        from test_scanout import AVR
        s=symbols('boss')
        if 'RespawnHealth' not in s:self.skipTest('Bundled fight only')
        cpu=AVR('boss');flash=(PROGRAM/'boss.bin').read_bytes();cpu.flash[:len(flash)]=flash
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        for slot in range(3):
            cpu.mem[s['selection']]=slot
            for hearts in range(3,15):
                cpu.mem[s['max_health']+slot]=hearts*2
                cpu.run(s['RespawnHealth'],-1)
                self.assertEqual(cpu.r[24],rom[0x5295+hearts]//4,(slot,hearts))

    def test_heart_bounce_matches_executed_original_gravity_and_fraction(self):
        if 'BossRewardUpdate' not in symbols('boss'):self.skipTest('Bundled fight only')
        from test_scanout import AVR
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        record=next(r['record'] for r in world['slots'] if r['group']=='indoors_a' and r['index']==6)
        g=load(rom,world['rooms'][record],1,6,0,0,equipped=False)['g']
        for at,value in ((0xc200,108),(0xc210,48),(0xc240,0),(0xc250,0),(0xc310,0),(0xc320,16),(0xc330,0),(0xffeb,0x36),(0xfff9,0)):
            g.write(at,value)
        cpu=AVR('boss');s=symbols('boss');flash=(PROGRAM/'boss.bin').read_bytes();cpu.flash[:len(flash)]=flash
        cpu.mem[s['boss_death']:s['boss_death']+2]=bytes([224,0])
        cpu.mem[s['boss_reward']]=1
        cpu.mem[s['actors']:s['actors']+12]=bytes([64,80,0,5,0,0,100,32,16,0,0,0])
        for frame in range(64):
            g.setpair(0,0);g.call(0x60b3,3)
            cpu.run(s['BossRewardUpdate'],-1)
            native=int.from_bytes(cpu.mem[s['boss_x']:s['boss_x']+2],'little')
            self.assertEqual(native,(g.read(0xc310)<<4)|(g.read(0xc330)>>4),frame)
            self.assertEqual(cpu.mem[s['actors']+8],g.read(0xc320),frame)

    def test_source_heart_container_flips_palette_and_holding_pose(self):
        from pack_sprites import unpack
        from room_assets import rgb555
        from link_sprites import state_pixels
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        record=next(r['record'] for r in world['slots'] if r['group']=='indoors_a' and r['index']==6)
        a=load(rom,world['rooms'][record],1,6,0,0,equipped=False)
        source=(ROOT/'disassembly/src/code/entities/bank3.asm').read_text()
        from ladx_rooms import assembly_bytes
        self.assertEqual(assembly_bytes(source.split('HeartContainerSpriteVariants::')[1].split('HeartContainerEntityHandler::')[0]),bytes([0xaa,0x14,0xaa,0x34]))
        art=(OUT/'FALLREF.DAT').read_bytes()
        colors=list(map(dac,rgb555(a['palettes'][64:128])))[16:20]
        for graphic in (3,4):
            pointer=int.from_bytes(art[graphic*150+148:graphic*150+150],'little')-0x1000
            actual=unpack(art[pointer:pointer+128])
            if graphic==3:
                half=[*pixels(a['g'].vram[0][0xaa0:0xab0]),*pixels(a['g'].vram[0][0xab0:0xac0])]
                expected=[half[y*8+(x if x<8 else 15-x)] for y in range(16) for x in range(16)]
                native=[None]*16;native[12]=colors[1];native[13]=colors[2];native[15]=colors[3]
                self.assertEqual([native[c] if c else None for c in actual],[colors[c] if c else None for c in expected])
            else:self.assertEqual(actual,[(0,5,6,7)[c] for c in state_pixels(rom,0x6c)])

    def test_original_fall_pixels_and_jump_fall_effect_requests(self):
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        art=(OUT/'FALLREF.DAT').read_bytes()
        for frame,state in enumerate((0x55,0x56,0x57)):
            expected=[0]*256
            for half in range(2):
                tile=rom[0x81319+state*2+half];flags=rom[0x81407+state*2+half]
                for y in range(16):
                    sy=15-y if flags&64 else y
                    lo,hi=rom[0xb1800+tile*16+sy*2:0xb1800+tile*16+sy*2+2]
                    for x in range(8):
                        bit=x if flags&32 else 7-x
                        expected[y*16+half*8+x]=(0,5,6,7)[((lo>>bit)&1)|(((hi>>bit)&1)<<1)]
            at=int.from_bytes(art[frame*150+148:frame*150+150],'little')-0x1000
            actual=[c for byte in art[at:at+128] for c in (byte>>4,byte&15)]
            self.assertEqual(actual,expected,state)
        effects=json.loads((OUT/'sfx.json').read_text())
        for name,request,frames in (('JUMP',0x0d,23),('FALL',0x08,15)):
            effect=next(e for e in effects if e['name']==name)
            self.assertEqual((effect['channel'],effect['request'],effect['frames']),(0,request,frames))

    def test_arena_background_matches_original_room_colors(self):
        p=read_pack((ROOT/'default/rooms/packs/1_06_00_0.RPK').read_bytes());ref=(OUT/'ARENAREF.DAT').read_bytes();pal=ref[11960:12088]
        actual=[]
        for y in range(128):
            for x in range(160):
                cell=y//8*20+x//8;v=ref[cell*32+y%8*4+x%8//2];c=(v>>(0 if x&1 else 4))&15
                actual.append(pal[ref[11520+cell]*16+c])
        self.assertEqual(actual,[dac(c) for c in render_pack(p).getdata()])

if __name__=='__main__':unittest.main(verbosity=2)
