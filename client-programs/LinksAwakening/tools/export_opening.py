"""Native opening assets from RPK2, original OAM tables and English dialogue.
NPCs are baked into this first room implementation; Link remains composited.
"""
import json,re,textwrap
from pathlib import Path
from PIL import Image
from room_pack import read_pack,render_pack
from export_ladx import SRC,pack4,png_tiles,dac,rgb_dac
from ladx_rooms import physics_table,assembly_bytes,section
from compile_rooms import load,group_for
from room_assets import pixels as planar, rgb555, orient
from export_ladx import rgb_values
from link_sprites import state_pixels
import hud_assets
import action_assets
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/combat'
AUTHORED_ROOMS=[0x80,0x90,0xa3,0xc3]+[0xa0+y*16+x for y in range(6) for x in range(3)]+[0x70,0x60,0x61,0x71,0x62,0x72,0x63,0x73,0x65]

def main():
    combat=(OUT/'COMBAT.DAT').read_bytes()
    rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
    p=read_pack((ROOT/'default/rooms/packs/2_A3_10_0.RPK').read_bytes());part=p['parts']
    world=json.loads((ROOT/'default/world/manifest.json').read_text())
    asset=load((ROOT/'assets/linksawakening.gbc').read_bytes(),world['rooms'][670],2,0xa3,0x10,0,equipped=False)
    obj=b''.join(pack4(planar(asset['g'].vram[0][i*16:i*16+16])) for i in range(256))
    action_header=action_assets.export(rom,obj,OUT)
    colors=bytes(dac(c) for c in rgb555(asset['palettes'][64:128]))
    def pair(left,right,flip=False):
        halves=[[c for b in obj[t*32:(t+2)*32] for c in (b>>4,b&15)] for t in (left,right)]
        result=[halves[x//8][y*8+x%8] for y in range(16) for x in range(16)]
        return [result[y*16+15-x] for y in range(16) for x in range(16)] if flip else result
    def overlay(im,pixels,x,y,palette):
        for py in range(16):
            for px in range(16):
                c=pixels[py*16+px]
                if c:im.putpixel((x+px,y+py),rgb_dac(colors[palette*4+c]))
    bed=[pair(0x40,0x42),pair(0x40,0x42,True),pair(0x44,0x46),pair(0x48,0x4a),pair(0x48,0x4c)]
    green=list(colors[:4]);sleep=list(colors[28:32])
    # Original animation tables select two 8x16 halves and their flips.
    def link_state(state):
        return pack4([c+4 if c else 0 for c in state_pixels(rom,state)])
    sprites=bytearray(combat[12408:12408+8*128])
    sprites.extend(b''.join(pack4([c+4 if c else 0 for c in b]) for b in bed))
    for table in (0x918,0x920):
        for d in (3,2,1,0):
            for f in range(2):sprites.extend(link_state(rom[0x8000+table+d*2+f]))
    def source_pair(pack,l,r,mirror=False):
        o=pack['parts']['sprites_4bpp'];halves=[[c for b in o[t*32:(t+2)*32] for c in (b>>4,b&15)] for t in (l,r)]
        return [halves[x//8][y*8+(7-x%8 if mirror and x>=8 else x%8)] for y in range(16) for x in range(16)]
    coast=read_pack((ROOT/'default/rooms/packs/0_F2_00_0.RPK').read_bytes())
    u=source_pair(coast,0x5c,0x5e)
    for fx,fy in ((0,0),(1,0),(1,1),(0,1)):
        sprites.extend(pack4([0 if not (c:=u[(15-y if fy else y)*16+(15-x if fx else x)]) else (0,12,14,15)[c] for y in range(16) for x in range(16)]))
    octo=read_pack((ROOT/'default/rooms/packs/0_C1_00_0.RPK').read_bytes())
    for d in range(4):
        for f in range(2):
            v=source_pair(octo,0x60+f*2,0x60+f*2,True) if d<2 else source_pair(octo,0x64+f*4,0x66+f*4)
            v=[v[(15-y if d==1 else y)*16+(15-x if d==3 else x)] for y in range(16) for x in range(16)]
            sprites.extend(pack4([(0,12,13,15)[c] for c in v]))
    sprites.extend(combat[12408+10*128:12408+14*128])
    # Pickable sword: original inventory tile 84, loaded by the ROM at 8800.
    g=asset['g'];v=list(planar(g.vram[0][0x840:0x850]))+list(planar(g.vram[0][0x850:0x860]))
    sprites.extend(pack4([(0,12,14,15)[v[y*8+x-4]] if 4<=x<12 else 0 for y in range(16) for x in range(16)]))
    sprites.extend(pack4([(0,12,13,15)[c] for c in source_pair(coast,0x78,0x78,True)]))
    sprites.extend(link_state(0x6c))
    assert len(sprites)==48*128
    common=bytes(dac(c) for c in rgb_values((SRC/'data/palettes/default_sprites.asm').read_text()))
    enemy=[common[9],common[10],common[14],common[11]]
    # A3 has spritesheet group 00 and retains the sheets from Mabe A2.
    field=read_pack((ROOT/'default/rooms/packs/0_A2_00_0.RPK').read_bytes())
    extra=bytearray()
    # Single 8x16 OBJ sprites, centered in the native 16x16 drawing footprint.
    wing=[c for b in field['parts']['sprites_4bpp'][0x5e*32:0x60*32] for c in (b>>4,b&15)]
    assert any(wing)
    for flip in (False,True):
        extra.extend(pack4([(0,5,12,7)[wing[(15-y if flip else y)*8+x-4]] if 4<=x<12 else 0 for y in range(16) for x in range(16)]))
    v=list(planar(asset['g'].vram[0][0x9e0:0x9f0]))+list(planar(asset['g'].vram[0][0x9f0:0xa00]))
    extra.extend(pack4([(0,13,14,5)[v[y*8+x-4]] if 4<=x<12 else 0 for y in range(16) for x in range(16)]))
    forest=read_pack((ROOT/'default/rooms/packs/0_70_00_0.RPK').read_bytes())
    for d in range(4):
        for f in range(2):
            l,r=((0x60,0x62),(0x64,0x66),(0x68+f*4,0x6a+f*4),(0x68+f*4,0x6a+f*4))[d]
            v=source_pair(forest,l,r)
            if d==3 or (d<2 and f):v=[v[y*16+15-x] for y in range(16) for x in range(16)]
            extra.extend(pack4([(0,12,13,15)[c] for c in v]))
    # Arrows use the common OBJ sheet and original four OAM variants.
    for d in range(4):
        v=source_pair(forest,0x2a,0x2a,True) if d<2 else source_pair(forest,0x2c,0x2e)
        v=[v[(15-y if d==1 else y)*16+(15-x if d==3 else x)] for y in range(16) for x in range(16)]
        extra.extend(pack4([(0,5,14,7)[c] for c in v]))
    slimes=read_pack((ROOT/'default/rooms/packs/0_71_00_0.RPK').read_bytes())
    for tile in (0x52,0x54):
        extra.extend(pack4([(0,12,4,15)[c] for c in source_pair(slimes,tile,tile,True)]))
    gel=[c for b in slimes['parts']['sprites_4bpp'][0x56*32:0x58*32] for c in (b>>4,b&15)]
    for flip in (False,True):
        extra.extend(pack4([(0,12,4,15)[gel[y*8+(11-x if flip else x-4)]] if 4<=x<12 else 0 for y in range(16) for x in range(16)]))
    bats=read_pack((ROOT/'default/rooms/packs/2_BD_0A_0.RPK').read_bytes())
    for tile in (0x62,0x60):extra.extend(pack4([c+4 if c else 0 for c in source_pair(bats,tile,tile,True)]))
    def scene(pack,npcs=False,room=None,indoors=False,cave=False):
        placed_types=set(pack['parts']['entities'][2::3])
        obj_colors=[common[6],common[17],common[18],common[19]] if 110 in placed_types else enemy
        if room in (0x70,0x60,0x61,0x71,0x62,0x72,0x63,0x73):obj_colors=[common[13],common[14],common[6],common[15]]
        im=Image.new('RGB',(160,144),'white');im.paste(render_pack(pack),(0,0))
        witch_images=[]
        if indoors:
            # Telephones are fixed furniture; use their original room sheet
            # and OBJ palette, including the handler's five-pixel Y offset.
            pal=rgb555(pack['parts']['palettes_rgb555'][64:128])
            if 64 in placed_types:
                # Original Witch rectangle, pose zero. Her forced source Y
                # is 64 (OAM top 48), with the cauldron in the lower pair.
                body=(SRC/'code/entities/05_witch.asm').read_text().split('Data_005_4780::',1)[1].split('func_005_47C0::',1)[0]
                table=assembly_bytes(body);background=im.copy()
                for pose in range(4):
                    im=background.copy()
                    for dy,dx,tile,flags in zip(*[iter(table[pose*16:pose*16+16])]*4):
                        v=[c for b in pack['parts']['sprites_4bpp'][tile*32:(tile+2)*32] for c in (b>>4,b&15)]
                        assert any(v),'Missing Witch sheet'
                        for yy in range(16):
                            for xx in range(8):
                                if c:=v[yy*8+(7-xx if flags&32 else xx)]:im.putpixel((64+dx+xx,48+dy+yy),rgb_dac(dac(pal[(flags&7)*4+c])))
                    witch_images.append(im)
                im=witch_images[0]
            for y,x,t in zip(*[iter(pack['parts']['entities'])]*3):
                if t!=128:continue
                v=source_pair(pack,0x50,0x52)
                for yy in range(16):
                    for xx in range(16):
                        if c:=v[yy*16+xx]:im.putpixel((x*16+xx,y*16-5+yy),rgb_dac(dac(pal[8+c])))
            books=[(y,x) for y,x,t in zip(*[iter(pack['parts']['entities'])]*3) if t==0xdd]
            for i,(y,x) in enumerate(books):
                v=[c for b in pack['parts']['sprites_4bpp'][0x58*32:0x5a*32] for c in (b>>4,b&15)]
                palette=(0,1,2,3,2,3,0,1)[i]
                for yy in range(16):
                    for xx in range(8):
                        if c:=v[yy*8+xx]:im.putpixel((x*16+4+xx,y*16+yy),rgb_dac(dac(pal[palette*4+c])))
        if npcs:
            overlay(im,pair(0x60,0x62,True),72,40,1)
            overlay(im,pair(0x58,0x5a),112,64,2)
            mattress=pair(0x4e,0x4e)
            mattress=[mattress[y*16+(15-x if x>=8 else x)] for y in range(16) for x in range(16)]
            overlay(im,mattress,48,36,6)
        # Same original status-bar tiles, with both item slots initially empty.
        hud=hud_assets.background(rom)
        for y in range(128,144):
            for x in range(160):
                cell=(y//8-16)*20+x//8;b=hud[cell*32+y%8*4+x%8//2];c=b&15 if x&1 else b>>4
                im.putpixel((x,y),rgb_dac(hud_assets.PALETTE[c]))
        cells=[];groups=[]
        for y in range(0,128,8):
            for x in range(0,160,8):
                v=[dac(c) for c in im.crop((x,y,x+8,y+8)).getdata()];cells.append(v)
        def object_tiles(obj,cell=0):
            at=cell//10*16+cell%10;dest=cell//10*64+cell%10*2
            g=a['g'];g.write(0xd711+at,obj);g.wram[2][0x711+at]=obj
            g.setpair(2,0xd711+at);g.setpair(1,0x9800+dest);g.call(0x3018 if cave else 0x300e)
            palette=rgb555(a['palettes'][:64]);result=[]
            for pos in (0,1,32,33):
                t=g.vram[0][0x1800+dest+pos];f=g.vram[1][0x1800+dest+pos]
                at=0x1000+(t if t<128 else t-256)*16
                result.append([dac(palette[(f&7)*4+c]) for c in orient(planar(g.vram[(f>>3)&1][at:at+16]),f)])
            return result
        if room is not None or cave:
            # Run the original object writer for the ground left by a cut.
            record=next(s['record'] for s in world['slots'] if s['group']==('indoors_b' if cave else 'overworld') and s['index']==(0xbd if cave else room))
            a=load(rom,world['rooms'][record],2 if cave else 0,0xbd if cave else room,0x0a if cave else 0,0,equipped=False)
            ground=object_tiles(0x0d if cave else 3 if room in (0xe0,0xe1,0xe3,0xe4,0xff) else 4)
        else:ground=[[0]*64]*4
        chest=object_tiles(0xe3,16) if room==0xd3 else object_tiles(0xa1) if room in (0x41,0x71) or cave else ground
        block=object_tiles(0xa7) if cave else ground
        witch_cells=[[dac(c) for c in image.crop((64+q%2*8,48+q//2*8,72+q%2*8,56+q//2*8)).getdata()] for image in witch_images for q in range(8)]
        for v in sorted(cells+ground+chest+block+witch_cells,key=lambda v:-len(set(v))):
            c=set(v)
            if any(c<=g for g in groups):continue
            candidates=[g for g in groups if len(g|c)<=8]
            if candidates:min(candidates,key=lambda g:len(c-g)).update(c)
            else:groups.append(c)
        assert len(groups)<=7
        pals=[]
        for g in groups:
            v=sorted(g)+[0]*(8-len(g));pals.append(v[:4]+green+v[4:]+obj_colors)
        pals += [[0]*4+green+[0]*4+obj_colors for _ in range(7-len(pals))]
        pals.append(hud_assets.PALETTE[:4]+green+hud_assets.PALETTE[8:12]+obj_colors)
        if 27 in placed_types:
            for palette in pals:palette[4]=common[10]
        raw=bytearray();attrs=[]
        for v in cells:
            index=next(i for i,g in enumerate(groups) if set(v)<=g);attrs.append(index)
            usable=[i for i in range(16) if not 4<=i<8 and i<12]
            raw.extend(pack4([next(i for i in usable if pals[index][i]==c) for c in v]))
        raw.extend(hud_assets.background(rom))
        raw.extend(bytes(attrs)+bytes([7]*40))
        ph=assembly_bytes(section('data/objects/physics.asm','Indoors1ObjectPhysicFlags')) if indoors else physics_table()
        collision=bytearray(ph[o] for o in pack['parts']['physical'])
        if indoors and 64 in placed_types:collision[34]=collision[44]=1
        raw.extend(collision)
        raw.extend(bytes(sum(pals,[])));raw.extend(bytes(12408-len(raw)))
        raw.extend(sprites)
        entities=[(x*16,y*16,t) for y,x,t in zip(*[iter(pack['parts']['entities'])]*3) if x<10 and y<8 and t in ((25,) if cave else (61,110) if room==0xa3 else (9,11,27,110,155,197,198))]
        assert len(entities)<=4
        raw.extend(bytes([len(entities)])+bytes(sum((list(e) for e in entities),[]))+bytes((4-len(entities))*3))
        cuttable=bytearray(10)
        if room is not None or cave:
            for i,o in enumerate(pack['parts']['physical']):
                if o in ((0xdd,) if cave else (0x5c,0x0a)):cuttable[i//8]|=1<<(i%8)
        raw.extend(cuttable)
        for v in ground:
            index=next(i for i,g in enumerate(groups) if set(v)<=g)
            raw.append(index)
            raw.extend(pack4([next(i for i in usable if pals[index][i]==c) for c in v]))
        raw.extend(extra)
        for v in chest+block:
            index=next(i for i,g in enumerate(groups) if set(v)<=g)
            raw.append(index)
            raw.extend(pack4([next(i for i in usable if pals[index][i]==c) for c in v]))
        if witch_cells:
            patches=bytearray()
            for v in witch_cells:
                index=next(i for i,g in enumerate(groups) if set(v)<=g)
                patches.append(index);patches.extend(pack4([next(i for i in usable if pals[index][i]==c) for c in v]))
            assert len(patches)==4*264
            raw[12408:12408+len(patches)]=patches
        return raw,im
    raw,im=scene(p,True);(OUT/'BEDROOM.DAT').write_bytes(raw);im.resize((480,432)).save(OUT/'bedroom-asset.png')
    village=read_pack((ROOT/'default/rooms/packs/0_A2_00_0.RPK').read_bytes())
    raw2,im=scene(village,room=0xa2);(OUT/'VILLAGE.DAT').write_bytes(raw2);assert len(raw)==len(raw2)
    routes=[];navigation=bytearray();flying=bytearray();coverage=[]
    for room in range(256):
        pack=read_pack((ROOT/f'default/rooms/packs/0_{room:02X}_00_0.RPK').read_bytes())
        data,_=scene(pack,room=room);(OUT/f'R{room:02X}.DAT').write_bytes(data);routes.append(room)
        flags=data[11880:11960];bits=0
        border=[y*10 for y in range(8)]+[y*10+9 for y in range(8)]+list(range(10))+list(range(70,80))
        for i,cell in enumerate(border):
            if flags[cell] in (0,2,3,5,6,9,10):bits|=1<<i
        navigation.extend(bits.to_bytes(5,'little'))
        air=sum(1<<i for i,cell in enumerate(border) if flags[cell] in (7,0x50) or pack['parts']['physical'][cell]==0x69)
        if air:flying.extend(bytes([room])+air.to_bytes(5,'little'))
        coverage.append(dict(room=room,entities=[t for y,x,t in zip(*[iter(pack['parts']['entities'])]*3)],authored=room in AUTHORED_ROOMS))
        if not room%16:print(f'Overworld row {room>>4:X}/F exported',flush=True)
    assert len(flying)<=0x380,'Airborne navigation overlaps end of SPI bank'
    (OUT/'NAV.DAT').write_bytes(navigation+flying)
    (OUT/'coverage.json').write_text(json.dumps(coverage,indent=2))
    (OUT/'route.json').write_text(json.dumps(dict(rooms=routes,entities_offset=12408+len(sprites)),indent=2))
    entrances=[]
    for room in AUTHORED_ROOMS:
        if room==0xa2:continue # The opening bedroom has its own story sequence.
        pack=read_pack((ROOT/f'default/rooms/packs/0_{room:02X}_00_0.RPK').read_bytes())
        for warp in zip(*[iter(pack['parts']['warps'])]*5):
            category,map_id,target,x,y=warp
            assert category&3==1
            key=f'{group_for(map_id)}_{target:02X}_{map_id:02X}_0'
            p=read_pack((ROOT/f'default/rooms/packs/{key}.RPK').read_bytes())
            returns=[w for w in zip(*[iter(p['parts']['warps'])]*5) if w[0]&3==0 and w[2]==room]
            assert len(returns)==1
            _,_,_,rx,ry=returns[0];rx-=8;ry-=16
            candidates=[(i%10*16,i//10*16,o) for i,o in enumerate(pack['parts']['physical']) if o in (0x61,0xe1,0xe2,0xe3,0xc6)]
            dx,dy,obj=min(candidates,key=lambda q:abs(q[0]-rx)+abs(q[1]-ry))
            assert abs(dx-rx)<=8 and abs(dy-ry)<=32
            stairs=[i for i,o in enumerate(p['parts']['physical']) if o==0xcb]
            exit_x,exit_y=(stairs[0]%10*16,stairs[0]//10*16) if stairs else (72,112)
            kind=2 if obj==0x61 and physics_table()[obj]==1 else int(obj in (0x61,0xc6))
            entry=[room,dx,dy,kind,x-8,min(y-16,96),rx,ry,exit_x,exit_y,int(bool(stairs))]
            data,im=scene(p,indoors=True,cave=key=='2_BD_0A_0');index=len(entrances)+1
            (OUT/f'I{index:02X}.DAT').write_bytes(data);im.resize((480,432)).save(OUT/f'interior-{index:02X}.png')
            phones=[(x*16,y*16-5) for y,x,t in zip(*[iter(p['parts']['entities'])]*3) if t==128]
            entrances.append(dict(id=index,source_room=room,target=key,warp=list(warp),return_warp=list(returns[0]),entry=entry,phones=phones))
    (OUT/'entrances.json').write_text(json.dumps(entrances,indent=2))
    font=png_tiles('fonts/font.png',sprite=True)
    textfont=b''.join(pack4([2 if 144<=i<=146 and c==3 else int(c!=0) for c in tile]) for i,tile in enumerate(font))+hud_assets.glyphs(rom)
    dungeon_names=0x6000+len(textfont)
    textfont+=b''.join(n.ljust(20).encode('ascii') for n in hud_assets.DUNGEON_NAMES)
    assert 0x6000+len(textfont)<=0x77e0,'Text font and dungeon names overlap remote attack state'
    (OUT/'TEXTFONT.DAT').write_bytes(textfont)
    mapping=[]
    for line in (SRC/'data/codepoint_to_tile.asm').read_text().splitlines():
        if re.match(r'\s*db ',line):mapping.extend(int(v.strip().replace('$','0x'),0) for v in line.split(';')[0].split('db',1)[1].split(','))
    source=''.join((SRC/f'text/dialog_{i}.asm').read_text() for i in (1,2,3,4));dialog=bytearray();offsets=[];manifest=[]
    for label in ('001','002','000','054','091','055','0D9','09B','0C0','1A0','0EF','141','1FD','0AC','203','205','207','201','20B','209','20E','00F','00C','009','0FE','0A1','230','0AA','0C2'):
        block=source.split('Dialog'+label+'::',1)[1].split('\nDialog',1)[0]
        texts=re.findall(r'dialog_text (.*)',block)
        # The supplied English DX 1.0 ROM uses the ELSE wording of Dialog054.
        text=''.join(re.findall(r'"([^"]*)"',texts[-1] if label=='054' else texts[0]))
        lines=textwrap.wrap(text,16);pages=[]
        for i in range(0,len(lines),2):pages.append(lines[i].ljust(16)+(lines[i+1] if i+1<len(lines) else '').ljust(16))
        # Logical dialogue records must skip the runtime save directory,
        # progression bytes and room-text buffer at bank 1:9000..91FF.
        # The archive is loaded once at boot, before SaveLoad initializes them.
        if len(dialog)<0x1200 and len(dialog)+1+32*len(pages)>0x1000:
            dialog.extend(bytes(0x1200-len(dialog)))
        if label=='0A1':offsets.extend([0]*4) # IDs 25..28 are Cukeman's annex.
        if label=='0C2':boot_dialog_bytes=len(dialog)
        offsets.append(len(dialog));dialog.append(len(pages));namechar=0
        for page in pages:
            for c in page:
                if c=='#':dialog.append(240+namechar);namechar=(namechar+1)%5
                else:dialog.append(mapping[ord(c)])
        manifest.append(dict(id=label,text=text,pages=pages))
    (OUT/'DIALOG.DAT').write_bytes(dialog)
    assert boot_dialog_bytes<=0x1400,'Dialogue overlaps scroll attributes at SPI 0x19400'
    assert len(dialog)-boot_dialog_bytes<=0x800,'Streamed dialogue overlaps scroll image'
    for src,dst in [('1C','WAKE'),('04','VILLAGE'),('1D','COAST'),('22','OWL'),('09','FOREST'),('0A','HOUSE'),('26','CAVE')]: (OUT/(dst+'.GBR')).write_bytes((ROOT/f'default/music/{src}.GBR').read_bytes())
    header=f'#define OPENING_BYTES {len(raw)}U\n#define TEXTFONT_BYTES {len(textfont)}U\n#define DUNGEON_NAMES 0x{dungeon_names:x}U\n#define DIALOG_BYTES {len(dialog)}U\n#define DIALOG_BOOT_BYTES {boot_dialog_bytes}U\n'
    header+=f'#define OPENING_ENTITIES {12408+len(sprites)}U\n'
    header+=f'#define OPENING_CUTS {12408+len(sprites)+13}U\n'
    header+=f'#define OPENING_EXTRA {len(raw)-len(extra)-264}U\n'
    header+=f'#define OPENING_CHEST {len(raw)-264}U\n'
    header+=f'#define OPENING_BLOCK {len(raw)-132}U\n'
    header+=f'#define ZOL_COLOR {common[10]}\n'
    bounds=[]
    for graphic in range(len(sprites)//128+len(extra)//128):
        data=sprites[graphic*128:(graphic+1)*128] if graphic<48 else extra[(graphic-48)*128:(graphic-47)*128]
        v=[c for b in data for c in (b>>4,b&15)]
        ink=[(i%16,i//16) for i,c in enumerate(v) if c]
        bounds.append([min(x for x,y in ink),min(y for x,y in ink),max(x for x,y in ink)+1,max(y for x,y in ink)+1])
    header+='static const u8 sprite_bounds[][4] PROGMEM={'+','.join('{'+','.join(map(str,b))+'}' for b in bounds)+'};\n'
    header+=f'#define ENTRANCE_COUNT {len(entrances)}\n'
    header+=f'#define WITCH_INTERIOR {next(e["id"] for e in entrances if e["target"]=="2_A2_0E_0")}\n'
    header+='static const u8 entrances[][11] PROGMEM={'+','.join('{'+','.join(map(str,e['entry']))+'}' for e in entrances)+'};\n'
    header+='static const u16 dialogue_offsets[] PROGMEM={'+','.join(map(str,offsets))+'};\n'
    header+='static const u8 opening_colors[] PROGMEM={'+','.join(map(str,green+sleep))+'};\n'
    header+='static const u8 bed_animation[] PROGMEM={3,3,3,3,3,4,3,4,3,3,3,2,2,2,2,2,0,0,1,1,0,0,1,1,0,0,1,1,0,0,1,1};\n'
    header+=f'#define NAV_BYTES {len(navigation)+len(flying)}U\n#define NAV_FLY_COUNT {len(flying)//6}U\n#define NAV_FLY_BASE 0xfc80U\n'
    header+=action_header
    (OUT/'opening.h').write_text(header);(OUT/'dialogue.json').write_text(json.dumps(manifest,indent=2))
    print('Opening',len(raw),'font',len(font)*32,'dialogue',len(dialog))
if __name__=='__main__':main()



