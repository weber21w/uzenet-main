"""Temporary SPI artwork for the animated title and two-fighter selection.

ROM title artwork is static: palette glow and menu controls are port effects.
Combat and frontend banks occupy the same SPI addresses at different times.
"""
import json,sys
from pathlib import Path
from project_paths import SFA2
sys.path.insert(0,str(SFA2/'tools'))
from hud_assets import GLYPHS
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw,ImageFont
from mk_font import text_image
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors'
def dac(a):
    a=np.asarray(a,dtype=np.uint16)
    return ((a[...,0]*7+127)//255|((a[...,1]*7+127)//255)<<3|((a[...,2]*3+127)//255)<<6).astype(np.uint8)
def rgb(a):
    a=np.asarray(a,dtype=np.uint16)
    return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),axis=-1).astype(np.uint8)
def image(path):return Image.open(ROOT/path).convert('RGB').resize((160,128),Image.Resampling.NEAREST)
def palette(images,reserve=()):
    samples=np.concatenate([np.asarray(i) for i in images])
    q=Image.fromarray(rgb(dac(samples))).quantize(colors=16-len(reserve),method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE)
    colors=dac(np.array(q.getpalette(),dtype=np.uint8).reshape(-1,3)[:16-len(reserve)])
    # PIL may return fewer entries for a simple black/gold title. Every runtime
    # palette still occupies exactly 16 bytes in the shared SPI palette bank.
    colors=np.pad(colors,(0,16-len(reserve)-len(colors)))
    return np.r_[colors,np.array(reserve,np.uint8)]
def encode(im,pal):
    lookup=((rgb(np.arange(256,dtype=np.uint8)).astype(int)[:,None]-rgb(pal).astype(int)[None])**2).sum(axis=2).argmin(axis=1)
    a=lookup[dac(im)].astype(np.uint8)
    return ((a[:,::2]<<4)|a[:,1::2]).tobytes()
