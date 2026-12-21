"""Live level-9/10 tile demand for the experimental full-color cache.

Native background pixels are decoded from the actual SPI panorama. Candidate
ghost/grunt/demon and hero art is composited on the host from the supplied
sheet. Other graphics remain native: this is a mixed-art capacity experiment,
not a full-art-port screenshot or a measured renderer frame time.
"""
import json,shutil,socket,struct,subprocess,time
from collections import Counter
import numpy as np
from PIL import Image
import check_emulator as em
from alternate_heroes import ROOT,rgb
from full_color_assets import export,OUT

STARTS={18:0,19:24,20:48}
HERO_STARTS=(396,433,470,507)

def native_pixels(spi):
    codec=json.loads((ROOT/'tools/codec.json').read_text())['s240_bg_encode']
    inverse=np.zeros(256,dtype=np.uint8)
    for i,v in enumerate(codec):inverse[v]=i
    packed=np.frombuffer(spi,dtype=np.uint8,offset=16384,count=134*480).reshape(480,134)[:,:128]
    values=inverse[packed]
    pixels=np.stack([(values>>shift)&3 for shift in (6,4,2,0)],axis=2).reshape(480,512)
    attrs=np.frombuffer(spi,dtype=np.uint8,offset=7968,count=3840).reshape(60,64)&3
    pal=np.frombuffer(spi,dtype=np.uint8,offset=16,count=16)
    return pal[np.repeat(np.repeat(attrs,8,axis=0),8,axis=1)*4+pixels].copy()

def base_pixels(spi):
    tiles=np.frombuffer(spi,dtype=np.uint8,offset=32,count=4096).reshape(256,8,2)
    decoded=np.stack([(tiles>>shift)&3 for shift in (6,4,2,0)],axis=3).reshape(256,8,8)
    refs=np.frombuffer(spi,dtype=np.uint8,offset=80704,count=3840).reshape(60,64)
    attrs=np.frombuffer(spi,dtype=np.uint8,offset=84544,count=3840).reshape(60,64)&3
    pal=np.frombuffer(spi,dtype=np.uint8,offset=16,count=16)
    return pal[(decoded[refs]+attrs[:,:,None,None]*4).transpose(0,2,1,3).reshape(480,512)]

def compose(canvas,frame,x,y,palette,base=None):
    pixels=np.array([v for b in frame for v in (b>>4,b&15)],dtype=np.uint8).reshape(16,16)
    for row in range(16):
        if not 0<=y+row<480:continue
        columns=(np.arange(16)+x)%512
        if base is not None:canvas[y+row,columns]=base[y+row,columns]
        mask=pixels[row]!=0
        canvas[y+row,columns[mask]]=palette[pixels[row,mask]]

