"""Fit all eleven supplied MK3 arenas to the reused MK two-plane SPI ABI."""
import hashlib,json
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
from psx_assets import Disc
from psx_backgrounds import Arena,STAGES,rgba_palette
from source_world import export_limits
from source_arena_effects import recover as recover_effect,image as effect_image

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/actors'


def pack(pixels):return ((pixels[:,::2]<<4)|pixels[:,1::2]).astype(np.uint8).tobytes()


def fit(image,ground):
    a=np.asarray(image).copy();a[240:]=a[239]
    return np.asarray(Image.fromarray(a).transform((256,128),Image.Transform.AFFINE,
        (2,0,0,0,1.5,ground-114*1.5),Image.Resampling.NEAREST))


# Slots each stage re-tunes: the neutral greys and browns (and so the oil
# spray, slot 13). Blood reds, HUD white/yellow, costume blue/green, skin
# tones and black stay shared, so fighters and the HUD look the same on
# every stage.
TUNED=(5,6,8,9,13,14)


def dac_rgb(p):
    p=np.asarray(p);return np.stack(((p&7)*255//7,((p>>3)&7)*255//7,(p>>6)*85),-1).astype(float)


def lab(c):
    c=np.asarray(c,float)/255;c=np.where(c>0.04045,((c+0.055)/1.055)**2.4,c/12.92)
    xyz=c@np.array([[0.4124,0.2126,0.0193],[0.3576,0.7152,0.1192],[0.1805,0.0722,0.9505]])/np.array([0.9505,1,1.089])
    f=np.where(xyz>0.008856,np.cbrt(xyz),7.787*xyz+16/116)
    return np.stack((116*f[...,1]-16,500*(f[...,0]-f[...,1]),200*(f[...,1]-f[...,2])),-1)


DAC=np.arange(256);DAC_LAB=lab(dac_rgb(DAC))


def nearest_lab(pixels_lab,colors):
    """Index (1-15) of the perceptually nearest picture colour."""
    d=((pixels_lab[:,None,:]-lab(colors[1:])[None])**2).sum(-1);return d.argmin(-1)+1


def stage_planes(arena,effect,phase=0,owners=None):
    """The far (sky and back planes) and near (floor and front) pictures of
    one animation phase; owners, if given, records each pixel's native plane."""
    native=arena.layers({effect['plane']:effect_image(arena,effect,phase)} if effect else None)
    split=next((j for j,(p,_) in enumerate(native) if p=='floor'),len(native)-1)
    sky=tuple(rgba_palette([arena.sky])[0]);far=Image.new('RGBA',(512,272),sky[:3]+(255,));near=Image.new('RGBA',far.size)
    for j,(plane,image) in enumerate(native):
        group=int(j>=split);(near if group else far).alpha_composite(image)
        if owners is not None:owners[group][np.asarray(image)[:,:,3]!=0]=8 if plane=='floor' else arena.draw_world[plane]
    return far,near


def stage_palette(shared,pixels,fighters):
    """The shared palette with its TUNED slots fitted to one stage: k-means in
    which each fighter pixel stays in the slot it was drawn with (weighted to
    four times the stage's pixels) and stage pixels go to their nearest slot."""
    weight=4*len(pixels)/max(1,np.sum(fighters['count'][1:]))
    colors=dac_rgb(shared);palette=list(shared);px_lab=lab(pixels)
    for _ in range(12):
        index=nearest_lab(px_lab,colors)
        for k in TUNED:
            mine=pixels[index==k];n=weight*fighters['count'][k]+len(mine)
            if not n:continue
            mean=(weight*fighters['sum'][k]+mine.sum(0))/n
            palette[k]=int(DAC[((DAC_LAB-lab(mean))**2).sum(-1).argmin()]);colors[k]=dac_rgb(palette[k])
    return palette


def main():
    disc=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')));exe=disc.get('MK3.EXE')
    shared=list((OUT/'MK.DAT').read_bytes()[:16])
    fighters={k:np.array(v) for k,v in json.loads((OUT/'fighter_slots.json').read_text()).items()}
    # Quantize all 24-bit colors through one small RGB555 lookup, perceptually
    # nearest in the stage's own palette. No dithering or noise.
    rgb555=rgba_palette(np.arange(32768))[:,:3].astype(int);rgb555_lab=lab(rgb555)
    def rgb555_key(rgb):
        rgb=rgb.astype(np.uint16)
        return ((rgb[...,0]*31+127)//255)|(((rgb[...,1]*31+127)//255)<<5)|(((rgb[...,2]*31+127)//255)<<10)
    def quantize(a):
        out=lookup[rgb555_key(a[:,:,:3])];out[a[:,:,3]==0]=0;return out
    blob=bytearray();records=[];runs=[];run_offsets=[];previews=[];arenas=[];palettes=[]
    for i,(key,name,_) in enumerate(STAGES):
        arena=Arena(disc,exe,i);arenas.append(arena);effect=recover_effect(arena)
        # Fit this stage's palette to its first picture, as the camera shows it.
        far,near=[fit(image,arena.ground) for image in stage_planes(arena,effect)]
        shown=np.where(near[:,:,3:]!=0,near,far)[15:126,48:208]
        palette=stage_palette(shared,rgb555[rgb555_key(shown[shown[:,:,3]!=0][:,:3])].astype(float),fighters)
        palettes.append(palette);colors=dac_rgb(palette)
        lookup=nearest_lab(rgb555_lab,colors).astype(np.uint8)
        variants=[[],[]];owner=None
        for phase in range(effect['count'] if effect else 1):
            owners=[np.full((272,512),-1,np.int16),np.full((272,512),-1,np.int16)]
            for layer,image in enumerate(stage_planes(arena,effect,phase,owners)):
                pixels=quantize(fit(image,arena.ground))
                if phase:
                    # Match the compositor's protected HUD/border rows.
                    pixels[:15]=variants[layer][0][:15];pixels[126:]=variants[layer][0][126:]
                variants[layer].append(pixels)
            if not phase:owner=owners
        layers=[v[0] for v in variants]
        rates=[]
        for owners in owner:
            owners[240:]=owners[239]
            reduced=np.asarray(Image.fromarray(owners.astype(np.int32)).transform((256,128),Image.Transform.AFFINE,
                (2,0,0,0,1.5,arena.ground-171),Image.Resampling.NEAREST))
            row=[]
            for y in range(128):
                used=reduced[y][reduced[y]>=0]
                plane=int(np.bincount(used).argmax()) if len(used) else -1
                # The inherited 256-pixel plane has 96 pixels of camera
                # margin. Collapse overlapping native planes to the dominant
                # row speed, and cap foreground speeds at the floor's rate.
                rate=0 if plane<0 else min(4,max(0,round(arena.scroll[plane]/arena.scroll[8]*4)))
                row.append(rate)
            rates.append(row)
        info=[]
        for y in range(128):
            empty=not any(np.any(v[y]) for v in variants[1]);opaque=all(np.all(v[y]!=0) for v in variants[1])
            mode=1 if empty else 2 if opaque else 0
            if not mode and rates[0][y]==rates[1][y]:
                for phase in range(len(variants[0])):
                    variants[0][phase][y]=np.where(variants[1][phase][y],variants[1][phase][y],variants[0][phase][y])
                mode=1
            info.append(mode*256+rates[1][y]*16+rates[0][y])
        run_offsets.append(len(runs));start=0
        while start<128:
            end=start+1
            while end<128 and info[end]==info[start]:end+=1
            runs.append((end,info[start]));start=end
        disk=len(blob)
        for layer in layers:blob.extend(pack(layer))
        # The stage's palette follows its two planes, at MK_WORLD_PALETTE.
        assert len(blob)-disk==32768;blob.extend(bytes(palette))
        layer_records=[]
        for layer in range(2):
            record=dict(base=layer*16384,animation=0,frame_bytes=0,top=0,bottom=0,rate=1,count=1,phase_at_entry=0)
            changed=np.zeros(128,bool)
            for pixels in variants[layer][1:]:changed|=np.any(pixels!=layers[layer],axis=1)
            # An opaque near plane hides any changes in the far plane.
            if not layer:changed &= np.asarray(info)//256!=2
            if changed.any():
                top=int(np.flatnonzero(changed)[0]);bottom=int(np.flatnonzero(changed)[-1])+1
                record.update(animation=len(blob)-disk,frame_bytes=(bottom-top)*128,top=top,bottom=bottom,
                    rate=effect['rate'],count=effect['count'],phase_at_entry=effect['phase_at_entry'])
                for pixels in variants[layer]:blob.extend(pack(pixels[top:bottom]))
            layer_records.append(record)
        assert len(blob)-disk<=65536,(key,'animated stage exceeds one SPI page')
        if effect:
            preview_frames=[]
            for phase in range(effect['count']):
                image=Image.fromarray(colors[np.where(variants[1][phase],variants[1][phase],variants[0][phase])].astype(np.uint8))
                preview_frames.append(image.crop((48,0,208,128)).resize((640,512),Image.Resampling.NEAREST))
            preview_frames[0].save(OUT/(key+'-animation.gif'),save_all=True,append_images=preview_frames[1:],duration=round(effect['rate']*1000/60),loop=0)
        p=np.where(layers[1],layers[1],layers[0]);preview=Image.fromarray(colors[p].astype(np.uint8))
        preview.save(OUT/(key+'-world.png'));previews.append(preview.crop((48,0,208,128)))
        arena.image().crop((96,0,416,240)).save(OUT/(key+'-ps1.png'))
        records.append(dict(name=key,title=name,native_id=i,disk=disk,bytes=len(blob)-disk,ground=arena.ground,
            module=hex(arena.start+0x80197770),overlay=arena.overlay_name,overlay_sha256=arena.sha256,
            textures=arena.art_name,texture_sha256=arena.art_sha256,page_decoded_prefix_bytes=arena.page_lengths,
            display_order=arena.order,native_scroll_16_16=arena.scroll,scroll_indices=rates,row_info=info,
            effect=None if not effect else {k:v for k,v in effect.items() if k not in ('images','origins')},layers=layer_records))
    limits=export_limits(OUT,arenas)
    for r,limit in zip(records,limits):r['physics']=limit
    (OUT/'WORLD.DAT').write_bytes(blob)
    # Place the resident stage just below framebuffer61. Reserve its entire
    # sector-rounded load, so a larger full-line-rate audio bank can use the
    # formerly idle gap without changing any stage pixels or music duration.
    slot=61*65536-((max(r['bytes'] for r in records)+511)//512)*512
    assert slot%512==0 and slot+max(r['bytes'] for r in records)<=61*65536
    header=['/* Native PS1 arena pixels in the unchanged MK SPI plane layout. */',
        f'#define MK_WORLD_BYTES {len(blob)}UL',f'#define MK_WORLD_SLOT {slot}UL',f'#define MK_WORLD_SLOT_BYTES {max(r["bytes"] for r in records)}UL',f'#define MK_WORLD_STAGES {len(records)}',
        '#define MK_WORLD_PERIOD 120','typedef struct {u16 base,animation,bytes;u8 top,bottom,rate,count;} MkWorldLayer;']
    # Stages are stored back to back: a stage's size is the next offset less its own.
    assert all(a['disk']+a['bytes']==b['disk'] for a,b in zip(records,records[1:]))
    header.append('static const u32 mk_world_offsets[MK_WORLD_STAGES+1] PROGMEM={'+','.join(str(r['disk'])+'UL' for r in records)+f',{len(blob)}UL}};')
    # Stage descriptors share the resident graphics bank with combat records.
    import struct,re
    bank=bytearray((OUT/'MK.DAT').read_bytes());layer_address=len(bank)
    for r in records:
        for d in r['layers']:bank.extend(struct.pack('<3H4B',d['base'],d['animation'],d['frame_bytes'],d['top'],d['bottom'],d['rate'],d['count']))
    run_address=len(bank)
    bank.extend(b''.join(struct.pack('<BH',*r) for r in runs))
    (OUT/'MK.DAT').write_bytes(bank)
    assets=OUT/'assets.h';assets.write_text(re.sub(r'(#define MK_ASSET_BYTES )\d+UL',r'\g<1>'+str(len(bank))+'UL',assets.read_text()))
    header.append(f'#define MK_WORLD_LAYERS {layer_address}UL')
    header.append(f'#define MK_WORLD_PALETTE {slot+32768}UL')
    (OUT/'world_assets.h').write_text('\n'.join(header)+'\n')
    (OUT/'scroll_runs.h').write_text('typedef struct __attribute__((packed)){u8 end;u16 info;} MkWorldRun;\n'
        +'static const u16 mk_world_run_offsets[MK_WORLD_STAGES] PROGMEM={'+','.join(map(str,run_offsets))+'};\n'
        +f'#define MK_WORLD_RUNS {run_address}UL\n')
    report=dict(bytes=len(blob),slot=slot,width=256,height=128,initial_camera=48,animation_period_fields=120,stages=records,palettes=palettes,
        source='Supplied SCUS_94201 PS1 MK3 disc, decoded using UMK3 MKBKGD/MKOBJ/MKINIT formats',
        executable_sha256=hashlib.sha256(exe).hexdigest(),run_count=len(runs),
        adaptations=['Each stage tunes six neutral slots of the shared 16-color palette (fighters keep their slots near their art); 2:1 horizontal and 1.5:1 vertical scaling; native ground aligned to y=114.',
            'Eight native planes collapse to two SPI planes; overlapping row speeds use dominant visible plane, capped at floor speed.',
            'Rooftop fire: eight frames at five fields; Temple wall torches: six frames at four fields, following native scripts. Other arena effects remain unfinished.',
            'Animation uses a stage-local 120-field simulation clock and the inherited SPI strips; protected HUD/border rows remain static.',
            'Final native display row extends into Uzebox bottom overscan. UMK3-exclusive stages are absent from the supplied MK3 disc.'])
    (OUT/'world.json').write_text(json.dumps(report,indent=2)+'\n')
    sheet=Image.new('RGB',(160*4,148*3))
    draw=ImageDraw.Draw(sheet)
    for i,(preview,record) in enumerate(zip(previews,records)):
        x=i%4*160;y=i//4*148;sheet.paste(preview,(x,y+20));draw.text((x+4,y+4),record['title'],fill='white')
    sheet.resize((1280,888),Image.Resampling.NEAREST).save(OUT/'arenas-contact-sheet.png')
    print(f'Exported {len(records)} PS1 arenas: {len(blob)} bytes, {len(runs)} row runs')


if __name__=='__main__':main()
