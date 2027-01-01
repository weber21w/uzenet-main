"""Native MK3 select art, compacted to the eight playable fighters.

MKBKGD OMODULE/OHEADER and MKSEL MUGS/OIMGTBL formats are shared with the
existing arena decoder. Font glyph rectangles follow MKTEXT.C.
"""
import hashlib,re,struct
import numpy as np
from PIL import Image,ImageOps
from psx_backgrounds import Arena,OVERLAY_BASE,rgba_palette,texture_page
from source_moves import EXE_SHA256

MUG_TABLE=0x80094998
ROSTER=((1,0,'KANO'),(2,4,'SUB-ZERO'),(3,1,'SONYA'),(5,13,'LIU KANG'),(6,7,'SEKTOR'),(4,8,'CYRAX'),(7,5,'STRYKER'),(8,14,'SMOKE'))
PANEL=(40,63)
PANEL_Y=43
CELL=(20,32) # Four columns, two rows.
def cell_origin(n):return 40+n%4*20,27+n//4*33
PALETTE=[0,56,7,255,191,82,164,173,91,216,101,92,83,19,4,32]


class Select(Arena):
    def __init__(self,disc,exe):
        assert hashlib.sha256(exe).hexdigest()==EXE_SHA256
        self.key='select';self.ceiling=0
        self.data=disc.get('ATTRACT/MKPSEL.OVL');art=disc.get('ATTRACT/ARTPSEL.BIN')
        self.hashes=dict(overlay=hashlib.sha256(self.data).hexdigest(),art=hashlib.sha256(art).hexdigest())
        assert len(self.data)==95204 and struct.unpack_from('<I',art)[0]==5
        self.pages=[];self.page_lengths=[]
        for p in struct.unpack_from('<5I',art,4):
            raw=texture_page(art,p);self.page_lengths.append(len(raw))
            self.pages.append(np.frombuffer(raw.ljust(65536,b'\0'),np.uint8).reshape(256,256))
        assert self.word(0x322c)==OVERLAY_BASE+0x3044
        assert struct.unpack_from('<hh',self.data,0x3230)==(-24,-24)
        self.planes=[dict(module=0x3044,x=-24,y=-24,world=0,plane=0)]
        self.mugs={}
        native_ids=(12,6,2,0,13,1,5,14,4,8,7,3,11,9,10)
        for i,native in enumerate(native_ids):
            address,x,y,character,pad=struct.unpack_from('<IhhHH',exe,MUG_TABLE-0x80010000+2048+i*12)
            assert character==native and pad==0
            self.mugs[native]=dict(address=address,x=x,y=y)

    def exe_word(self,address):return self.word(address-OVERLAY_BASE)

    def palette(self,address):
        offset=address-OVERLAY_BASE;count=self.word(offset)
        assert 1<=count<=256
        return rgba_palette(struct.unpack_from('<%dH'%(count+(count&1)),self.data,offset+4))

    def portrait(self,native):
        address=self.mugs[native]['address'];offset=address-OVERLAY_BASE
        cache,w,h,x,y,pal,page,u,v=struct.unpack_from('<IHHhhIHHI',self.data,offset)
        # Retail OIMGTBL includes the cached page/U/V after its palette word.
        # These are the same permanent textures allocated by MKSEL.C.
        assert (w,h,x,y)==(38,50,0,0) and page<len(self.pages)
        assert (v+h-1)*256+u+w<=self.page_lengths[page]
        pixels=self.pages[page][v:v+h,u:u+w];palette=self.palette(pal)
        assert pixels.shape==(h,w) and pixels.max()<len(palette)
        return Image.fromarray(palette[pixels])

    def image(self):
        result=Image.new('RGBA',(320,240),(0,0,0,255))
        result.alpha_composite(self.plane_image(0).crop((96,0,416,240)))
        return result.convert('RGB')


