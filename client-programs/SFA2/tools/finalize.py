"""Write verified span assets, a rendering-budget model, and an HTML report."""
import base64,html,json,math,struct
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/extracted'
measure=json.loads((OUT/'measurements.json').read_text());banks=json.loads((OUT/'rom-bank-measurements.json').read_text());pal=json.loads((OUT/'palette-budget.json').read_text())
poses={}
roundtrips=0
for name in ('ryu','ken'):
    folder=OUT/name;ps=json.loads((folder/'poses.json').read_text());poses[name]=ps
    for stale in list(folder.glob('pose-*.png'))+list(folder.glob('pose-*.4bpp'))+list(folder.glob('pose-*.spans')):
        if int(stale.stem.split('-')[1])>=len(ps):stale.unlink()
    tile_pool=(folder/'tiles.4bpp').read_bytes()
    for r in ps:
        raw=(folder/f'pose-{r["id"]:03}.4bpp').read_bytes();a=np.frombuffer(raw,dtype=np.uint8);a=np.stack((a>>4,a&15),axis=1).ravel()[:r['width']*r['height']].reshape(r['height'],r['width'])
        payload=bytearray();offsets=[];restored=np.zeros_like(a)
        for y,row in enumerate(a):
            offsets.append(len(payload));xs=np.where(row!=0)[0]
            if len(xs):
                for run in np.split(xs,np.where(np.diff(xs)>1)[0]+1):
                    x=int(run[0]);values=row[run];n=len(values);payload+=bytes((x,n))
                    if n%2:values=np.r_[values,0]
                    payload+=bytes((values[::2]<<4)|values[1::2])
        offsets.append(len(payload));encoded=struct.pack('<'+'H'*len(offsets),*offsets)+payload
        assert len(encoded)==r['span_bytes']
        (folder/f'pose-{r["id"]:03}.spans').write_bytes(encoded)
        for y in range(r['height']):
            pos=offsets[y]
            while pos<offsets[y+1]:
                x,n=payload[pos:pos+2];pos+=2;b=np.frombuffer(payload[pos:pos+(n+1)//2],dtype=np.uint8);pos+=(n+1)//2
                restored[y,x:x+n]=np.stack((b>>4,b&15),axis=1).ravel()[:n]
        assert np.array_equal(a,restored)
        th=(r['height']+7)//8;tw=(r['width']+7)//8;tiled=np.zeros((th*8,tw*8),dtype=np.uint8)
        for i,t in enumerate(r['tile_ids']):
            b=np.frombuffer(tile_pool[t*32:t*32+32],dtype=np.uint8);tiled[(i//tw)*8:(i//tw+1)*8,(i%tw)*8:(i%tw+1)*8]=np.stack((b>>4,b&15),axis=1).reshape(8,8)
        assert np.array_equal(a,tiled[:r['height'],:r['width']]);roundtrips+=1

clock=28636360;blank_cycles=(262-192)*1820;models=[]
for width in (240,192,160):
    sprite_bytes=sum(max(math.ceil(math.ceil(r['width']*width/256)*math.ceil(r['height']*192/224)/2) for r in poses[n]) for n in poses)
    traffic=3*sprite_bytes
    models.append(dict(width=width,height=192,scaling='nearest-neighbor dimensions relative to 256x224; budget only, not an aspect-ratio decision',max_pair_bbox_bytes=sprite_bytes,new_boxes_read_sprite_read_background_write_bytes=traffic,wire_floor_ms=traffic*16/clock*1000,current_bulk_loop_ms=traffic*18/clock*1000,disjoint_old_and_new_boxes_wire_floor_ms=5*sprite_bytes*16/clock*1000,framebuffer_bytes=width*192//2))
native=sum(measure[n]['max_bbox_bytes'] for n in poses)
budget=dict(cpu_hz=clock,spi_bit_hz=clock/2,spi_wire_cycles_per_byte=16,existing_bulk_loop_cycles_per_byte=18,spi_ram_bytes=4*1024*1024,blank_192_lines_cycles_upper_bound=blank_cycles,blank_192_lines_ms_upper_bound=blank_cycles/clock*1000,native_pair_bbox_bytes=native,native_new_boxes_wire_ms=3*native*16/clock*1000,native_disjoint_old_new_wire_ms=5*native*16/clock*1000,profiles=models,notes=['Analytical traffic lower bounds, not measured AVR renderer performance.','Per-fighter maxima may occur on different frames; the pair is a conservative sum.','Bounds exclude command/address bytes, row padding, unpacking, blending, audio, sync and game logic.','New-box model reads packed sprite and background and writes the composed result; old-box restoration is additional.','192-line blank interval is an upper bound; no general main-loop time is assumed inside the raster.','Single-bit SPI and compatible three-byte addressing assumed per user; no extra bank-switch cost.'],verified_pose_roundtrips=roundtrips)
(OUT/'rendering-budget.json').write_text(json.dumps(budget,indent=2))

preview=Image.new('RGB',(960,540),(26,31,40));d=ImageDraw.Draw(preview)
ref=Image.open(OUT/'stage/reference.png').convert('RGB').resize((512,448),Image.Resampling.NEAREST);preview.paste(ref,(16,40));d.text((16,16),'Extracted SNES stage and fighters - native pixels',fill='white')
for row,name in enumerate(('ryu','ken')):
    d.text((550,40+row*220),name.upper(),fill='white')
    ps=poses[name];chosen=[]
    for scenario in (0,3,6,12,20,26):
        options=[r for r in ps if r['scenario']==scenario]
        if options:chosen.append(max(options,key=lambda r:r['width']*r['height']))
    for i,r in enumerate(chosen[:6]):
        im=Image.open(OUT/name/f'pose-{r["id"]:03}.png');im.thumbnail((64,100));x=548+(i%6)*66;y=68+row*220;preview.paste(im,(x,y+110-im.height),im)
    d.text((550,187+row*220),f'{len(ps)} observed poses; complete main tile pool exported',fill='#b6c9dc')
d.text((16,510),'Main Ryu + Ken graphics pool: 209,280 bytes shared | 4 MiB SPI RAM assumed',fill='#b6c9dc');preview.save(OUT/'preview.png')

def embed(path):return 'data:image/png;base64,'+base64.b64encode(path.read_bytes()).decode()
def table(headers,rows):return '<table><tr>'+''.join('<th>'+html.escape(str(h))+'</th>' for h in headers)+'</tr>'+''.join('<tr>'+''.join('<td>'+html.escape(str(v))+'</td>' for v in row)+'</tr>' for row in rows)+'</table>'
report='''<!doctype html><meta charset="utf-8"><title>SFA2 extraction and rendering budget</title><style>body{max-width:1040px;margin:40px auto;background:#111824;color:#e4edf7;font:16px/1.6 system-ui;padding:0 24px}h1,h2{line-height:1.2}h2{margin-top:38px}img{max-width:100%;image-rendering:pixelated}table{border-collapse:collapse;width:100%;font-variant-numeric:tabular-nums}td,th{text-align:left;padding:10px;border-bottom:1px solid #344457}th{color:#9cc9f4}code{color:#b5d9ff}.note{color:#b6c9dc}a{color:#9cc9f4}</style><h1>Street Fighter Alpha 2: extracted assets and budget</h1><p>ROM-derived measurements for a native Uzebox adaptation. Assumption: 4 MiB SPI RAM, compatible single-bit SPI protocol, 28.63636 MHz AVR. No video mode selected.</p>'''
report+=f'<img src="{embed(OUT/"preview.png")}">'
report+='<h2>Storage: capacity is comfortable</h2><p>The complete main graphics-transfer tables contain 174 Ryu frame-map entries and 176 Ken entries. These are graphics mappings, not counts of moves. Shared streams reduce the combined uncompressed pool to 209,280 bytes; exact source-tile deduplication reduces it to 195,392 bytes, excluding reference tables.</p>'
report+=table(['Main graphics pool','Ryu','Ken'],[['Transfer records',135,133],['Unique streams',121,124],['Uncompressed bytes',167520,173184],['Mapping + transfer bytes',984,974]])
report+='<p>The extracted stage snapshot has two 512×256 background maps and a 256×256 HUD map: 27,152 bytes of deduplicated tile art, 10,240 map bytes and 512 palette bytes. Together with the shared fighter pool and 1,958 bytes of fighter mapping/transfer records, this is 249,142 bytes (5.94% of 4 MiB), excluding assembly/animation logic, additional effects, stage animation, audio, and runtime buffers.</p>'
report+='<h2>Observed animation geometry</h2>'
report+=table(['Measurement','Ryu','Ken'],[[label,measure['ryu'][key],measure['ken'][key]] for label,key in [('Captured frames','observed_frames'),('Unique visible poses / palette variants','unique_poses'),('Cropped 4bpp pose bytes','raw_pose_bytes'),('Row-span pose bytes','span_pose_bytes'),('Maximum width','max_width'),('Maximum height','max_height'),('Maximum opaque pixels','max_opaque'),('Maximum opaque pixels in one row','max_row_opaque'),('Largest packed bounding box, bytes','max_bbox_bytes')]])
report+='<p class="note">50 scripted 150-frame scenarios per fighter, restored from one fight state. Inputs include normals, crouching, jumps, movement and special motions. CPU interactions also produce hit poses. This is observed coverage, not a complete moveset or a proof of the absolute worst case; supers, victory/KO coverage, alternate costumes, separate effects and full stage animation remain unverified. Maximum width and height need not occur in the same pose. Captures can contain clipped poses.</p>'
report+='<h2>Palette requirements</h2><p>Each default fighter uses 13 RGB332 colors after nearest-level conversion; together they require 22. Stage layers plus HUD use 38, and the union with both default fighters is 53. This is a union over the captured maps and palettes, not necessarily all visible in a single scanline. RGB332 already reduces the SNES colors.</p><p>568 cells in BG1 and 128 in BG2 exceed four RGB332 colors per 8×8 cell (counting the layer’s transparent index as its backdrop color). Gauntlet’s 2bpp background therefore needs additional quantization. A single global 16-color palette also needs reduction or a new palette-selection mechanism. Fighter overlap is an explicit palette-selection case.</p>'
report+='<h2>Rendering budget: bandwidth remains limiting</h2><p>SPI wire time is at least 16 AVR cycles per byte. The existing bulk read/write loops use 18 cycles per byte in steady state. A 192-line raster leaves at most '+f'{budget["blank_192_lines_ms_upper_bound"]:.3f}'+' ms outside those lines, before sync, audio and game work. At native sprite sizes, reading two maximum packed bounding boxes, reading their background, and writing the composed boxes takes at least '+f'{budget["native_new_boxes_wire_ms"]:.3f}'+' ms. Restoring disjoint old boxes raises that bound to '+f'{budget["native_disjoint_old_new_wire_ms"]:.3f}'+' ms.</p>'
report+=table(['Budget profile','Two sprite boxes','New-box wire floor','Existing bulk loops','Old + new wire floor'],[[f'{r["width"]}×192',f'{r["max_pair_bbox_bytes"]:,} B',f'{r["wire_floor_ms"]:.3f} ms',f'{r["current_bulk_loop_ms"]:.3f} ms',f'{r["disjoint_old_and_new_boxes_wire_floor_ms"]:.3f} ms'] for r in models])
report+='<p class="note">Profiles scale sprite dimensions from 256×224 for budgeting only. No aspect ratio or visual quality decision is implied. These are analytical lower bounds for a specific packed framebuffer-composition design, not measured renderer timings or a universal impossibility result. They exclude commands, row padding, pixel processing, overlap logic and audio. Cached backgrounds, opaque spans, prepared phases, or a band renderer change the traffic model.</p><p>The next implementation test should compare a span/band compositor with a dirty-region framebuffer compositor using these exact assets, both fighters overlapping and moving, and audio enabled. The 4 MiB capacity allows decoded assets and prepared variants; it does not raise SPI throughput.</p>'
report+='<h2>Verification and provenance</h2><p>All 2,815 mapped S-DD1 streams (5,012,738 bytes) match an independent Snes9x 1.63 decode byte-for-byte. Graphics are captured at the start of the visible frame and checked against rendered output; eight selected unoccluded fighter samples match every opaque pixel within RGB555/RGB565 conversion tolerance. Every exported pose span and tile-map representation round-trips exactly.</p><p>Source ROM SHA-256: <code>910a29f834199c63c22beddc749baba746da9922196a553255deade59f4fc127</code>. The source ROM was not modified.</p><p>Tools: <a href="https://github.com/gufranco/snes-street-fighter-alpha-2-nochip">SFA2 stream map / Python decoder</a> and <a href="https://github.com/snes9xgit/snes9x/tree/1.63">Snes9x 1.63</a>. Local scripts, raw capture evidence, machine-readable measurements, and asset pools accompany this report.</p>'
report+='<h2>Extracted stage layers</h2>'+''.join(f'<p>BG{i}</p><img src="{embed(OUT/"stage"/f"bg{i}.png")}">' for i in (1,2))
report+='<h2>Observed Ryu poses</h2>'+f'<img src="{embed(OUT/"ryu/contact-sheet.png")}"><h2>Observed Ken poses</h2><img src="{embed(OUT/"ken/contact-sheet.png")}">'
(OUT/'report.html').write_text(report,encoding='utf-8')
print(json.dumps(budget,indent=2))
