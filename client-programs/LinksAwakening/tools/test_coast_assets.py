"""Independent ROM-loader checks for Link's new poses and outdoor room pixels."""
import json,re,unittest
from pathlib import Path
from room_assets import AssetGB,pixels
from room_pack import read_pack,render_pack
from export_ladx import dac
from compile_rooms import load
from ladx_rooms import assembly_bytes,section
from room_assets import rgb555

ROOT=Path(__file__).resolve().parents[1]
def witch_picture(pack,pose):
    """Execute the original rectangle renderer; composite hardware OAM order."""
    world=json.loads((ROOT/'default/world/manifest.json').read_text())
    r=next(s['record'] for s in world['slots'] if s['group']=='indoors_b' and s['index']==0xa2)
    a=load((ROOT/'assets/linksawakening.gbc').read_bytes(),world['rooms'][r],2,0xa2,0x0e,0,equipped=False);g=a['g']
    for addr,value in {0xffec:64,0xffee:72,0xfff1:pose,0xfff5:0,0xffed:0,0xfff9:0,0xc3c0:0,0xc123:0,0xc124:0,0xc155:0}.items():g.mem[addr]=value
    g.setpair(0,0);g.r[0]=0;g.call(0x47c0,5)
    result=[dac(c) for c in render_pack(pack).getdata()];pal=list(map(dac,rgb555(a['palettes'][64:128])))
    oam=[g.mem[0xc030+i*4:0xc034+i*4] for i in range(4)]
    for sy,sx,tile,flags in reversed(oam):
        v=[*pixels(g.vram[0][tile*16:tile*16+16]),*pixels(g.vram[0][tile*16+16:tile*16+32])]
        for y in range(16):
            for x in range(8):
                c=v[(15-y if flags&64 else y)*8+(7-x if flags&32 else x)]
                if c:result[(sy-16+y)*160+sx-8+x]=pal[(flags&7)*4+c]
    return result