def tiles_in_view(canvas,camera):
    x,y=camera
    # 31x25 covers fine-scroll guard cells; the HUD is deliberately separate.
    columns=(np.arange(31*8)+(x//8)*8)%512
    # DescriptorWindow clamps the tile row to 59, then scans its eight rows;
    # it does not repeat just the last pixel scanline for the guard row.
    rows=(np.minimum(np.arange(25)+y//8,59)[:,None]*8+np.arange(8)).reshape(-1)
    view=canvas[np.ix_(rows,columns)]
    return [view[r:r+8,c:c+8].tobytes() for r in range(0,200,8) for c in range(0,248,8)]

def plan(required,cache,capacity):
    needed=set(required)
    if len(needed)>capacity:
        return dict(fits=False,required=len(needed),shortfall=len(needed)-capacity,uploads=None),cache
    # Never evict a pattern required anywhere in this same view.
    keep=needed&cache
    next_cache=needed|set(sorted(cache-needed)[:capacity-len(needed)])
    return dict(fits=True,required=len(needed),shortfall=0,uploads=len(needed-keep)),next_cache

def flash_plan(reports,capacity,reserve=0):
    views=[];eligible=set()
    for report in reports:
        catalog=report['patterns']
        for sample in report['samples']:
            views.append({catalog[i] for i in sample['candidate_ids']})
            eligible.update(catalog[i] for i in sample['terrain_ids'])
    chosen=set();target=capacity-reserve
    while len(chosen)<64:
        over=[view-chosen for view in views if len(view-chosen)>target]
        if not over:break
        scores=Counter(tile for view in over for tile in view if tile in eligible-chosen)
        if not scores:break
        tile=max(sorted(scores),key=scores.get);chosen.add(tile)
    counts=[len(view-chosen) for view in views]
    return dict(ram_capacity=capacity,projectile_reserve=reserve,flash_patterns=len(chosen),
        flash_pixel_bytes=len(chosen)*32,max_ram_patterns=max(counts),
        overflowing_views=sum(n>target for n in counts),views=len(views),
        cold_upload_cycles_max=max(counts)*681,flash_pattern_hex=sorted(chosen),
        scope='Greedy host capacity model, not a proven flash/RAM scanline renderer')

def capture(level,players,frames,palette,updates):
    folder=OUT/'cache-audit'/f'level-{level}-p{players}';folder.mkdir(parents=True,exist_ok=True)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(ROOT/'default'/name,folder/name)
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=1\nSystemMessages=0\nDisplayGameOnly=1\nFrameRateLimiter=0\nRenderPath=3\nFrameMerge=0\nSpiRamPagesMode=4\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    log=(folder/'emulator.log').open('w')
    proc=subprocess.Popen([str(ROOT/'default/cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log)
    api=None
    try:
        em.OUT=folder
        for _ in range(200):
            try:api=em.Api(port);break
            except OSError:time.sleep(.1)
        assert api
        def run(name):api.command(f'RUN_TO {sym[name]//2}');api.wait()
        def put(name,value,n=1):api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,value.to_bytes(n,'little'))))
        def get(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
        def step():api.command('STEP_INTO');run('gauntlet_frame_ready')
        run('LoadWorld');put('gauntlet_level',level-1);put('player_count',players);put('player_class',3)
        api.command(f'WRITE_MEM SRAM {(sym["other"]+28)&4095} 0')
        run('gauntlet_frame_ready')
        blocked=api.memory('SPIRAM',88384,3840)
        def free(x,y):return all(not blocked[(y+j)*64+x+i] for j in (0,1) for i in (0,1))
        positions=sorted(((x,y) for y in range(40,54) for x in range(12,30) if free(x,y)),key=lambda p:abs(p[0]-18)+abs(p[1]-46))
        px,py=positions[0];px*=8;py*=8
        put('player_px',px,2);put('player_py',py,2);put('player_x',px//8);put('player_y',py//8)
        put('player_health',9999,2);put('s240_x',max(0,px-112),2);put('s240_y',min(288,max(0,py-88)),2)
        put('cached_x',255);put('cached_y',255)
        if players==2:
            qx,qy=next(p for p in positions if abs(p[0]*8-px)+abs(p[1]*8-py)>=24)
            other=bytearray(api.memory('SRAM',sym['other'],37));struct.pack_into('<HHH',other,0,qx*8,qy*8,9999)
            other[14:16]=bytes((qx,qy))
            api.command(f'WRITE_MEM SRAM {sym["other"]&4095} '+' '.join(map(str,other)))
        for _ in range(30):step()
        samples=[];caches={c:set() for c in (26,40,64)};catalog={}
        for tick in range(updates):
            spi=api.memory('SPIRAM',0,131072)
            assert get('s240_error')==0
            native=native_pixels(spi);candidate=native.copy();base=base_pixels(spi)
            phase=(get('monster_animation_phase')>>2)&1;replaced=Counter()
            for slot in range(128):
                x,y,kind,direction,hp,drawn=spi[96064+slot*8:96064+slot*8+6]
                if kind not in STARTS or not drawn:continue
                cell=STARTS[kind]+phase*8+((direction+4)&7)
                compose(candidate,frames[cell],x*8,y*8,palette,base)
                replaced[kind]+=1
            heroes=[(get('player_px',2),get('player_py',2),get('player_class'),get('player_pose'))]
            if players==2:
                other=api.memory('SRAM',sym['other'],37)
                ox,oy=struct.unpack_from('<HH',other);heroes.append((ox,oy,other[28],8))
            for x,y,hero,pose in heroes:
                if pose<24:compose(candidate,frames[HERO_STARTS[hero]+(pose//8)*8+((pose%8+4)&7)],x,y,palette)
            camera=(get('s240_x',2),get('s240_y',2))
            raw=tiles_in_view(native,camera);rich=tiles_in_view(candidate,camera)
            terrain=tiles_in_view(base,camera)
            for tile in rich+terrain:
                if tile not in catalog:catalog[tile]=len(catalog)
            plans={}
            for cap in caches:
                plans[str(cap)],caches[cap]=plan(rich,caches[cap],cap)
            samples.append(dict(update=tick,camera=camera,native_world_patterns=len(set(raw)),
                candidate_patterns=len(set(rich)),mapped_actor_counts=dict(replaced),plans=plans,
                candidate_ids=sorted({catalog[t] for t in rich}),terrain_ids=sorted({catalog[t] for t in terrain})))
            if tick in (0,updates-1):
                # Host reconstruction is labeled separately from AVR captures.
                columns=(np.arange(240)+camera[0])%512;rows=np.minimum(np.arange(192)+camera[1],479)
                lookup=np.array([rgb(i) for i in range(256)],dtype=np.uint8)
                Image.fromarray(lookup[candidate[np.ix_(rows,columns)]]).resize((720,576),Image.Resampling.NEAREST).save(folder/f'candidate-host-{tick}.png')
                api.screenshot(folder/f'actual-nes-{tick}.bmp')
            step()
        report=dict(level=level,players=players,updates=updates,samples=samples,
            patterns=[t.hex() for t in catalog],
            candidate_scope='Mixed-art host model: native terrain/objects plus provisional full-color ghosts/grunts/demons and heroes; no projectiles/HUD',
            hero_pose_note='Second player pose is fixed to 8 for the capacity model',
            native_world_max=max(r['native_world_patterns'] for r in samples),
            candidate_max=max(r['candidate_patterns'] for r in samples),
            overflow_updates={str(c):sum(not r['plans'][str(c)]['fits'] for r in samples) for c in caches})
        (folder/'report.json').write_text(json.dumps(report,indent=2)+'\n')
        print({k:v for k,v in report.items() if k not in ('samples','patterns')},flush=True)
        return report
    finally:
        if api:api.close()
        proc.terminate();proc.wait();log.close()

def main():
    frames,assets=export();palette=np.array(assets['palette'],dtype=np.uint8)
    # Cross-check the decoder with independently exported level screenshots.
    floor_rgb=np.array([((v&7)*255//7,((v>>3)&7)*255//7,(v>>6)*85) for v in range(256)],dtype=np.uint8)
    for level in (9,10):
        pack=(ROOT/f'default/LVL{level-1:03}.DAT').read_bytes()
        if pack[:4]!=b'GAU1':pack=pack[512:]
        assert np.array_equal(floor_rgb[native_pixels(pack)],np.array(Image.open(ROOT/f'default/level{level}.png').convert('RGB')))
    reports=[capture(level,players,frames,palette,24) for level in (9,10) for players in (1,2)]
    hybrids=[flash_plan(reports,64,reserve) for reserve in (0,12)]
    for plan_result in hybrids:print({k:v for k,v in plan_result.items() if k!='flash_pattern_hex'})
    (OUT/'cache-audit.json').write_text(json.dumps(dict(reports=reports,hybrid_plans=hybrids,
        cache_retention_note='Warm uploads assume persistence. Current game borrows this SRAM for logic; actual integration must budget cold refills or rearrange that workspace.',
        scope='Capacity model, not whole-frame timings or a final full-color art mapping'),indent=2)+'\n')

if __name__=='__main__':main()