class NativeFont:
    def __init__(self,disc,source,exe):
        raw=np.frombuffer(disc.get('BKGDS/FONT.BIN'),np.uint8).reshape(70,256)
        assert raw.max()==15
        self.image=Image.fromarray(raw*17);self.tables={}
        for name,prefix in [('large','font15'),('small','font7N')]:
            part=source.split(prefix+'_panel_info[]=',1)[1].split('};',1)[0]
            ident=prefix.upper()
            values=re.findall(r'\{'+ident+r'_XOFF\+(\d+),'+ident+r'_YOFF\+(\d+),(\d+),(\d+)\}',part)
            assert len(values)==61
            self.tables[name]=[tuple(map(int,v)) for v in values]
            # Native glyph tables include the font texture's VRAM Y=170.
            address=0x80095510 if name=='large' else 0x8009541c
            packed=bytes(v for u,y,w,h in self.tables[name] for v in (u,y+170,w,h))
            assert exe[address-0x80010000+2048:address-0x80010000+2048+len(packed)]==packed

    def text(self,text,style='large',scale=1,color=(255,255,255)):
        table=self.tables[style];width=sum(7 if c==' ' else table[ord(c)-33][2] for c in text)
        image=Image.new('RGBA',(width,16 if style=='large' else 10))
        x=0
        for c in text:
            if c==' ':x+=7;continue
            u,v,w,h=table[ord(c)-33]
            assert w and h,('Unsupported native glyph',c)
            glyph=Image.new('RGBA',(w,h),color+(255,));glyph.putalpha(self.image.crop((u,v,u+w,v+h)))
            image.alpha_composite(glyph,(x,0));x+=w
        if scale!=1:image=image.resize((round(image.width*scale),round(image.height*scale)),Image.Resampling.LANCZOS)
        return image


def pack(image):
    pal=np.array(PALETTE);colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1).astype(np.uint8)
    target=Image.new('P',(1,1));target.putpalette(colors.flatten().tolist()+[0]*(768-48))
    image=image.convert('RGB');pixels=np.asarray(image)
    indices=np.array(image.quantize(palette=target,dither=Image.Dither.FLOYDSTEINBERG))
    # Keep the native marble and text neutral between the coarse DAC steps.
    # A full-color quantizer otherwise fills gray stone with brown speckles.
    neutral=np.array([0,3,5,6,7,8],np.uint8)
    gray=Image.new('P',(1,1));gray.putpalette(colors[neutral].flatten().tolist()+[0]*(768-18))
    g=np.asarray(image.convert('L').convert('RGB').quantize(palette=gray,dither=Image.Dither.FLOYDSTEINBERG))
    mask=pixels.max(axis=2)-pixels.min(axis=2)<30
    indices[mask]=neutral[g[mask]]
    assert indices.max()<16 and image.width%2==0
    return ((indices[:,::2]<<4)|indices[:,1::2]).tobytes()