class CoastAssets(unittest.TestCase):
    def test_cukeman_original_oam_poses_text_and_spi_bounds(self):
        from pack_sprites import unpack
        root=ROOT/'default/combat';raw=(root/'CUKEMAN.DAT').read_bytes()
        self.assertLessEqual(len(raw),0xa00);self.assertLessEqual(0xf4e0+(root/'SFX.DAT').stat().st_size,0x10000)
        self.assertLessEqual(len(raw),0x1000)
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==0xbb)
        a=load((ROOT/'assets/linksawakening.gbc').read_bytes(),world['rooms'][record],0,0xbb,0,0,equipped=False);g=a['g']
        for pose in range(3):
            for addr,value in {0xdbaf:0x18,0xffec:80,0xffee:88,0xfff1:pose+6,0xfff5:0,0xffed:0,0xfff9:0,0xc3c0:0,0xc123:0,0xc124:0,0xc155:0}.items():g.mem[addr]=value
            g.setpair(0,0);g.setpair(1,0x7729);g.r[0]=0;g.call(0x3bc0,0x18)
            expected=[0]*256
            for i in reversed(range(2)):
                sy,sx,tile,flags=g.mem[0xc030+i*4:0xc034+i*4]
                v=[*pixels(g.vram[0][tile*16:tile*16+16]),*pixels(g.vram[0][tile*16+16:tile*16+32])]
                for y in range(16):
                    for x in range(8):
                        c=v[(15-y if flags&64 else y)*8+(7-x if flags&32 else x)]
                        if c:expected[(sy-80+y)*16+sx-88+x]=(0,5,6,7)[c]
            at=int.from_bytes(raw[pose*150+148:pose*150+150],'little')-0
            self.assertEqual(unpack(raw[at:at+128]),expected,pose)
        source=(ROOT/'disassembly/src/text/dialog_dx.asm').read_text();mapping=[]
        for line in (ROOT/'disassembly/src/data/codepoint_to_tile.asm').read_text().splitlines():
            if re.match(r'\s*db ',line):mapping.extend(int(v.strip().replace('$','0x'),0) for v in line.split(';')[0].split('db',1)[1].split(','))
        import textwrap
        for i,label in enumerate(('27C','27D','27E','27F')):
            text=re.search(r'dialog_text "([^"]*)"',source.split('Dialog'+label+'::')[1])[1]
            lines=textwrap.wrap(text,16);page=''.join(lines[j].ljust(16)+(lines[j+1] if j+1<len(lines) else '').ljust(16) for j in range(0,len(lines),2))
            at=0x480+i*128;self.assertEqual(raw[at],len(page)//32);self.assertEqual(raw[at+1:at+1+len(page)],bytes(mapping[ord(c)] for c in page))

    def test_octorok_rock_original_oam_and_palette(self):
        from pack_sprites import unpack
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==0x2f)
        g=load((ROOT/'assets/linksawakening.gbc').read_bytes(),world['rooms'][record],0,0x2f,0,0,equipped=False)['g']
        for addr,value in {0xdbaf:3,0xffec:80,0xffee:88,0xfff1:0,0xfff5:0,0xffed:0,0xfff9:0,0xc3c0:0,0xc123:0,0xc124:0,0xc155:0}.items():g.mem[addr]=value
        g.setpair(0,0);g.setpair(1,0x6a1e);g.r[0]=0;g.call(0x3bc0,3)
        expected=[0]*256
        for i in reversed(range(2)):
            sy,sx,tile,flags=g.mem[0xc030+i*4:0xc034+i*4]
            v=[*pixels(g.vram[0][tile*16:tile*16+16]),*pixels(g.vram[0][tile*16+16:tile*16+32])]
            for y in range(16):
                for x in range(8):
                    c=v[(15-y if flags&64 else y)*8+(7-x if flags&32 else x)]
                    if c:expected[(sy-80+y)*16+sx-88+x]=(0,5,4,7)[c]
        raw=(ROOT/'default/combat/CUKEMAN.DAT').read_bytes();at=int.from_bytes(raw[3*150+148:3*150+150],'little')-0
        self.assertEqual(unpack(raw[at:at+128]),expected)
        # The rock's palette-1 red has its own ink, preserving Link's green.
        common=(ROOT/'default/rooms/packs/0_2F_00_0.RPK').read_bytes()
        p=read_pack(common)['parts']['palettes_dac']
        for room in (0x2f,0xc1,0xc2,0xc3,0xd0,0xd1,0xe0,0xe2,0xf0,0xf1):
            raw=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes()
            for bg in range(8):self.assertEqual(bytes(raw[11960+bg*16+i] for i in (5,4,7)),p[37:40])

    def test_resident_powder_damage_responses_and_spi_dungeon_names(self):
        # Check every source entity's damage-9 result against the resident
        # mask, and independently pin the enabled enemies' known outcomes.
        groups=assembly_bytes((ROOT/'disassembly/src/data/entities/health_groups.asm').read_text())
        body=(ROOT/'disassembly/src/code/entities/bank3.asm').read_text()
        responses=assembly_bytes(body.split('Data_003_43EC::')[1].split('Data_003_473C::')[0])
        effects=assembly_bytes(body.split('Data_003_473C::')[1].split('include "data/entities/health.asm"')[0])
        header=(ROOT/'default/combat/parts.h').read_text()
        base=int(re.search(r'POWDER_ENEMIES 0x([0-9a-f]+)',header)[1],16)
        raw=(ROOT/'default/combat/POWDER.DAT').read_bytes();mask=raw[base-0x1900:base-0x1900+32]
        self.assertEqual(len(mask),32);self.assertLessEqual(0x1900+len(raw),0x2000)
        for entity,group in enumerate(groups):self.assertEqual(bool(mask[entity//8]&(1<<(entity&7))),effects[72+responses[group*16+9]]==254,entity)
        for entity in (9,11,13,14,25,27,28,155,198,204):self.assertTrue(mask[entity//8]&(1<<(entity&7)),entity)
        for entity in (18,122,124,126,185):self.assertFalse(mask[entity//8]&(1<<(entity&7)),entity)
        names=['TAIL CAVE','BOTTLE GROTTO','KEY CAVERN','ANGLERS TUNNEL','CATFISHS MAW','FACE SHRINE','EAGLES TOWER','TURTLE ROCK','WIND FISH EGG','COLOR DUNGEON']
        font=(ROOT/'default/combat/TEXTFONT.DAT').read_bytes()
        self.assertEqual(font[5792:],b''.join(n.ljust(20).encode() for n in names))
        self.assertLessEqual(0x6000+len(font),0x77e0)
    def test_powder_original_oam_all_six_poses_and_burnable_bush_masks(self):
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        r=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==0xa2)
        a=load((ROOT/'assets/linksawakening.gbc').read_bytes(),world['rooms'][r],0,0xa2,0,0,equipped=False);g=a['g']
        atlas=(ROOT/'default/combat/POWDER.DAT').read_bytes();native=(ROOT/'default/combat/RA2.DAT').read_bytes()[11960:12088]
        pal=list(map(dac,rgb555(a['palettes'][64:128])))
        for pose in range(6):
            for addr,value in {0xffec:48,0xffee:40,0xffed:0,0xfff5:0,0xfff9:0,0xc2e0:pose*4+1,0xc3c0:0,0xc123:0,0xc124:0,0xc155:0}.items():g.mem[addr]=value
            g.setpair(0,0);g.r[0]=0;g.call(0x7b02,0x18)
            expected=[None]*256
            for i in reversed(range(3)):
                sy,sx,tile,flags=g.mem[0xc030+i*4:0xc034+i*4]
                self.assertEqual(tile,0x24)
                v=[*pixels(g.vram[0][tile*16:tile*16+16]),*pixels(g.vram[0][tile*16+16:tile*16+32])]
                for y in range(16):
                    for x in range(8):
                        if c:=v[y*8+x]:expected[(sy-48+y)*16+sx-40+x]=pal[(flags&7)*4+c]
            at=int.from_bytes(atlas[pose*150+148:pose*150+150],'little')-0x1900
            for bg in range(8):self.assertEqual([native[bg*16+c] if c else None for b in atlas[at:at+128] for c in (b>>4,b&15)],expected,(pose,bg))
        for room in range(256):
            p=read_pack((ROOT/f'default/rooms/packs/0_{room:02X}_00_0.RPK').read_bytes())['parts']
            mask=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes()[16912:16922]
            for i,obj in enumerate(p['physical']):self.assertEqual(bool(mask[i//8]&(1<<(i&7))),obj==0x5c,(room,i))
    def test_witch_all_source_oam_poses_and_dialogue_memory_hole(self):
        p=read_pack((ROOT/'default/rooms/packs/2_A2_0E_0.RPK').read_bytes())
        raw=(ROOT/'default/combat/I08.DAT').read_bytes();pal=raw[11960:12088]
        for pose in range(4):
            expected=witch_picture(p,pose)
            for q in range(8):
                at=12408+pose*264+q*33;attr=raw[at];v=[pal[attr*16+c] for b in raw[at+1:at+33] for c in (b>>4,b&15)]
                want=[expected[(48+q//2*8+y)*160+64+q%2*8+x] for y in range(8) for x in range(8)]
                self.assertEqual(v,want,(pose,q))
        dialogue=(ROOT/'default/combat/DIALOG.DAT').read_bytes()
        header=(ROOT/'default/combat/opening.h').read_text();offsets=list(map(int,re.search(r'dialogue_offsets\[\].*?\{([^}]+)',header)[1].split(',')))
        boot=int(re.search(r'#define DIALOG_BOOT_BYTES (\d+)U',header)[1])
        for at in offsets:
            end=at+1+dialogue[at]*32
            if at>=boot:self.assertLessEqual(end-boot,0x800)
            else:self.assertTrue(end<=0x1000 or 0x1200<=at<end<=0x1400,(at,end))
        self.assertEqual(dialogue[0x1000:0x1200],bytes(512))
    def test_toadstool_original_oam_pixels_palette_and_dialogue(self):
        from pack_sprites import BASE,unpack
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes();world=json.loads((ROOT/'default/world/manifest.json').read_text())
        record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==0x50)
        a=load(rom,world['rooms'][record],0,0x50,0,0,equipped=False);g=a['g']
        for addr,value in {0xffec:48,0xffee:40,0xfff1:0,0xfff5:0,0xffed:0,0xfff9:0,0xc3c0:0,0xc123:0,0xc124:0,0xc155:0}.items():g.mem[addr]=value
        g.setpair(1,0x5d47);g.r[0]=0;g.call(0x3bc0,3)
        oam=[g.mem[0xc030+i*4:0xc034+i*4] for i in range(2)]
        self.assertEqual([(v[2],v[3]&0x27) for v in oam],[(0x5e,2),(0x5e,0x22)])
        v=[*pixels(g.vram[0][0x5e0:0x5f0]),*pixels(g.vram[0][0x5f0:0x600])]
        pal=list(map(dac,rgb555(a['palettes'][64:128])))
        expected=[pal[8+c] if c else None for y in range(16) for x in range(16) for c in [v[y*8+(x if x<8 else 15-x)]]]
        atlas=(ROOT/'default/combat/SPRITES.DAT').read_bytes();at=int.from_bytes(atlas[145*150+148:146*150],'little')-BASE
        native=(ROOT/'default/combat/R50.DAT').read_bytes()[11960:12088]
        for bg in range(8):self.assertEqual([native[bg*16+c] if c else None for c in unpack(atlas[at:at+128])],expected)
        dialogue=json.loads((ROOT/'default/combat/dialogue.json').read_text())
        self.assertEqual(dialogue[21]['id'],'00F')
    def test_bush_shells_source_reveal_rules_and_original_pixels(self):
        from pack_sprites import BASE,unpack
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes();world=json.loads((ROOT/'default/world/manifest.json').read_text())
        atlas=(ROOT/'default/combat/SPRITES.DAT').read_bytes();r=atlas[50*150:51*150];at=int.from_bytes(r[148:150],'little')-BASE
        for room in (0xa3,0xa6,0x8b,0xe9,0xf8,0x74):
            record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==room)
            a=load(rom,world['rooms'][record],0,room,0,0,equipped=False);g=a['g']
            p=read_pack((ROOT/f'default/rooms/packs/0_{room:02X}_00_0.RPK').read_bytes())['parts']
            y,x,t=next(tuple(p['entities'][i:i+3]) for i in range(0,len(p['entities']),3) if p['entities'][i+2]==61)
            self.assertEqual(p['physical'][y*10+x],0x5c)
            for ground in (0x5c,4,0xcc):
                for addr,value in {0xc2d0:2,0xc200:x*16+8,0xc210:y*16+16,0xfff6:room,0xffeb:61,0xc124:0,0xdba5:0,0xd711+y*16+x:ground}.items():g.mem[addr]=value
                g.setpair(0,0);g.bank=3;g.pc=0x61de
                for _ in range(10000):
                    if g.pc in (0x626b,0x629c):break
                    g.step()
                else:self.fail('Source reveal routine did not reach a decision')
                self.assertEqual(g.pc==0x626b,ground==0xcc or (ground==4 and room!=0x74),(room,ground))
            if room==0x74:continue # Dig-only source exception stays disabled.
            v=[*pixels(g.vram[0][0x9e0:0x9f0]),*pixels(g.vram[0][0x9f0:0xa00])]
            pal=list(map(dac,rgb555(a['palettes'][64:128])))
            expected=[pal[16+v[y*8+x-4]] if 4<=x<12 and v[y*8+x-4] else None for y in range(16) for x in range(16)]
            native=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes()[11960:12088]
            for bg in range(8):self.assertEqual([native[bg*16+c] if c else None for c in unpack(atlas[at:at+128])],expected,(room,bg))
    def test_fish_against_executed_original_oam_and_loaded_palettes(self):
        from pack_sprites import BASE,unpack
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes();world=json.loads((ROOT/'default/world/manifest.json').read_text())
        atlas=(ROOT/'default/combat/SPRITES.DAT').read_bytes()
        canonical=None
        for room in (0x34,0x23,0x33,0x22,0x32):
            record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==room)
            a=load(rom,world['rooms'][record],0,room,0,0,equipped=False);g=a['g']
            # Empty initial sheets inherit these same source patterns on entry.
            if room==0x34:canonical=bytes(g.vram[0][0x540:0x600])
            if room in (0x22,0x32):g.vram[0][0x540:0x600]=canonical
            pal=list(map(dac,rgb555(a['palettes'][64:128])))
            native=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes()[11960:12088]
            for pose,variant in enumerate((1,0,3,4,1,2)):
                single=pose<2
                for addr,value in {0xffec:48,0xffee:40,0xfff1:variant,0xfff5:0,0xffed:0,0xfff9:0,0xc3c0:0,0xc123:0,0xc124:0,0xc155:0}.items():g.mem[addr]=value
                g.setpair(1,0x44b3 if single else 0x449f);g.r[0]=0;g.call(0x3c77 if single else 0x3bc0,0x15)
                oam=[g.mem[0xc030+i*4:0xc034+i*4] for i in range(1 if single else 2)]
                expected=[]
                for y in range(16):
                    for x in range(16):
                        c=flags=0
                        for oy,ox,tile,flags in oam:
                            sx=32+x-(ox-8);sy=32+y-(oy-16)
                            if 0<=sx<8 and 0<=sy<16:
                                v=[*pixels(g.vram[0][tile*16:tile*16+16]),*pixels(g.vram[0][tile*16+16:tile*16+32])]
                                c=v[(15-sy if flags&64 else sy)*8+(7-sx if flags&32 else sx)]
                                if c:break
                        expected.append(pal[(flags&7)*4+c] if c else None)
                r=atlas[(139+pose)*150:(140+pose)*150];at=int.from_bytes(r[148:150],'little')-BASE
                for bg in range(8):self.assertEqual([native[bg*16+c] if c else None for c in unpack(atlas[at:at+128])],expected,(room,pose,bg))
    def test_giant_flower_patches_against_original_oam_writer(self):
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes();world=json.loads((ROOT/'default/world/manifest.json').read_text())
        for room,x,y in ((0x23,80,48),(0x33,112,16)):
            record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==room)
            a=load(rom,world['rooms'][record],0,room,0,0,equipped=False);g=a['g']
            raw=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes();pal=raw[11960:12088]
            bg=list(map(dac,rgb555(a['palettes'][:64])));obj=list(map(dac,rgb555(a['palettes'][64:128])))
            for pose in range(4):
                oam=[]
                if pose<3:
                    for addr,value in {0xffec:y+16,0xffee:x+8,0xfff1:pose,0xfff5:0,0xffed:0,0xc3c0:0,0xc123:0,0xc124:0}.items():g.mem[addr]=value
                    g.setpair(2,0x6316+pose*32);g.r[1]=8;g.call(0x3ce6,6)
                    oam=[g.mem[0xc030+i*4:0xc034+i*4] for i in range(8)]
                    self.assertTrue(any(oam[0]))
                for q in range(16):
                    cell=(y//8-1+q//4)*20+x//8-1+q%4;at=14800+pose*528+q*33;attr=raw[at]
                    self.assertEqual(attr,raw[11520+cell]);vals=[c for b in raw[at+1:at+33] for c in (b>>4,b&15)];expected=[]
                    for py in range(8):
                        for px in range(8):
                            wx=cell%20*8+px;wy=cell//20*8+py;oc=0
                            for oy,ox,tile,flags in oam:
                                sx=wx-(ox-8);sy=wy-(oy-16)
                                if 0<=sx<8 and 0<=sy<16:
                                    v=[*pixels(g.vram[0][tile*16:tile*16+16]),*pixels(g.vram[0][tile*16+16:tile*16+32])]
                                    oc=v[(15-sy if flags&64 else sy)*8+(7-sx if flags&32 else sx)]
                                    if oc:break
                            c=a['tiles'][cell][py*8+px]
                            expected.append(obj[8+oc] if oc and not(a['attrs'][cell]&128 and c) else bg[(a['attrs'][cell]&7)*4+c])
                    self.assertEqual([pal[(attr&7)*16+c] for c in vals],expected,(room,pose,q))
                    if pose==3:self.assertEqual(raw[at+1:at+33],raw[cell*32:(cell+1)*32])
    def test_flower_projectile_against_original_loaded_tiles(self):
        from pack_sprites import BASE,unpack
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes();world=json.loads((ROOT/'default/world/manifest.json').read_text())
        atlas=(ROOT/'default/combat/SPRITES.DAT').read_bytes()
        for room in (0x23,0x33):
            record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==room)
            a=load(rom,world['rooms'][record],0,room,0,0,equipped=False);g=a['g'];v=[*pixels(g.vram[0][0x1e0:0x1f0]),*pixels(g.vram[0][0x1f0:0x200])]
            palette=list(map(dac,rgb555(a['palettes'][64:128])));native=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes()[11960:12088]
            for pose in range(2):
                r=atlas[(137+pose)*150:(138+pose)*150];at=int.from_bytes(r[148:150],'little')-BASE
                expected=[palette[8+v[(15-y if pose^(x>=8) else y)*8+(15-x if x>=8 else x)]] if v[(15-y if pose^(x>=8) else y)*8+(15-x if x>=8 else x)] else None for y in range(16) for x in range(16)]
                for bg in range(8):self.assertEqual([native[bg*16+c] if c else None for c in unpack(atlas[at:at+128])],expected,(room,pose,bg))
    def test_stationary_composite_transparency_and_bg_priority(self):
        from export_objects import flower_patches
        for attr,bg,ink,expected in ((0,0x09,0x11,0xcc),(128,0x09,0x11,0xc9),(0,0x99,0x01,0x9c),(128,0x99,0x01,0x99)):
            with self.subTest(attr=attr,bg=bg,ink=ink):
                raw=bytearray(21659);raw[0]=bg;raw[11520]=attr
                obj=bytearray(4096)
                for tile in (0x50,0x52):obj[tile*32:(tile+2)*32]=bytes([ink])+bytes([17])*63
                p=dict(parts=dict(physical=bytes([27])*80,sprites_4bpp=obj))
                flower_patches(raw,p,[(0,0,126)],0x24)
                self.assertEqual(raw[12408],attr)
                self.assertEqual(raw[12409],expected)
                self.assertEqual(raw[12408+264+1],bg)
    def test_flower_composites_against_original_room_and_obj_pixels(self):
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes();world=json.loads((ROOT/'default/world/manifest.json').read_text())
        for room in (0x22,0x24,0x33):
            record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==room)
            a=load(rom,world['rooms'][record],0,room,0,0,equipped=False);art=a
            if room==0x22:
                record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==0x24)
                art=load(rom,world['rooms'][record],0,0x24,0,0,equipped=False)
            raw=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes();palette=raw[11960:12088]
            bg=list(map(dac,rgb555(a['palettes'][:64])));obj=list(map(dac,rgb555(a['palettes'][64:128])))
            count=raw[18552]
            for i in range(count):
                x,y,t=raw[(18553+i*3 if i<4 else 12128+(i-4)*3):][:3]
                if t in (124,204):continue
                self.assertEqual(t,126)
                for pose,tile in enumerate((0x50,0x52,None)):
                    ink=None if tile is None else [*pixels(art['g'].vram[0][tile*16:tile*16+16]),*pixels(art['g'].vram[0][tile*16+16:tile*16+32])]
                    self.assertTrue(ink is None or any(ink))
                    for q in range(4):
                        cell=(y//8+(q>>1))*20+x//8+(q&1);at=12408+i*396+pose*132+q*33
                        attr=raw[at];self.assertEqual(attr,raw[11520+cell])
                        vals=[c for b in raw[at+1:at+33] for c in (b>>4,b&15)]
                        expected=[]
                        for py in range(8):
                            for px in range(8):
                                c=a['tiles'][cell][py*8+px];sx=(q&1)*8+px;sy=(q>>1)*8+py
                                oc=ink[sy*8+(sx if sx<8 else 15-sx)] if ink is not None else 0
                                expected.append(obj[8+oc] if oc and not(a['attrs'][cell]&128 and c) else bg[(a['attrs'][cell]&7)*4+c])
                        self.assertEqual([palette[(attr&7)*16+c] for c in vals],expected,(room,i,pose,q))
                        if pose==2:self.assertEqual(raw[at+1:at+33],raw[cell*32:(cell+1)*32])
    def test_ghini_art_and_room_palettes_against_rom_loader(self):
        from pack_sprites import BASE,unpack
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes();world=json.loads((ROOT/'default/world/manifest.json').read_text())
        atlas=(ROOT/'default/combat/SPRITES.DAT').read_bytes()
        for room in (0x66,0x67,0x76,0x77):
            record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==room)
            a=load(rom,world['rooms'][record],0,room,0,0,equipped=False)
            pal=list(map(dac,rgb555(a['palettes'][64:128])))
            native=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes()[11960:12088]
            for i,(left,right,flip) in enumerate(((0x58,0x5a,False),(0x5c,0x5e,False),(0x58,0x5a,True),(0x5c,0x5e,True))):
                h=[[*pixels(a['g'].vram[0][t*16:t*16+16]),*pixels(a['g'].vram[0][t*16+16:t*16+32])] for t in (left,right)]
                self.assertTrue(any(h[0]) and any(h[1]),(room,i))
                v=[h[x//8][y*8+x%8] for y in range(16) for x in range(16)]
                if flip:v=[v[y*16+15-x] for y in range(16) for x in range(16)]
                pointer=int.from_bytes(atlas[(133+i)*150+148:(133+i)*150+150],'little')-BASE
                raw=unpack(atlas[pointer:pointer+128])
                for bg in range(8):
                    self.assertEqual([native[bg*16+c] if c else None for c in raw],[pal[8+c] if c else None for c in v],(room,i,bg))
    def test_buzz_blob_art_and_palettes_against_rom_loader(self):
        from pack_sprites import BASE,unpack
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes();world=json.loads((ROOT/'default/world/manifest.json').read_text())
        coverage=json.loads((ROOT/'default/combat/objects.json').read_text());atlas=(ROOT/'default/combat/SPRITES.DAT').read_bytes()
        for room in sorted({e['room'] for t in coverage['types'] if t['id']==185 for e in t['placements']}):
            record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==room)
            a=load(rom,world['rooms'][record],0,room,0,0,equipped=False);pal=list(map(dac,rgb555(a['palettes'][64:128])))
            if room==0xfb:
                # This entry snapshot retains its enemy sheet from the west.
                record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==0xbb)
                a=load(rom,world['rooms'][record],0,0xbb,0,0,equipped=False)
            native=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes()[11960:11976]
            for i,(l,r,flip) in enumerate(((0x62,0x64,False),(0x60,0x60,False),(0x62,0x64,True),(0x66,0x68,False),(0x60,0x60,False),(0x66,0x68,True))):
                h=[[*pixels(a['g'].vram[0][t*16:t*16+16]),*pixels(a['g'].vram[0][t*16+16:t*16+32])] for t in (l,r)]
                self.assertTrue(any(h[0]),(room,l))
                v=[h[x//8][y*8+(15-x if l==r and x>=8 else x%8)] for y in range(16) for x in range(16)]
                if flip:v=[v[y*16+15-x] for y in range(16) for x in range(16)]
                at=int.from_bytes(atlas[(127+i)*150+148:(127+i)*150+150],'little')-BASE
                self.assertEqual([native[c] if c else None for c in unpack(atlas[at:at+128])],[pal[c] if c else None for c in v],(room,i))
    def test_leever_and_crow_art_against_rom_loader(self):
        from pack_sprites import BASE,unpack
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        coverage=json.loads((ROOT/'default/combat/objects.json').read_text())
        atlas=(ROOT/'default/combat/SPRITES.DAT').read_bytes()
        for entity in (14,122):
            rooms=sorted({e['room'] for t in coverage['types'] if t['id']==entity for e in t['placements'] if e['status']=='native'})
            for room in rooms:
                record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==room)
                a=load(rom,world['rooms'][record],0,room,0,0,equipped=False)
                palette=list(map(dac,rgb555(a['palettes'][64:128])))
                art=a
                # Explicit initial-snapshot exceptions: DE omits its retained
                # Leever sheet; edge rooms 00/01/10 initially contain Moblins.
                # Compare the authored enemy sheet, preserving this room's pal.
                if (entity==14 and room==0xde) or (entity==122 and room in (0,1,0x10)):
                    source_room=3 if entity==14 else 0x46
                    record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==source_room)
                    art=load(rom,world['rooms'][record],0,source_room,0,0,equipped=False)
                native=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes()[11960:11976]
                variants=[(t,t,False,2) for t in (0x56,0x54,0x52,0x50)] if entity==14 else [(0x50,0x52,False,3),(0x54,0x56,False,3),(0x50,0x52,True,3),(0x54,0x56,True,3)]
                for i,(l,r,flip,pal) in enumerate(variants):
                    halves=[[*pixels(art['g'].vram[0][t*16:t*16+16]),*pixels(art['g'].vram[0][t*16+16:t*16+32])] for t in (l,r)]
                    self.assertTrue(any(halves[0]),(room,entity,l))
                    v=[halves[0 if entity==14 else x//8][y*8+(x if x<8 else 15-x) if entity==14 else y*8+x%8] for y in range(16) for x in range(16)]
                    if flip:v=[v[y*16+15-x] for y in range(16) for x in range(16)]
                    expected=[palette[pal*4+c] if c else None for c in v]
                    graphic=(119 if entity==14 else 123)+i
                    pointer=int.from_bytes(atlas[graphic*150+148:graphic*150+150],'little')-BASE
                    self.assertEqual([native[c] if c else None for c in unpack(atlas[pointer:pointer+128])],expected,(room,entity,i))
    def test_tektite_art_against_rom_loader(self):
        from pack_sprites import BASE,unpack
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==0x0a)
        a=load(rom,world['rooms'][record],0,0x0a,0,0,equipped=False)
        palette=list(map(dac,rgb555(a['palettes'][64:128])))
        atlas=(ROOT/'default/combat/SPRITES.DAT').read_bytes()
        native=(ROOT/'default/combat/R0A.DAT').read_bytes()[11960:11976]
        for frame,tile in enumerate((0x58,0x5a)):
            v=[*pixels(a['g'].vram[0][tile*16:tile*16+16]),*pixels(a['g'].vram[0][tile*16+16:tile*16+32])]
            self.assertTrue(any(v))
            expected=[palette[8+c] if c else None for y in range(16) for x in range(16) for c in [v[y*8+(x if x<8 else 15-x)]]]
            pointer=int.from_bytes(atlas[(116+frame)*150+148:(116+frame)*150+150],'little')-BASE
            actual=[native[c] if c else None for c in unpack(atlas[pointer:pointer+128])]
            self.assertEqual(actual,expected)
    def test_authored_recovery_heart_art_and_palette(self):
        from pack_sprites import BASE,unpack
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==0xa0)
        a=load(rom,world['rooms'][record],0,0xa0,0,0,equipped=False)
        palette=list(map(dac,rgb555(a['palettes'][64:128])))
        v=[*pixels(a['g'].vram[0][0xa80:0xa90]),*pixels(a['g'].vram[0][0xa90:0xaa0])]
        expected=[palette[16+v[y*8+x-4]] if 4<=x<12 and v[y*8+x-4] else None for y in range(16) for x in range(16)]
        native=(ROOT/'default/combat/RA0.DAT').read_bytes()[11960:11976]
        atlas=(ROOT/'default/combat/SPRITES.DAT').read_bytes();pointer=int.from_bytes(atlas[118*150+148:118*150+150],'little')-BASE
        self.assertEqual([native[c] if c else None for c in unpack(atlas[pointer:pointer+128])],expected)
    def test_cave_bats_and_object_patches(self):
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        record=next(s['record'] for s in world['slots'] if s['group']=='indoors_b' and s['index']==0xbd)
        a=load(rom,world['rooms'][record],2,0xbd,0x0a,0,equipped=False)
        pal=list(map(dac,rgb555(a['palettes'][64:128])))
        raw=(ROOT/'default/combat/I07.DAT').read_bytes();native=raw[11960:11976]
        for i,tile in enumerate((0x62,0x60)):
            v=list(pixels(a['g'].vram[0][tile*16:tile*16+16]))+list(pixels(a['g'].vram[0][tile*16+16:tile*16+32]))
            expected=[pal[v[y*8+(x if x<8 else 15-x)]] if v[y*8+(x if x<8 else 15-x)] else None for y in range(16) for x in range(16)]
            at=21139+i*128
            actual=[native[c] if c else None for b in raw[at:at+128] for c in (b>>4,b&15)]
            self.assertEqual(actual,expected)
        bg=list(map(dac,rgb555(a['palettes'][:64])))
        for object,offset in ((48,18575),(44,21527)):
            first=object//10*40+object%10*2
            for i in range(4):
                cell=first+i//2*20+i%2;p=raw[offset+i*33:offset+(i+1)*33]
                actual=[raw[11960+p[0]*16+c] for b in p[1:] for c in (b>>4,b&15)]
                expected=[bg[(a['attrs'][cell]&7)*4+c] for c in a['tiles'][cell]]
                self.assertEqual(actual,expected,(object,i))
        self.assertEqual(raw[18552],4)
        self.assertEqual([raw[18555+i*3] for i in range(4)],[25]*4)
        self.assertTrue(all(raw[18565+i//8]&(1<<(i%8)) for i,o in enumerate(a['physical']) if o==0xdd))

    def test_zol_and_gel_sprites_against_original(self):
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==0x71)
        a=load(rom,world['rooms'][record],0,0x71,0,0,equipped=False)
        pal=list(map(dac,rgb555(a['palettes'][64:128])))
        raw=(ROOT/'default/combat/R71.DAT').read_bytes();native=raw[11960:11976]
        for index,tile in enumerate((0x52,0x54,0x56,0x56)):
            source=list(pixels(a['g'].vram[0][tile*16:tile*16+16]))+list(pixels(a['g'].vram[0][tile*16+16:tile*16+32]))
            expected=[]
            for y in range(16):
                for x in range(16):
                    if index<2:c=source[y*8+(x if x<8 else 15-x)]
                    else:c=source[y*8+(11-x if index==3 else x-4)] if 4<=x<12 else 0
                    expected.append(pal[8+c] if c else None)
            at=20627+index*128
            actual=[native[c] if c else None for b in raw[at:at+128] for c in (b>>4,b&15)]
            self.assertEqual(actual,expected,index)

    def test_forest_chest_against_original_object_tiles(self):
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==0x71)
        a=load(rom,world['rooms'][record],0,0x71,0,0,equipped=False)
        raw=(ROOT/'default/combat/R71.DAT').read_bytes();pal=raw[11960:12088]
        original=list(map(dac,rgb555(a['palettes'][:64])))
        tiles=rom[0x1a*0x4000+0x2b1d+0xa1*4:0x1a*0x4000+0x2b1d+0xa1*4+4]
        bank=rom[0x1a*0x4000+0x2476+0x71]
        pointer=int.from_bytes(rom[0x1a*0x4000+0x1e76+0x71*2:0x1a*0x4000+0x1e78+0x71*2],'little')
        flags_at=bank*0x4000+pointer-0x4000+0xa1*4
        self.assertEqual(a['objects'][54],0xa0)
        for i,cell in enumerate((208,209,228,229)):
            patch=raw[21395+i*33:21395+(i+1)*33]
            actual=[pal[patch[0]*16+c] for b in patch[1:] for c in (b>>4,b&15)]
            flags=rom[flags_at+i];tile=tiles[i];at=0x1000+(tile if tile<128 else tile-256)*16
            from room_assets import orient
            expected=[original[(flags&7)*4+c] for c in orient(pixels(a['g'].vram[(flags>>3)&1][at:at+16]),flags)]
            self.assertEqual(actual,expected)

    def test_forest_sprites_against_loaded_rom(self):
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==0x70)
        a=load(rom,world['rooms'][record],0,0x70,0,0,equipped=False)
        g=a['g'];pal=list(map(dac,rgb555(a['palettes'][64:128])))
        raw=(ROOT/'default/combat/R70.DAT').read_bytes();native=raw[11960:11976]
        variants=[[(0x60,0),(0x62,0)],[(0x62,32),(0x60,32)],[(0x64,0),(0x66,0)],[(0x66,32),(0x64,32)],[(0x68,0),(0x6a,0)],[(0x6c,0),(0x6e,0)],[(0x6a,32),(0x68,32)],[(0x6e,32),(0x6c,32)],[(0x2a,0),(0x2a,32)],[(0x2a,64),(0x2a,96)],[(0x2c,0),(0x2e,0)],[(0x2e,32),(0x2c,32)]]
        for i,halves in enumerate(variants):
            expected=[None]*256
            for half,(tile,flags) in enumerate(halves):
                v=list(pixels(g.vram[0][tile*16:tile*16+16]))+list(pixels(g.vram[0][tile*16+16:tile*16+32]))
                self.assertTrue(any(v),(i,tile))
                for y in range(16):
                    for x in range(8):
                        c=v[(15-y if flags&64 else y)*8+(7-x if flags&32 else x)]
                        if c:expected[y*16+half*8+x]=pal[(3 if i<8 else 1)*4+c]
            at=18707+(i+3)*128
            actual=[native[c] if c else None for b in raw[at:at+128] for c in (b>>4,b&15)]
            self.assertEqual(actual,expected,i)

    def test_adjacent_room_scroll_palettes_fit(self):
        rooms=json.loads((ROOT/'default/combat/route.json').read_text())['rooms']
        counts={r:max((ROOT/f'default/combat/R{r:02X}.DAT').read_bytes()[11520:11840])+1 for r in rooms}
        chest=(ROOT/'default/combat/R71.DAT').read_bytes()
        counts[0x71]=max(counts[0x71],max(chest[21395+i*33] for i in range(4))+1)
        for r in rooms:
            for other in (r+1,r+16):
                if other in counts:self.assertLessEqual(counts[r]+counts[other],7,(r,other))

    def test_interior_physics_and_original_backgrounds(self):
        entries=json.loads((ROOT/'default/combat/entrances.json').read_text())
        self.assertEqual(len(entries),8)
        ph=assembly_bytes(section('data/objects/physics.asm','Indoors1ObjectPhysicFlags'))
        for e in entries:
            p=read_pack((ROOT/f'default/rooms/packs/{e["target"]}.RPK').read_bytes())
            raw=(ROOT/f'default/combat/I{e["id"]:02X}.DAT').read_bytes()
            collision=bytearray(ph[o] for o in p['parts']['physical'])
            if e['id']==8:collision[34]=collision[44]=1
            self.assertEqual(raw[11880:11960],bytes(collision))
            expected=[dac(c) for c in render_pack(p).getdata()]
            if e['id']==8:expected=witch_picture(p,0)
            for x,y in e['phones']:
                pal=list(map(dac,rgb555(p['parts']['palettes_rgb555'][64:128])))
                for half,tile in enumerate((0x50,0x52)):
                    v=[c for b in p['parts']['sprites_4bpp'][tile*32:(tile+2)*32] for c in (b>>4,b&15)]
                    self.assertTrue(any(v),'Unloaded telephone art')
                    for yy in range(16):
                        for xx in range(8):
                            if c:=v[yy*8+xx]:expected[(y+yy)*160+x+half*8+xx]=pal[8+c]
            books=[(y,x) for y,x,t in zip(*[iter(p['parts']['entities'])]*3) if t==0xdd]
            pal=list(map(dac,rgb555(p['parts']['palettes_rgb555'][64:128])))
            v=[c for b in p['parts']['sprites_4bpp'][0x58*32:0x5a*32] for c in (b>>4,b&15)]
            for i,(y,x) in enumerate(books):
                palette=(0,1,2,3,2,3,0,1)[i]
                for yy in range(16):
                    for xx in range(8):
                        if c:=v[yy*8+xx]:expected[(y*16+yy)*160+x*16+4+xx]=pal[palette*4+c]
            actual=[];attrs=raw[11520:11880];palette=raw[11960:12088]
            for y in range(128):
                for x in range(160):
                    cell=y//8*20+x//8;b=raw[cell*32+y%8*4+x%8//2];c=b&15 if x&1 else b>>4
                    actual.append(palette[attrs[cell]*16+c])
            self.assertEqual(actual,expected,e['target'])

    def test_field_sprites_against_original_loaded_vram(self):
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==0xa2)
        g=load(rom,world['rooms'][record],0,0xa2,0,0,equipped=False)['g']
        data=(ROOT/'default/combat/RA3.DAT').read_bytes()
        for index,tile,flip,mapping in ((0,0x5e,False,(0,5,12,7)),(1,0x5e,True,(0,5,12,7)),(2,0x9e,False,(0,13,14,5))):
            at=tile*16;v=list(pixels(g.vram[0][at:at+16]))+list(pixels(g.vram[0][at+16:at+32]))
            self.assertTrue(any(v))
            expected=[mapping[v[(15-y if flip else y)*8+x-4]] if 4<=x<12 else 0 for y in range(16) for x in range(16)]
            actual=[c for b in data[18707+index*128:18707+(index+1)*128] for c in (b>>4,b&15)]
            self.assertEqual(actual,expected)

    def test_shield_and_item_poses_against_original_rom_routine(self):
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        data=(ROOT/'default/combat/RA2.DAT').read_bytes()
        states=[rom[0x8000+t+d*2+f] for t in (0x910,0x918,0x920) for d in (3,2,1,0) for f in range(2)]
        self.assertEqual(states[:8],[0,1,4,5,6,7,10,11])
        for graphic,state in list(zip(list(range(8))+list(range(13,29)),states))+[(47,0x6c)]:
            g=AssetGB(rom);g.mem[0xfffe]=1;g.mem[0xff9d]=state;g.call(0x54f5,0x20)
            halves=[]
            for i in range(2):
                v=list(pixels(g.vram[0][i*32:i*32+16]))+list(pixels(g.vram[0][i*32+16:i*32+32]))
                a=g.mem[0xc11d+i]
                halves.append([v[(15-y if a&64 else y)*8+(7-x if a&32 else x)] for y in range(16) for x in range(8)])
            expected=[c+4 if c else 0 for y in range(16) for h in halves for c in h[y*8:y*8+8]]
            actual=[c for b in data[12408+graphic*128:12408+(graphic+1)*128] for c in (b>>4,b&15)]
            self.assertEqual(actual,expected,(graphic,state))

    def test_outdoor_room_pixels_and_entity_positions(self):
        meta=json.loads((ROOT/'default/combat/route.json').read_text())
        for room in meta['rooms']:
            p=read_pack((ROOT/f'default/rooms/packs/0_{room:02X}_00_0.RPK').read_bytes())
            data=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes();attrs=data[11520:11880];pal=data[11960:12088]
            source=render_pack(p);actual=[]
            for y in range(128):
                for x in range(160):
                    cell=y//8*20+x//8;b=data[cell*32+y%8*4+x%8//2];c=b&15 if x&1 else b>>4
                    actual.append(pal[attrs[cell]*16+c])
            self.assertEqual(actual,[dac(c) for c in source.getdata()],hex(room))
            expected=[(x*16,y*16,t) for y,x,t in zip(*[iter(p['parts']['entities'])]*3) if (t in ((61,110,13,14,18,45,58,122,124,126,185,204) if room==0xa3 else (9,11,13,14,18,27,45,58,110,122,124,126,155,185,197,198,204)) or (t==61 and room in (0xa6,0x8b,0xe9,0xf8))) and x<10 and y<8 and not (room==0x58 and t==122)]
            at=meta['entities_offset'];n=data[at];self.assertEqual(n,len(expected))
            self.assertEqual([tuple(data[(at+1+i*3 if i<4 else 12128+(i-4)*3):][:3]) for i in range(n)],expected)
            cut_at=at+13
            for i,o in enumerate(p['parts']['physical']):
                self.assertEqual(bool(data[cut_at+i//8]&(1<<(i%8))),o in (0x5c,0x0a),(hex(room),i))
            # Independently compare the replacement with original ground
            # objects already present in the source room, including DX dirt.
            obj=3 if room in (0xe0,0xe1,0xe3,0xe4,0xff) else 4
            candidates=[i for i,o in enumerate(p['parts']['visual_objects']) if o==obj]
            if not candidates:continue # Some rooms contain no uncut ground.
            actual=[]
            for y in range(16):
                for x in range(16):
                    at=cut_at+10+(y//8*2+x//8)*33;g=data[at]
                    b=data[at+1+y%8*4+x%8//2];c=b&15 if x&1 else b>>4
                    actual.append(pal[g*16+c])
            expected=[[dac(c) for c in source.crop((i%10*16,i//10*16,i%10*16+16,i//10*16+16)).getdata()] for i in candidates]
            self.assertIn(actual,expected,hex(room))

if __name__=='__main__':unittest.main()
