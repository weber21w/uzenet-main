"""Actual scaled-pose caches and linked AVR opaque-span timing experiment.

Uses the sibling SpiRamTiles instruction model without changing it. This is
an isolated compositor probe, not validation of a complete raster kernel.
"""
import base64, json, math, struct, subprocess, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/renderer-probe'
OUT.mkdir(parents=True,exist_ok=True)
ASSETS=ROOT/'build/extracted'
TOOLCHAIN=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
sys.path.insert(0,str(ROOT.parent/'SpiRamTiles/tools'))
import test_scanout

def run_tool(name,*args):
    return subprocess.check_output([str(TOOLCHAIN/name),*map(str,args)],text=True)

run_tool('avr-gcc.exe','-mmcu=atmega644','-nostdlib','-Wl,-e,span_blit',ROOT/'tools/span_blit.S','-o',OUT/'span_blit.elf')
(OUT/'span_blit.lss').write_text(run_tool('avr-objdump.exe','-d',OUT/'span_blit.elf'))
# Redirect the model's artifact lookup only in this Python process.
test_scanout.artifact=lambda profile,suffix:OUT/('span_blit'+suffix)

def packed(a):
    a=np.asarray(a,dtype=np.uint8).ravel()
    if len(a)%2:a=np.r_[a,0]
    return bytes((a[::2]<<4)|a[1::2])

def avr_blit(values):
    cpu=test_scanout.AVR('probe')
    data=packed(values);cpu.mem[0x200:0x200+len(data)]=data
    palette=bytes(0 if i==1 else (i*17+3)&255 for i in range(16))
    cpu.mem[0x100:0x110]=palette
    cpu.setword(26,0x200);cpu.setword(28,0x400);cpu.setword(30,0x100);cpu.r[20]=len(values)
    cpu.run(0,-1)
    assert bytes(cpu.mem[0x400:0x400+len(values)])==bytes(palette[int(i)] for i in values)
    assert cpu.word(26)==0x200+math.ceil(len(values)/2)
    assert cpu.word(28)==0x400+len(values)
    # Model returns at top-level RET before adding RET cost. Include CALL too.
    return cpu.cycles+4+4

timings={n:avr_blit([(i*7)%15+1 for i in range(n)]) for n in range(1,161)}

def spans(a):
    rows=[]
    for row in a:
        xs=np.flatnonzero(row)
        rows.append([] if not len(xs) else [(int(run[0]),row[run].copy()) for run in np.split(xs,np.flatnonzero(np.diff(xs)>1)+1)])
    return rows

def encode_cache(a,palette,direct):
    data=bytearray();offsets=[]
    for row in spans(a):
        offsets.append(len(data))
        for x,values in row:
            data.extend((x,len(values)))
            data.extend(bytes(palette[values]) if direct else packed(values))
    offsets.append(len(data))
    result=struct.pack('<'+'H'*len(offsets),*offsets)+data
    decoded=np.zeros_like(a);mask=np.zeros_like(a,dtype=bool)
    for y in range(a.shape[0]):
        pos=offsets[y]
        while pos<offsets[y+1]:
            x,n=data[pos:pos+2];pos+=2;size=n if direct else (n+1)//2
            raw=np.frombuffer(bytes(data[pos:pos+size]),dtype=np.uint8);pos+=size
            values=raw if direct else np.stack((raw>>4,raw&15),axis=1).ravel()[:n]
            decoded[y,x:x+n]=values;mask[y,x:x+n]=True
    assert np.array_equal(mask,a!=0)
    assert np.array_equal(decoded[mask],(palette[a] if direct else a)[mask])
    return result