def compose(base,panels,fighters=(1,2),mode=1,active=0):
    """Reference packed screen, also used for the exported frontend preview."""
    frame=np.frombuffer(base[256:],np.uint8).reshape(128,80).copy()
    for player,fighter in enumerate(fighters):
        if player and not mode:continue
        n=next(n for n,r in enumerate(ROSTER) if r[0]==fighter)
        paired=len(panels)>=len(ROSTER)*2*1260
        index=n*2+player if paired else n
        panel=np.frombuffer(panels[index*1260:(index+1)*1260],np.uint8).reshape(63,20).copy()
        # Support older exported banks in pixel-regression comparisons.
        if player and not paired:m=panel[:54,::-1];panel[:54]=(m<<4)|(m>>4)
        frame[43:106,player*60:player*60+20]=panel
        x,y=cell_origin(n);x+=player*2;y+=player*2;w=CELL[0]//2-player*2;bottom=y+CELL[1]-1-player*4
        ink=(player+1)*17
        frame[y,x//2:x//2+w]=ink;frame[bottom,x//2:x//2+w]=ink
        frame[y:bottom+1,x//2]=ink;frame[y:bottom+1,x//2+w-1]=ink
    x=68 if active else 4;frame[40,x:x+6]=0x33
    x,width=(43,16) if mode else (22,9);frame[118,x:x+width]=0x44
    return frame.tobytes()


def save_preview(packed,path):
    a=np.frombuffer(packed,np.uint8).reshape(128,80)
    indices=np.stack((a>>4,a&15),axis=-1).reshape(128,160)
    pal=np.array(PALETTE);colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1).astype(np.uint8)
    Image.fromarray(colors[indices]).resize((640,512),Image.Resampling.NEAREST).save(path)


def export(disc,exe,previews,out,source):
    select=Select(disc,exe);native=select.image();native.save(out/'selection-source-background.png')
    font=NativeFont(disc,source,exe)
    # Reuse exposed native marble below the old 15-slot grid. Only its layout
    # changes; both the stone cell borders and portraits are original pixels.
    screen=native.resize((160,128),Image.Resampling.LANCZOS).convert('RGBA')
    screen.paste(native.crop((0,202,320,240)).resize((112,91),Image.Resampling.LANCZOS),(24,17))
    # Player two reuses the previews mirrored, so give both sides one marble.
    screen.paste(ImageOps.mirror(screen.crop((0,0,40,110))),(120,0))
    heading=font.text('SELECT YOUR FIGHTER',scale=.55)
    screen.alpha_composite(Image.new('RGBA',(heading.width+4,heading.height+2),(0,0,0,190)),((160-heading.width)//2-2,7))
    screen.alpha_composite(heading,((160-heading.width)//2,8))
    portraits=[];records=[]
    for n,(slot,native_id,name) in enumerate(ROSTER):
        mug=select.portrait(native_id);mug.save(out/f'select-portrait-{slot}.png');portraits.append(mug)
        cell=native.crop((48,33,95,91)).convert('RGBA');cell.alpha_composite(mug,(5,5))
        x,y=cell_origin(n)
        screen.alpha_composite(cell.resize(CELL,Image.Resampling.LANCZOS),(x,y))
        records.append(dict(engine_slot=slot,native_id=native_id,name=name,source=select.mugs[native_id],cell=[x,y,*CELL],portrait_sha256=hashlib.sha256(mug.tobytes()).hexdigest()))
    for text,x in [('CPU',45),('VERSUS',87)]:screen.alpha_composite(font.text(text,'small'),(x,110))
    hint=font.text('SELECT:MODE A/START:OK','small')
    screen.alpha_composite(Image.new('RGBA',(160,10),(0,0,0,220)),(0,120))
    screen.alpha_composite(hint,((160-hint.width)//2,121))
    base=screen.convert('RGB');panels=bytearray()
    for n,(_,_,name) in enumerate(ROSTER):
        panel=base.crop((0,PANEL_Y,40,PANEL_Y+63)).convert('RGBA');sprite=previews[n]
        scale=min(34/sprite.width,53/sprite.height)
        sprite=sprite.resize((round(sprite.width*scale),round(sprite.height*scale)),Image.Resampling.LANCZOS)
        panel.alpha_composite(sprite,((40-sprite.width)//2,53-sprite.height))
        label=font.text(name,scale=.4)
        panel.alpha_composite(Image.new('RGBA',(40,9),(0,0,0,190)),(0,54))
        panel.alpha_composite(label,((40-label.width)//2,55))
        packed=pack(panel);panels.extend(packed)
        reverse=np.frombuffer(packed,np.uint8).reshape(63,20).copy()
        pixels=reverse[:54,::-1];reverse[:54]=(pixels<<4)|(pixels>>4)
        panels.extend(reverse.tobytes())
    for text,x,color in [('P1',9,(0,255,0)),('P2',137,(255,0,0))]:
        screen.alpha_composite(font.text(text,'small',color=color),(x,32))
    base=screen.convert('RGB');packed=pack(base)
    base=bytes(PALETTE)+bytes(240)+packed
    save_preview(compose(base,panels),out/'selection.png')
    # Each preview includes its original marble backing, so the existing row
    # loader can copy opaque spans without a new sprite engine.
    report=dict(source='supplied PS1 MK3 disc',module='ATTRACT/MKPSEL.OVL',art='ATTRACT/ARTPSEL.BIN',hashes=select.hashes,
        source_mug_table=hex(MUG_TABLE),source_background_module=hex(OVERLAY_BASE+0x3044),font='BKGDS/FONT.BIN / MKTEXT.C',
        font_sha256=hashlib.sha256(disc.get('BKGDS/FONT.BIN')).hexdigest(),font_tables=['0x80095510','0x8009541c'],
        layout=f'4 by 2 portraits, {len(records)} playable fighters, native stance previews',fighters=records,palette=PALETTE,
        preview_size=list(PANEL),preview_y=PANEL_Y,preview_bytes=len(panels),preview_orientations=2,
        preview_poses='native first stance frame; both orientations prepacked with readable names')
    (out/'selection.json').write_text(__import__('json').dumps(report,indent=2)+'\n')
    return base,bytes(panels),report
