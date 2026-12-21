"""Export a scrolling stage and genuine four-pose walk cycles for AVR use."""
import json,math,struct,os
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
from fighter_colors import alternate
from fighter_art import canvas as fighter_canvas
from video_layout import HUD_LINES,VISIBLE_HEIGHT,FIRST_RENDER_LINE
from walk_config import ROOT,OUT,HEIGHT,TOP,BOTTOM,FEET,SPRITE_HEIGHT,STAGE,scroll_rate
from game_resources import image as resource_image
OUT.mkdir(parents=True,exist_ok=True)
def dac(a):
    a=np.asarray(a,dtype=np.uint16)
    return (((a[...,0]*7+127)//255)|(((a[...,1]*7+127)//255)<<3)|(((a[...,2]*3+127)//255)<<6)).astype(np.uint8)
def rgb(a):
    a=np.asarray(a,dtype=np.uint16)
    return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),axis=-1).astype(np.uint8)
def pack(a):return bytes(((a[:,::2]<<4)|a[:,1::2]).ravel())

stage=resource_image('initial-world.png')
ground=169*224/192
stage=stage.convert('RGB').resize((400,192),Image.Resampling.NEAREST,box=(0,ground-ground/1.25,512,ground+(224-ground)/1.25))
stage=stage.resize((400,HEIGHT),Image.Resampling.NEAREST)
hud=resource_image('initial-screen.png').resize((160,HEIGHT),Image.Resampling.NEAREST)
poses=[];origins=[]
for name in ('ryu','ken'):
    for i in range(4):
        if name=='ryu':
            pid=(4,46,47,48)[i]
            im=Image.open(ROOT/f'assets/resources/fighters/ryu/pose-{pid:03}.png').convert('RGBA')
            origin=f'ryu/pose-{pid:03}'
        else:
            frame=(2402,2407,2412,2417)[i]
            im=resource_image(f'walk/ken-{frame}.png')
            im=im.crop(im.getbbox());origin=f'walk-capture/{frame:06}'
        im=im.resize((math.ceil(im.width*160/256*1.25),math.ceil(im.height*HEIGHT/224*1.25)),Image.Resampling.NEAREST)
        assert im.width<=32 and im.height<=SPRITE_HEIGHT,(name,im.size)
        canvas=Image.new('RGBA',(32,SPRITE_HEIGHT));canvas.paste(im,((32-im.width)//2,SPRITE_HEIGHT-im.height))
        poses.append(canvas);origins.append(origin)

# One shared palette enables transparent composition into a packed SPI buffer.
# Give fighter colors extra weight; index zero is reserved for sprite holes.
samples=[np.asarray(stage).reshape(-1,3),np.asarray(hud).reshape(-1,3)]
for pose in poses:
    a=np.asarray(pose);samples.append(np.tile(a[:,:,:3][a[:,:,3]>0],(8,1)))
pixels=np.concatenate(samples);strip=Image.fromarray(pixels.reshape(1,-1,3))
q=strip.quantize(colors=15,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE).convert('RGB')
colors=np.unique(dac(np.asarray(q)).ravel())
if len(colors)>14:
    q=strip.quantize(colors=14,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE).convert('RGB')
    colors=np.unique(dac(np.asarray(q)).ravel())
assert len(colors)<=14 # Reserve index 15 for the independently animated backdrop.
reserved=[]
for wanted in (0,7,255):
    if wanted not in colors:
        choices=[i for i,c in enumerate(colors) if c not in reserved]
        nearest=min(choices,key=lambda i:sum((rgb(colors[i]).astype(int)-rgb(np.uint8(wanted)).astype(int))**2))
        colors[nearest]=wanted
    reserved.append(wanted)
from shared_palette import optimize as optimize_palette
colors=optimize_palette(ROOT,OUT,colors)
palette=np.r_[np.uint8(0),colors,np.zeros(15-len(colors),dtype=np.uint8)]
palrgb=rgb(colors).astype(np.int32)
def indices(im):
    a=np.asarray(im).astype(np.int32)
    return (np.argmin(((a[:,:,:3,None]-palrgb.T[None,None,:,:])**2).sum(axis=2),axis=2)+1).astype(np.uint8)
world=indices(stage);ui=indices(hud)
# Original super startup subtracts 12 from each 5-bit stage channel.
# Reserve one otherwise unused DAC entry for the dominant missing dark shade.
stage5=(np.asarray(stage).astype(np.int32)*31+127)//255
dark_rgb=(np.maximum(0,stage5-12)*255//31).astype(np.uint8)
values,counts=np.unique(dac(dark_rgb),return_counts=True)
extra=max((int(v) for v in values if v not in palette[:15]),key=lambda v:int(counts[np.where(values==v)[0][0]]),default=0)
effect_palette=palette.copy();effect_palette[15]=extra
effect_rgb=rgb(effect_palette).astype(np.int32)
dark_indices=np.argmin(((dark_rgb.astype(np.int32)[:,:,:,None]-effect_rgb.T[None,None,:,:])**2).sum(axis=2),axis=2).astype(np.uint8)
(OUT/'super-background.bin').write_bytes(pack(dark_indices))
# Preserve the established palette; replace only the static top HUD in gameplay.
# Colors are selected from the same palette as the stage and sprites.
def hud_color(rgb):
    return int(np.argmin(((palrgb-np.array(rgb))**2).sum(axis=1)))+1
hud_colors={name:hud_color(color) for name,color in [('DARK',(0,0,0)),('LIGHT',(255,255,255)),('LIFE',(255,0,0)),('EMPTY',(255,255,255)),('SUPER0',(255,0,0)),('SUPER1',(255,0,0))]}
hud_defines=''.join(f'#define HUD_{name} {value}\n' for name,value in hud_colors.items())
hud_defines+=f'#define SUPER_BG_COLOR {extra}\n'
from hud_assets import template,fill
from selection_assets import generate as selection_backgrounds
(OUT/'frontend-combat-palette.json').write_text(json.dumps(palette.tolist()))
selection_backgrounds(ROOT,OUT,indices,hud_colors,pack)
roster=json.loads((ROOT/'assets/fighters.json').read_text())
hud_templates=[template((fighter['name'],fighter['name']),hud_colors) for fighter in roster]
ui[:16]=fill(hud_templates[0],colors=hud_colors)
blob=bytearray(palette.tobytes());bg_offset=len(blob);blob.extend(pack(world))
hud_offset=len(blob);blob.extend(pack(np.r_[ui[:TOP],ui[BOTTOM:]]))
sprite_offset=len(blob);records=[];bounds=[]
bank_bytes=0x80000
fighter_pixels=[bytearray() for _ in roster]
fighter_alternates=[bytearray() for _ in roster]
def row_bounds(a):
    result=bytearray((len(a)+7)//8*16)
    for y,row in enumerate(a):
        pairs=np.flatnonzero((row[::2]!=0)|(row[1::2]!=0))
        if len(pairs):result[y*2:y*2+2]=bytes((int(pairs[0]*2),int((pairs[-1]+1)*2)))
    return result
for n,pose in enumerate(poses):
    a=indices(pose);a[np.array(pose)[:,:,3]==0]=0
    alt=indices(alternate(pose,n//4));alt[np.array(pose)[:,:,3]==0]=0
    for flip in (False,True):
        b=a[:,::-1] if flip else a
        records.append(dict(fighter=n//4,frame=n%4,flipped=flip,offset=sprite_offset+len(fighter_pixels[n//4]),source=origins[n]))
        fighter_pixels[n//4].extend(pack(b));bounds.append(row_bounds(b))
        fighter_alternates[n//4].extend(pack(alt[:,::-1] if flip else alt))
# Keep the demonstrated walk cache, then append every observed source pose.
# Records are 12 bytes: u32 offset, u16 bytes, u16 source pose id,
# u8 padded width, u8 height, u8 fighter, u8 flipped (little endian).
library=[]
pixel_maps=[{} for _ in roster]
for fighter,name in enumerate(f.get('key',f['name'].lower()) for f in json.loads((ROOT/'assets/fighters.json').read_text())):
    enabled=os.environ.get('SFA2_FULL_ROSTER','0')=='1' or name not in ('gen','rose','sodom','rolento')
    for source in json.loads((ROOT/f'assets/resources/fighters/{name}/poses.json').read_text()):
        if enabled:
            im=Image.open(ROOT/f'assets/resources/fighters/{name}/pose-{source["id"]:03}.png').convert('RGBA')
            im=fighter_canvas(name,source['id'],im)
            w=math.ceil(im.width*160/256*1.25);h=math.ceil(im.height*HEIGHT/224*1.25)
            im=im.resize((w,h),Image.Resampling.NEAREST)
            a=indices(im);a[np.asarray(im)[:,:,3]==0]=0
            a=np.pad(a,((0,0),(0,w%2)))
            alt=indices(alternate(im,fighter));alt[np.asarray(im)[:,:,3]==0]=0
            alt=np.pad(alt,((0,0),(0,w%2)))
        else:
            # Stable pose IDs remain in the directory. Unavailable fighters
            # need only one transparent facing pair and one empty bounds pair,
            # rather than permanent row bounds and archived sprite banks.
            h=1;a=np.zeros((1,2),dtype=np.uint8);alt=a
        # The AVR descriptor stores one base address and reaches the mirrored
        # image by adding width*height/2. Deduplicate whole facing pairs:
        # sharing either image independently can break that adjacency (notably
        # when a recovery pose is the mirror of an earlier crouching pose).
        normal_pair=pack(a)+pack(a[:,::-1])
        alternate_pair=pack(alt)+pack(alt[:,::-1])
        key=(a.shape,normal_pair,alternate_pair)
        pair_offset=pixel_maps[fighter].get(key)
        if pair_offset is None:
            pair_offset=len(fighter_pixels[fighter]);pixel_maps[fighter][key]=pair_offset
            fighter_pixels[fighter].extend(normal_pair)
            fighter_alternates[fighter].extend(alternate_pair)
        for flip in (False,True):
            raw=pack(a[:,::-1] if flip else a)
            offset=pair_offset+int(flip)*len(raw)
            library.append(dict(fighter=fighter,pose=source['id'],flipped=flip,
                                width=a.shape[1],height=h,offset=sprite_offset+offset,bytes=len(raw),
                                source_frame=source['frame'],source_scenario=source['scenario'],omitted=not enabled))
            bounds.append(row_bounds(a[:,::-1] if flip else a))
alternate_delta=bank_bytes
for f,(normal,alt) in enumerate(zip(fighter_pixels,fighter_alternates)):
    assert len(normal)==len(alt)<=bank_bytes,(roster[f]['name'],len(normal))
    (OUT/f'fighter-{f}-normal.bin').write_bytes(normal)
    (OUT/f'fighter-{f}-alternate.bin').write_bytes(alt)
# Reference slot images. The staged loader skips these padded slots and loads
# the selected fighter banks from the disk archive when a fight is confirmed.
blob.extend(fighter_pixels[0]);blob.extend(bytes(bank_bytes-len(fighter_pixels[0])))
blob.extend(fighter_pixels[1]);blob.extend(bytes(bank_bytes-len(fighter_pixels[1])))
for record in records+library:record['alternate_offset']=record['offset']+alternate_delta
# Separate projectile palette 0 from the recorded quarter-circle-forward scene.
# Use a compact 24x16 effect, sharing the stage/fighter palette and SPI storage.
projectile_offset=len(blob)
projectile_art=json.loads((ROOT/'assets/projectile-art.json').read_text())
projectile_images=json.loads((ROOT/'assets/resources/projectile-images.json').read_text())
projectile_sources={};fighter_projectiles={}
for fighter in roster:
 source=fighter['projectile_source']
 if source not in projectile_sources:
  projectile_sources[source]=len(blob)
  for capture in projectile_art[source]:
   effect=resource_image('projectiles/'+projectile_images[capture]);assert effect.getbbox()
   effect=effect.crop(effect.getbbox()).resize((24,16),Image.Resampling.NEAREST)
   a=indices(effect);a[np.asarray(effect)[:,:,3]==0]=0
   if source==roster[0]['projectile_source']:
    from projectile_visibility import outline
    a=outline(a)
   blob.extend(pack(a));blob.extend(pack(a[:,::-1]))
 fighter_projectiles[fighter['name']]=projectile_sources[source]
sagat_projectile_offset=fighter_projectiles['Sagat']
names_offset=len(blob)
for panel in hud_templates:blob.extend(pack(panel))
directory_offset=len(blob)
# The AVR uses the linked 14-byte frame descriptors, not this research-only
# 12-byte pose inventory. Keep its JSON records for validation without loading
# a second, unused directory into permanent SPI RAM.
debug_directory=os.environ.get('SFA2_DEBUG_POSE_DIRECTORY','0')=='1'
if debug_directory:
    for r in library:
        blob.extend(struct.pack('<IHHBBBB',r['offset'],r['bytes'],r['pose'],r['width'],r['height'],r['fighter'],r['flipped']))
bounds_offset=len(blob)
bounds_indices=[]
if HEIGHT==128:
    # The renderer addresses the flipped bounds immediately after the normal
    # bounds. Deduplicate complete pairs so that this implicit offset is valid.
    shared_bounds={}
    for normal,flipped in zip(bounds[::2],bounds[1::2]):
        assert len(normal)==len(flipped)
        key=bytes(normal)+bytes(flipped)
        if key not in shared_bounds:
            shared_bounds[key]=(len(blob)-bounds_offset)//16;blob.extend(key)
        first=shared_bounds[key]
        bounds_indices.extend((first,first+len(normal)//16))
    assert max(bounds_indices)<65536
assert len(blob)<0x3d0000,'Assets must not overlap the two framebuffers in the final 64 KiB bank'
(OUT/'WALK.DAT').write_bytes(blob)
meta=dict(width=160,height=HEIGHT,world_width=400,sprite_width=32,sprite_height=SPRITE_HEIGHT,feet_y=FEET,
          hud_top=TOP,hud_bottom=BOTTOM,first_render_line=FIRST_RENDER_LINE if HEIGHT==128 else 36,visible_height=VISIBLE_HEIGHT if HEIGHT==128 else HEIGHT,hud_visible_lines=HUD_LINES,
          bg_offset=bg_offset,hud_offset=hud_offset,sprite_offset=sprite_offset,sprite_bytes=16*SPRITE_HEIGHT,
          asset_bytes=len(blob),palettes=palette.tolist(),sprites=records,
          pose_library=library,pose_directory_offset=directory_offset,pose_record_bytes=12 if debug_directory else 0,
          pose_directory_bytes=len(library)*12 if debug_directory else 0,
          row_bounds_offset=bounds_offset,row_bounds_bytes=len(blob)-bounds_offset if HEIGHT==128 else 0,row_bounds_indices=bounds_indices,
          library_unique_poses=len(library)//2,library_pixel_bytes=sum(r['bytes'] for r in library),
          library_note='All currently captured poses, not verified exhaustive ROM animation coverage. Walking sequence remains four poses per fighter.',
          palette_note='Shared 14 opaque colors, transparent index zero and one super-backdrop color; balanced enabled roster and stages.',
          animation_note='Four extracted walking poses; flipped copies walk the opposite direction. Automatic motion demo, not fighting-game logic.')
meta['stage_scroll']=STAGE
meta['alternate_graphics_delta']=alternate_delta
meta['alternate_graphics_bytes']=sum(map(len,fighter_alternates))
meta['fighter_bank_bytes']=bank_bytes
meta['fighter_bank_sizes']=list(map(len,fighter_pixels))
meta['fighter_projectiles']=fighter_projectiles
meta['projectile_art']=projectile_art
meta['projectile_outline']=True
meta['sagat_projectile_offset']=sagat_projectile_offset
meta['names_offset']=names_offset
meta['hud_template_bytes']=1280
meta['hud_templates_per_fighter']=True
meta['hud_colors']=hud_colors
meta['projectile']=dict(offset=projectile_offset,width=24,height=16,bytes=192,
    source='build/ryu/005432',palette=0,frames=2,frame_stride=384,note='Each animation image has normal and mirrored copies; Dan currently duplicates its sole captured image.')
rates=[scroll_rate(y) for y in range(HEIGHT)]
prefix=next((i for i,v in enumerate(rates) if v!=rates[0]),HEIGHT)
(OUT/'stage_scroll.h').write_text('#define WALK_FLOOR_START '+str(STAGE['floor_start_line'] if STAGE else HEIGHT)+'\n#define WALK_SCROLL_RATES {'+','.join(map(str,rates))+'}\n#define WALK_SCROLL_PREFIX '+str(prefix)+'\n#define WALK_SCROLL_CONSTANT '+str(rates[0])+'\n#define WALK_SCROLL_TAIL {'+','.join(map(str,rates[prefix:] or [rates[0]]))+'}\n')
(OUT/'assets.json').write_text(json.dumps(meta,indent=2))
hud_defines+=f'#define ALTERNATE_GRAPHICS_DELTA {alternate_delta}UL\n#define NAMES_OFFSET {names_offset}UL\n#define PROJECTILE_SAGAT_OFFSET {sagat_projectile_offset}UL\n#define PROJECTILE_OFFSET {projectile_offset}UL\n#define PROJECTILE_WIDTH 24\n#define PROJECTILE_HEIGHT 16\n'
(OUT/'assets.h').write_text(hud_defines+f'#define WALK_ASSET_BYTES {len(blob)}UL\n#define WALK_BG_OFFSET {bg_offset}UL\n#define WALK_HUD_OFFSET {hud_offset}UL\n#define WALK_SPRITE_OFFSET {sprite_offset}UL\n#define WALK_POSE_BYTES {16*SPRITE_HEIGHT}\n#define WALK_BOUNDS_OFFSET {bounds_offset}UL\n#define WALK_HEIGHT {HEIGHT}\n#define WALK_TOP {TOP}\n#define WALK_BOTTOM {BOTTOM}\n#define WALK_FEET {FEET}\n#define WALK_SPRITE_HEIGHT {SPRITE_HEIGHT}\n#define WALK_STAGE_BYTES {200*HEIGHT}\n#define WALK_FRAMEBUFFER_BANK 63\n#define WALK_DIRECTORY_OFFSET {directory_offset}UL\n#define WALK_LIBRARY_RECORDS {len(library)}\n')
preview=Image.fromarray(rgb(palette[world[:,120:280]]))
preview.paste(Image.fromarray(rgb(palette[ui[:TOP]])),(0,0));preview.paste(Image.fromarray(rgb(palette[ui[BOTTOM:]])),(0,BOTTOM))
for n,x in ((0,8),(4,112)):
    a=indices(poses[n]);alpha=np.array(poses[n])[:,:,3];a[alpha==0]=0
    if n==4:a=a[:,::-1];alpha=alpha[:,::-1]
    im=Image.fromarray(np.dstack((rgb(palette[a]),alpha)))
    preview.paste(im,(x,FEET-SPRITE_HEIGHT),im)
scaled=preview.resize((640,HEIGHT*5//2),Image.Resampling.NEAREST)
preview=Image.new('RGB',(640,480));preview.paste(scaled,(0,(480-scaled.height)//2))
preview.save(OUT/'palette-preview.png')
print(json.dumps(dict(asset_bytes=len(blob),opaque_colors=len(colors),library_unique_poses=len(library)//2,library_images=len(library),library_pixel_bytes=sum(r['bytes'] for r in library),sources=origins),indent=2))