title=image('build/frontend-intro/000888.png')
# Keep the gold lettering; omit the gradient, border, publisher and prompt.
original=np.asarray(title);title=Image.new('RGB',(160,128))
logo=Image.fromarray(original).crop((25,18,136,101)).resize((132,80),Image.Resampling.NEAREST)
lettering=np.array(logo);lettering[lettering[:,:,1]<24]=0;logo=Image.fromarray(lettering)
title.paste(logo,(14,3))
board=image('build/frontend-select/001260.png')
texture=board.crop((0,0,160,14))
board.paste(board.crop((0,15,160,100)),(0,0))
for y in range(84,128,14):board.paste(texture,(0,y))
# Reserve the lower 80 rows for unscaled gameplay sprites.
board.paste(board.crop((0,0,160,84)).resize((160,48),Image.Resampling.NEAREST),(0,0))
for y in range(48,128,14):board.paste(texture,(0,y))
names=['JOHNNY CAGE','KANO','SUB-ZERO','SONYA','RAIDEN','LIU KANG','SCORPION','GORO','SHANG TSUNG','REPTILE']
boxes=[(10,10,37,46),(38,10,65,46),(94,10,121,46),(122,10,149,46),(38,47,65,83),(66,47,93,83),(94,47,121,83)]
boxes.extend([(66,10,93,46),(10,47,37,83),(122,47,149,83)])
boxes=[(x,round(y*48/84),r,round(b*48/84)) for x,y,r,b in boxes]
native_tower=Image.open(ROOT/'build/battle-plan/001560.png').convert('RGB')
boss_portraits=[native_tower.crop((96,136,144,184)),native_tower.crop((96,72,144,120))]
reptile_portrait=np.array(board.crop((95,48,120,82)))
mask=(reptile_portrait[:,:,0]>100)&(reptile_portrait[:,:,1]>70)&(reptile_portrait[:,:,2]<100)
reptile_portrait[mask]=np.stack((reptile_portrait[:,:,2][mask]//2,reptile_portrait[:,:,0][mask],reptile_portrait[:,:,2][mask]),axis=-1)
boss_portraits.append(Image.fromarray(reptile_portrait))
bonus_board=board.copy()
for b,portrait in zip(boxes[7:9],boss_portraits[:2]):bonus_board.paste(portrait.resize((b[2]-b[0]-1,b[3]-b[1]-1),Image.Resampling.NEAREST),(b[0]+1,b[1]+1))
font=ImageFont.load_default(size=8)
menus=[]
def menu(p1,p2,choosing,phase,bonus=False):
    im=(bonus_board if bonus else board).copy();d=ImageDraw.Draw(im);d.fontmode='1'
    if phase==0:d.rectangle(boxes[p1],outline=(255,0,0),width=2)
    elif choosing==2:d.rectangle(boxes[p2],outline=(0,255,0),width=2)
    return im
for p1 in range(7):
    for phase in range(2):menus.append(menu(p1,6,1,phase))
for p1 in range(7):
    for p2 in range(7):
        for phase in range(2):menus.append(menu(p1,p2,2,phase))
bonus_menu_start=len(menus)
for p1 in range(10):
    for phase in range(2):menus.append(menu(p1,6,1,phase,True))
for p1 in range(10):
    for p2 in range(10):
        for phase in range(2):menus.append(menu(p1,p2,2,phase,True))
titles=[]
for selected in range(3):
    for difficulty in ('EASY','MED','HARD'):
        im=title.copy();d=ImageDraw.Draw(im)
        for row,label in enumerate(('SINGLE '+difficulty,'VERSUS','UZENET')):
            y=94+row*10;x=(160-(len(label)*4-1))//2
            if row==selected:d.rectangle((30,y-2,129,y+6),fill=(0,0,0),outline=(255,255,255))
            for i,ch in enumerate(label):
                if ch==' ':continue
                for yy in range(5):
                    for xx in range(3):
                        if GLYPHS[ch][yy*3+xx]=='1':d.point((x+i*4+xx,y+yy),fill=(255,255,255) if row!=2 else (144,144,144))
        titles.append(im)
pals=[palette(titles,reserve=(0,7,255)),palette(titles,reserve=(0,7,255)),palette(menus,reserve=(0,7,56,63,255))]
for phase in range(16):
    pal=pals[1].copy()
    for i,c in enumerate(pal):
        r=int(c)&7;g=(int(c)>>3)&7;b=int(c)>>6
        if (phase<4 or phase>=12) and r>=5 and 2<=g<=r and b<=1:g-=1
        if 4<=phase<8 and r>=2 and g<=1 and b<=1:r-=1
        pal[i]=r|(g<<3)|(b<<6)
    pals.append(pal)
blob=bytearray(b''.join(p.tobytes() for p in pals));blob.extend(bytes((-len(blob))%256))
unique={};frames=[];frame_ids={}
def add(im,palette_id,encode_palette=None):
    data=encode(im,pals[palette_id if encode_palette is None else encode_palette])
    if data not in unique:unique[data]=len(blob);blob.extend(data)
    key=(unique[data],palette_id)
    if key not in frame_ids:
        frame_ids[key]=len(frames);frames.append(dict(offset=unique[data],palette=palette_id))
    return frame_ids[key]
intro_seq=[]
title_seq=[add(im,3+phase,1) for im in titles for phase in range(16)]
menu_seq=[add(im,2) for im in menus]
challenger=board.copy()
ImageDraw.Draw(challenger).rectangle((0,30,159,70),fill=(0,0,0))
for label,y in [('NEW',34),('CHALLENGER',52)]:
    text=text_image(label).convert('RGBA');challenger.paste(text,((160-text.width)//2,y),text)
challenger_id=add(challenger,2)
# Unscaled native idle sprites, stored as reusable left/right half-screen strips.
assets=json.loads((OUT/'assets.json').read_text());actors=(OUT/'MK.DAT').read_bytes();actor_colors=rgb(np.frombuffer(actors[:16],np.uint8));minis=[]
for f,seq in enumerate(assets['sequences']):
    frames0=[]
    unique_seq=list(dict.fromkeys(seq))
    for phase in range(4):
        pid=unique_seq[phase%len(unique_seq)]
        if assets.get('sprite_storage')=='unified-packed':
            pose=assets['poses'][pid];w,h=pose['width'],pose['height'];off=pose['offset']
            packed=np.frombuffer(actors[off:off+w*h//2],np.uint8).reshape(h,w//2)
            idx=np.zeros((80,48),np.uint8);left,top,right,bottom=pose['source_crop_box']
            idx[top:bottom,left:right]=np.stack((packed>>4,packed&15),axis=-1).reshape(h,w)
        else:
            off=assets['pose_offset']+pid*3840
            packed=np.frombuffer(actors[off:off+1920],np.uint8).reshape(80,24);idx=np.stack((packed>>4,packed&15),axis=-1).reshape(80,48)
        rgba=np.zeros((80,48,4),np.uint8);rgba[:,:,:3]=actor_colors[idx];rgba[:,:,3]=(idx!=0)*255
        frames0.append(Image.fromarray(rgba))
    minis.append(frames0)
if (OUT/'bosses.json').exists():
    bm=json.loads((OUT/'bosses.json').read_text());bp=(OUT/'BOSSES.DAT').read_bytes()
    for boss in range(2):
        frames0=[];seq=bm['sequences'][boss][0]
        for phase in range(4):
            p=bm['poses'][seq[phase*len(seq)//4]];off,width,x,height,y=p;off-=bm['base']
            data=np.frombuffer(bp[off:off+width//2*height],np.uint8).reshape(height,width//2)
            idx=np.stack((data>>4,data&15),axis=-1).reshape(height,width)
            rgba=np.zeros((height,width,4),np.uint8);rgba[:,:,:3]=actor_colors[idx];rgba[:,:,3]=(idx!=0)*255
            canvas=Image.new('RGBA',(80,80));canvas.alpha_composite(Image.fromarray(rgba),(x+16,y))
            frames0.append(canvas)
        minis.append(frames0)
else:
    for boss in range(2):minis.append([boss_portraits[boss].convert('RGBA').resize((24,40))]*4)
reptile_minis=[]
for im in minis[6]:
    a=np.array(im);mask=(a[:,:,0]>130)&(a[:,:,1]>100)&(a[:,:,2]<190);a[mask,0]=0;a[mask,1]=255;a[mask,2]=0
    reptile_minis.append(Image.fromarray(a))
minis.append(reptile_minis)
corner_offsets=[]
for f in range(11):
    for phase in range(4):
        for side in range(2):
            im=board.crop((side*80,48,side*80+80,128)).convert('RGBA')
            if f<10:
                sprite=minis[f][phase]
                if side:sprite=sprite.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
                im.alpha_composite(sprite,((80-sprite.width)//2,80-sprite.height))
            corner_offsets.append(len(blob));blob.extend(encode(im.convert('RGB'),pals[2]))
# Native font countdown, kept independent of selection scanout overlays.
continue_ids=[]
for number in range(10):
    im=Image.new('RGBA',(160,128),(0,0,0,255))
    for label,y in [('CONTINUE',26),(str(9-number),58),('PRESS START',96)]:
        word=text_image(label);im.alpha_composite(word,((160-word.width)//2,y))
    continue_ids.append(add(im.convert('RGB'),2))
im=Image.new('RGBA',(160,128),(0,0,0,255));word=text_image('GAME OVER');im.alpha_composite(word,((160-word.width)//2,56))
continue_ids.append(add(im.convert('RGB'),2))
# Original full-resolution selection portraits, before 160-pixel reduction.
source=Image.open(ROOT/'build/frontend-select/001260.png').convert('RGB')
portrait_boxes=[(22,46,72,105),(78,46,128,105),(190,46,240,105),(246,46,296,105),(78,111,128,171),(134,111,184,171),(190,111,240,171)]
portrait_boxes=[(l+2,t+3,r-2,b-3) for l,t,r,b in portrait_boxes]
portraits=[source.crop(b).resize((56,64),Image.Resampling.NEAREST) for b in portrait_boxes]
portraits.extend(im.resize((56,64),Image.Resampling.NEAREST) for im in boss_portraits)
p=palette(portraits,reserve=(0,7));vspal=np.r_[p[14],p[:14],p[15]]
vs_palette=len(blob);blob.extend(vspal.tobytes());vs_portraits=[];vs_names=[]
for im in portraits:vs_portraits.append(len(blob));blob.extend(encode(im,vspal))
for name in names:
    im=Image.new('RGBA',(66,10),(0,0,0,255));label=text_image(name,small=True);im.alpha_composite(label,((66-label.width)//2,1))
    vs_names.append(len(blob));blob.extend(encode(im.convert('RGB'),vspal))
vs_word=len(blob);word=text_image('VS');blob.extend(encode(word.convert('RGB'),vspal))
# Preserve the native tower artwork with its own gray/portrait palette.
from battle_plan_assets import build as battle_plans
plans,battle_orders,battle_markers=battle_plans(ROOT,names)
battle_pal=palette(plans,reserve=(0,7,255));battle_palette=len(blob);blob.extend(battle_pal.tobytes())
battle_rows=[]
for player,im in enumerate(plans):
    battle_rows.append(len(blob));blob.extend(encode(im,battle_pal));blob.extend(encode(battle_markers[player],battle_pal))
    im.save(OUT/f'battle-plan-{player}.png')
assert len(blob)<61*65536
(OUT/'FRONT.DAT').write_bytes(blob)
h=f'#define MK_FRONT_BYTES {len(blob)}UL\n#define MK_INTRO_COUNT {len(intro_seq)}\n#define MK_TITLE_COUNT 16\n'
h+=f'#define MK_CHALLENGER_IMAGE {challenger_id}\n'
h+=f'#define MK_BONUS_MENU_START {bonus_menu_start}\n'
for name,values,kind in [('mk_front_offsets',[f['offset'] for f in frames],'unsigned long'),('mk_front_palettes',[f['palette'] for f in frames],'unsigned char'),('mk_intro_sequence',intro_seq,'unsigned short'),('mk_title_sequence',title_seq,'unsigned short'),('mk_menu_sequence',menu_seq,'unsigned short')]:
    h+=f'static const {kind} {name}[] PROGMEM={{'+','.join(map(str,values))+'};\n'
h+='static const u16 mk_continue_images[11] PROGMEM={'+','.join(map(str,continue_ids))+'};\n'
h+='static const u8 mk_ladder[10][6] PROGMEM={'+','.join('{'+','.join(map(str,o))+'}' for o in battle_orders)+'};\n'
h+=f'#define MK_CORNER_BASE {corner_offsets[0]}UL\n'
vs_cache=62*65536+16384;battle_cache=61*65536+16384
assert battle_cache+16+412*80<62*65536
assert vs_cache+battle_palette-vs_palette<63*65536
delta=vs_cache-vs_palette
h+=f'#define MK_VS_CACHE {vs_cache}UL\n#define MK_VS_DISK {vs_palette}UL\n#define MK_VS_CACHE_BYTES {battle_palette-vs_palette}UL\n#define MK_BATTLE_CACHE {battle_cache}UL\n'
h+=f'#define MK_VS_PALETTE {vs_cache}UL\n#define MK_VS_WORD {vs_word+delta}UL\n'
h+='#define MK_BATTLE_MARKER_SLOT (62UL*65536-200)\n'
h+=f'#define MK_BATTLE_PALETTE {battle_palette}UL\n#define MK_BATTLE_HEIGHT 412\n'
h+='static const u32 mk_battle_rows[10] PROGMEM={'+','.join(str(a)+'UL' for a in battle_rows)+'};\n'
for name,values in [('mk_vs_portraits',vs_portraits),('mk_vs_names',vs_names)]:h+='static const u32 '+name+'[] PROGMEM={'+','.join(str(v+delta)+'UL' for v in values)+'};\n'
(OUT/'front_assets.h').write_text(h)
meta=dict(title_choices=['SINGLE EASY/MED/HARD','VERSUS','UZENET'],corner_offsets=corner_offsets,corner_frames=4,corner_stride=8,corner_top=48,corner_half_bytes=3200,continue_images=continue_ids,vs_palette=vs_palette,vs_portraits=vs_portraits,vs_names=vs_names,vs_word=vs_word,portrait_source_boxes=portrait_boxes,bytes=len(blob),unique_bitmaps=len(unique),frames=frames,intro_sequence=intro_seq,title_sequence=title_seq,menu_sequence=menu_seq,bonus_menu_start=bonus_menu_start,intro_source_frames=[],intro_sample_fields=0,title_sample_fields=8,selection_order=names,scope='ROM title, portraits and native tower; port menus and animated fighter corners.')
meta.update(battle_palette=battle_palette,battle_rows=battle_rows,battle_height=412,battle_orders=battle_orders,battle_centers=[round(y*412/720) for y in [682,634,586,538,490,442,394,330,282,234,160,96]],battle_marker_bytes=200)
(OUT/'frontend.json').write_text(json.dumps(meta,indent=2))
def preview(fid):
    f=frames[fid];a=np.frombuffer(blob[f['offset']:f['offset']+10240],np.uint8).reshape(128,80)
    a=np.stack((a>>4,a&15),axis=-1).reshape(128,160)
    return Image.fromarray(rgb(pals[f['palette']])[a]).resize((640,512),Image.Resampling.NEAREST)
previews=[preview(i) for i in title_seq];previews[0].save(OUT/'title-demo.gif',save_all=True,append_images=previews[1:],duration=133,loop=0)
preview(menu_seq[(7+2*7+6)*2]).save(OUT/'select-preview.png')
flashing=[preview(menu_seq[(7+2*7+2)*2+phase]) for phase in range(2)]
flashing[0].save(OUT/'select-overlap.gif',save_all=True,append_images=flashing[1:],duration=17,loop=0)
print(json.dumps({k:meta[k] for k in ('bytes','unique_bitmaps','scope')}))