def rgb332(p):
    p=np.asarray(p,dtype=np.uint16)
    return ((p[:,0]*7+127)//255 | ((p[:,1]*7+127)//255)<<3 | ((p[:,2]*3+127)//255)<<6).astype(np.uint8)

def decode332(a):
    a=np.asarray(a,dtype=np.uint16)
    return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,((a>>6)&3)*255//3),axis=-1).astype(np.uint8)

def pose(name,r,width):
    raw=np.frombuffer((ASSETS/name/f'pose-{r["id"]:03}.4bpp').read_bytes(),dtype=np.uint8)
    a=np.stack((raw>>4,raw&15),axis=1).ravel()[:r['width']*r['height']].reshape(r['height'],r['width'])
    w=math.ceil(r['width']*width/256);h=math.ceil(r['height']*192/224)
    a=np.array(Image.fromarray(a).resize((w,h),Image.Resampling.NEAREST))
    rows=spans(a);nr=sum(map(len,rows));opaque=int(np.count_nonzero(a))
    row_cycles=[sum(timings[len(v)] for _,v in row) for row in rows]
    # Maximum intersection with any eight consecutive source rows, including
    # both ends. This bounds any screen-aligned eight-line band at any y offset.
    row_bytes=[sum(2+len(v) for _,v in row) for row in rows]
    band=max(sum(row_bytes[y:y+8])+18 for y in range(len(rows)))
    return dict(id=r['id'],a=a,palette=rgb332(r['palette']),rows=rows,width=w,height=h,
                opaque=opaque,runs=nr,
                packed_cache=2*(h+1)+2*nr+sum((len(v)+1)//2 for row in rows for _,v in row),
                rgb332_cache=2*(h+1)+2*nr+opaque,
                rgb332_band8_cache=band,
                blit_cycles=sum(row_cycles),max_row_blit_cycles=max(row_cycles,default=0),
                max_row_opaque=max(map(np.count_nonzero,a)),max_row_runs=max(map(len,rows)))

def compose_span(canvas,p,x,y,flip=False):
    # Horizontal reversal is baked into the span cache, not paid during scanout.
    a=p['a'][:,::-1] if flip else p['a']
    for ry,row in enumerate(spans(a)):
        yy=y+ry
        if not 0<=yy<canvas.shape[0]:continue
        for rx,values in row:
            left=max(0,x+rx);right=min(canvas.shape[1],x+rx+len(values))
            if left<right:canvas[yy,left:right]=p['palette'][values[left-x-rx:right-x-rx]]

def compose_reference(canvas,p,x,y,flip=False):
    a=p['a'][:,::-1] if flip else p['a']
    for ry,rx in np.argwhere(a):
        if 0<=y+ry<canvas.shape[0] and 0<=x+rx<canvas.shape[1]:canvas[y+ry,x+rx]=p['palette'][a[ry,rx]]

profiles=[];checks=0;previews=[]
metadata={n:json.loads((ASSETS/n/'poses.json').read_text()) for n in ('ryu','ken')}
for width in (240,192,160):
    pools={n:[pose(n,r,width) for r in metadata[n]] for n in metadata}
    metrics={}
    for name,ps in pools.items():
        metrics[name]={k:dict(value=int(max(p[k] for p in ps)),pose=max(ps,key=lambda p:p[k])['id']) for k in ('packed_cache','rgb332_cache','rgb332_band8_cache','opaque','runs','blit_cycles','max_row_blit_cycles','max_row_opaque','max_row_runs')}
    pair={k:sum(metrics[n][k]['value'] for n in metrics) for k in metrics['ryu']}
    # Conservative independent maxima. No promise the two can occur together.
    pair['packed_cache_reload_cycles_at_18']=pair['packed_cache']*18
    pair['rgb332_cache_reload_cycles_at_18']=pair['rgb332_cache']*18
    pair['packed_cache_remaining_sram']=4096-pair['packed_cache']
    pair['rgb332_cache_remaining_sram']=4096-pair['rgb332_cache']
    pair['rgb332_band8_reload_cycles_at_18']=pair['rgb332_band8_cache']*18
    pair['rgb332_double_band8_sram']=pair['rgb332_band8_cache']*2
    # Generous gap: 1820 line - 1440 active - 187 Gauntlet inline audio.
    # Sync, dispatch, and SPI command traffic still have to fit this remainder.
    pair['band8_gap_cycles_upper_bound']=8*(1820-1440-187)
    archives={}
    for direct in (False,True):
        key='rgb332' if direct else '4bpp';blob=bytearray();index=[]
        for name,ps in pools.items():
            for p in ps:
                for flip in (False,True):
                    data=encode_cache(p['a'][:,::-1] if flip else p['a'],p['palette'],direct)
                    assert len(data)==p['rgb332_cache' if direct else 'packed_cache']
                    index.append(dict(fighter=name,pose=p['id'],flipped=flip,offset=len(blob),size=len(data),width=p['width'],height=p['height'],palette=p['palette'].tolist()))
                    blob.extend(data)
        prefix=OUT/f'poses-{width}-{key}'
        prefix.with_suffix('.bin').write_bytes(blob);prefix.with_suffix('.json').write_text(json.dumps(index,indent=2))
        archives[key]=len(blob)
    profiles.append(dict(width=width,height=192,fighters=metrics,pair_upper_bounds=pair,observed_pose_archives_both_facings_bytes=archives))
    # All poses, both facing directions, clipping, separation, and overlap.
    for i in range(max(map(len,pools.values()))):
        rp=pools['ryu'][i%len(pools['ryu'])];kp=pools['ken'][i%len(pools['ken'])]
        for x1,x2,y,flip,front in ((width//4,width//2,70,False,0),(width//2,width//2+3,55,True,1),(-8,width-20,-5,True,0),(width//3,width//3,165,False,1)):
            base=np.arange(192*width,dtype=np.uint32).reshape(192,width).astype(np.uint8)
            got=base.copy();expected=base.copy()
            placements=[(rp,x1,y,flip),(kp,x2,y+4,not flip)]
            if front:placements.reverse()
            for p,x,yy,f in placements:
                compose_span(got,p,x,yy,f);compose_reference(expected,p,x,yy,f)
            assert np.array_equal(got,expected);checks+=1
    # Deliberately synthetic gradient background: the stage reference contains
    # original fighters and must not be passed off as a clean stage composite.
    canvas=np.tile(np.arange(width,dtype=np.uint8)//8,(192,1))
    rp=max(pools['ryu'],key=lambda p:p['opaque']);kp=max(pools['ken'],key=lambda p:p['opaque'])
    compose_span(canvas,rp,width//2-rp['width']+10,160-rp['height'])
    compose_span(canvas,kp,width//2,160-kp['height'],True)
    img=Image.fromarray(decode332(canvas)).resize((width*2,384),Image.Resampling.NEAREST)
    previews.append((width,img))

report=dict(cpu_hz=28636360,sram_bytes=4096,spi_ram_bytes=4194304,line_cycles=1820,
            blank_cycles_upper_bound=127400,linked_avr_span_cycles=timings,
            composition_checks=checks,profiles=profiles,
            notes=['Each dimension is ceil(native dimension * target / source), then nearest-neighbor sampling; crop-local scaling is an experiment, not a final animation alignment policy.',
                   'Cache formats: height+1 u16 row offsets; each run x:u8,length:u8 followed by packed 4bpp or direct RGB332 pixels.',
                   'Separate opaque runs preserve opaque black. Flipped caches are generated outside the raster.',
                   'All cycles in linked_avr_span_cycles include CALL and RET, but exclude row offsets, run dispatch, clipping, palette setup and SPI.',
                   'The AVR test executes linked instructions in the sibling focused instruction model; no hardware timing or full video mode has been validated.',
                   'Pair upper bounds sum independently observed maxima and do not cover unobserved moves or separate effects.',
                   'Reload costs are serialized bulk-loop estimates; command/address, synchronization, audio, game logic and cache conversion are extra.',
                   'SRAM remaining is before stack, globals, palette tables, line descriptors, background metadata and game state.',
                   'A direct raster still needs fixed pixel cadence through all overlap/run transitions. This probe does not demonstrate that schedule.',
                   'Band gap assumes 1440 active cycles and 187 cycles of Gauntlet inline audio per line. It is a generous bound before sync/dispatch, not a full kernel schedule.',
                   'Band reload comparison applies to fetching the next full band only in horizontal gaps. Prefetching during sprite spans or blanking needs a different schedule.'])
(OUT/'measurements.json').write_text(json.dumps(report,indent=2))
sheet=Image.new('RGB',(480,3*420),(20,25,32));d=ImageDraw.Draw(sheet)
for i,(width,img) in enumerate(previews):
    d.text((8,i*420+5),f'{width} x 192 | RGB332 opaque spans | overlap test',fill='white');sheet.paste(img,(0,i*420+28))
sheet.save(OUT/'overlap-preview.png')
rows=''
for p in profiles:
    b=p['pair_upper_bounds']
    rows+=f'<tr><td>{p["width"]} × 192</td><td>{b["packed_cache"]:,}</td><td>{b["rgb332_cache"]:,}</td><td>{b["rgb332_cache_remaining_sram"]:,}</td><td>{b["rgb332_cache_reload_cycles_at_18"]/28636.36:.3f} ms</td><td>{b["rgb332_band8_cache"]:,}</td><td>{b["rgb332_band8_reload_cycles_at_18"]:,}</td></tr>'
preview=base64.b64encode((OUT/'overlap-preview.png').read_bytes()).decode()
page='''<!doctype html><meta charset="utf-8"><title>SFA2 span renderer experiment</title><style>body{max-width:1080px;margin:36px auto;padding:0 22px;background:#111824;color:#e4edf7;font:16px/1.6 system-ui}table{border-collapse:collapse}td,th{text-align:left;padding:10px;border-bottom:1px solid #344457}img{max-width:100%;image-rendering:pixelated}code{color:#9cc9f4}</style><h1>Opaque-span cache experiment</h1><p>Assumption: 4 MiB compatible single-bit SPI RAM; 4 KiB internal SRAM; 28.63636 MHz ATmega644. No video mode selected.</p><h2>160 × 192 is the first direct-scanout candidate</h2><p>Store both fighters’ current opaque spans in internal SRAM, with RGB332 colors already expanded. Stream the background from SPI RAM. Resolve fighter priority and emit the visible source directly, avoiding framebuffer read-modify-write traffic. The current experiment verifies cache encoding and composition, but does not yet implement that fixed-cadence raster.</p><table><tr><th>Profile</th><th>Packed pair, B</th><th>RGB332 pair, B</th><th>SRAM left, B</th><th>RGB332 reload</th><th>8-line pair, B</th><th>8-line reload cycles</th></tr>'''+rows+'''</table><p>Independent maxima over 129 observed Ryu poses and 77 Ken poses; not a guarantee for every move/effect. SRAM remaining excludes background tables, alignment, stack, descriptors, game state and audio. A full cache reload is estimated at 18 cycles per byte, plus command/address and scheduling overhead. 192 visible lines leave an upper bound of 4.449 ms of blanking before other work.</p><h2>What the timing probe establishes</h2><p>The assembled <code>span_blit.S</code> routine expands packed opaque pixels into an RGB332 SRAM buffer. Linked instructions were executed in the sibling SpiRamTiles focused AVR model for lengths 1–160, including pointer and pixel checks. Long runs approach 10 cycles per pixel, including loop control but excluding row/run dispatch. At 160 wide the conservative pair takes 23,527 cycles (0.822 ms) for this conversion alone. The independently summed busiest row takes 988 cycles.</p><p>This supports preparing caches during blanking, but it does not prove an on-the-fly line compositor: background fetch, background conversion, output, audio and all dispatch are extra. Direct RGB332 caches skip this conversion during scanout.</p><h2>Small bands trade SRAM for difficult deadlines</h2><p>Eight lines have at most 1,544 gap cycles under a 1,440-cycle active raster and 187-cycle inline-audio allowance. The table’s next-band reloads exceed that allowance at every width. Double buffering the band does not fix this gap-only schedule. Whole-pose caching moves those reads into blanking; a more elaborate schedule could also prefetch during sprite-covered portions of the raster.</p><h2>Validation and reusable outputs</h2><p>1,548 composition cases passed against an independent pixel loop, covering both facing directions, left/right/top/bottom clipping, separation, overlap and both fighter priorities. Every exported cache was decoded and checked, including a separate occupancy mask so opaque black remains visible. Binary archives include both facings of all observed poses in both packed and RGB332 formats, with JSON offsets and palettes.</p><p>The preview uses a synthetic background to make overlap clear. It is not a stage screenshot or an emulated Uzebox frame. Scaling is nearest-neighbor with crop-local rounded dimensions; final animation placement needs a common coordinate transform.</p><img src="data:image/png;base64,'''+preview+'''"><h2>Next gate before choosing the video mode</h2><p>Implement a 160-pixel scanline with streamed background and SRAM fighter spans; test every run transition and overlap at exactly nine cycles per pixel. Include palette selection, SPI readiness, horizontal sync and inline audio. Reserve actual stack/game-state memory before accepting the mode. Background palette quantization and the cost of scrolling or animating the stage also remain open.</p>'''
(OUT/'report.html').write_text(page,encoding='utf-8')
print(json.dumps(dict(composition_checks=checks,profiles=profiles),indent=2))
