"""Separate native fatality actors; position each relative to its live game root.

The old paired clips remain available for Pit/background transitions and Reptile
patches. Ordinary finishers use independently cached transparent sprite layers.
"""
import concurrent.futures, hashlib, json, struct, subprocess, sys
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP

R = Path(__file__).resolve().parents[1]
O = R / 'build/actors'

def pack(winner, victim):
    folder = R / f'build/fatal-sprites-{winner}-{victim}'
    target = folder / 'sprites.bin'
    corrected = winner == 5 and (not (folder/'sprites.json').exists() or json.loads((folder/'sprites.json').read_text()).get('command_version') != 2)
    if target.exists() and not corrected:
        return
    source = json.loads((R / f'build/fatal-pair-{winner}-{victim}/capture.json').read_text())
    if corrected:
        # Enhanced reference ROM: hold block through Down, Back, Up, Forward,
        # Down. The former capture silently timed out into a victory pose.
        source['inputs']=[e for e in source['inputs'] if e['start']<3685]
        source['inputs'].append(dict(start=3685,end=3715,buttons=[0]))
        for j,key in enumerate((5,6,4,7,5)):
            source['inputs'].append(dict(start=3690+j*5,end=3694+j*5,buttons=[key]))
    if corrected or not (folder / 'capture.json').exists():
        folder.mkdir(exist_ok=True)
        for name in ('inputs', 'patches'):
            (folder / (name + '.json')).write_text(json.dumps(source[name]))
        subprocess.run([sys.executable, str(R/'tools/capture_reference.py'), '--start', str(source['start']),
                        '--end', str(source['end']), '--every', '4', '--output', folder.name,
                        '--inputs', str(folder/'inputs.json'), '--patches', str(folder/'patches.json'), '--vdp'],
                       check=True, stdout=subprocess.DEVNULL)
    capture = json.loads((folder/'capture.json').read_text())
    frames = capture['frames']
    assert len(frames) == 100
    palette = np.frombuffer((O/'MK.DAT').read_bytes()[:16], np.uint8).astype(int)
    def rgb(a): return np.stack(((a&7)*255//7, ((a>>3)&7)*255//7, (a>>6)*85), axis=-1)
    colors = rgb(palette)
    lookup = ((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(2).argmin(1)+1
    # Two packed 9-byte records per step: address, signed root offset, y,w,h.
    blob = bytearray(1800)
    known = {}
    roots = None
    hashes = []
    max_bytes = 0
    for k, record in enumerate(frames):
        path = folder/record['file']
        v = VDP(path.with_suffix('.vdp'))
        ram = np.frombuffer(path.with_suffix('.wram').read_bytes(), '<u2')
        hs = int(v.words[((v.r[13]&63)*1024+400)//2]); hs = hs-65536 if hs>=32768 else hs
        if roots is None:
            roots = [(int(ram[a//2])+hs-384)//2 for a in (0xcb48, 0xcc48)]
        sprites = [s for s in v.sprites() if (s['palette'] in (0,1) and s['w']>=16) or (s['palette']==2 and s['y']>=80)]
        for actor in (0,1):
            # Native palettes identify each fighter. Blood/kill effects follow
            # the victim, never drag the attacker to a captured screen position.
            selected = [s for s in sprites if s['palette']==actor or (actor==1 and s['palette']==2)]
            a = np.asarray(v.sprite_canvas(selected).resize((160,128), Image.Resampling.NEAREST)).astype(int)
            q = (a[:,:,0]*7+127)//255 | ((a[:,:,1]*7+127)//255)<<3 | ((a[:,:,2]*3+127)//255)<<6
            ix = lookup[q].astype(np.uint8); ix[a[:,:,3]==0]=0; ix[:10]=0
            ys,xs=np.nonzero(ix)
            if len(xs):
                x=int(xs.min())&~1; y=int(ys.min()); w=(int(xs.max())+2&~1)-x; h=int(ys.max())+1-y
            else: x=roots[actor]&~1; y=10; w=2; h=1
            crop=ix[y:y+h,x:x+w] if len(xs) else np.zeros((1,2),np.uint8)
            key=(w,h,crop.tobytes())
            if key not in known:
                known[key]=len(blob)
                for pixels in (crop,crop[:,::-1]): blob.extend(((pixels[:,::2]<<4)|pixels[:,1::2]).tobytes())
            struct.pack_into('<IhBBB',blob,(k*2+actor)*9,known[key],x-roots[actor],y,w,h)
            max_bytes=max(max_bytes,w*h//2)
        hashes.append(hashlib.sha256(path.with_suffix('.vdp').read_bytes()).hexdigest())
    assert max_bytes<=10240
    target.write_bytes(blob)
    (folder/'sprites.json').write_text(json.dumps(dict(winner=winner,victim=victim,bytes=len(blob),roots=roots,command_version=2 if winner==5 else 1,
        max_sprite_bytes=max_bytes,unique=len(known),source_rom_sha256=capture['sha256'],source_vdp_sha256=hashes),indent=2))
    print('fatal sprites',winner,victim,len(blob),flush=True)

if __name__=='__main__':
    if len(sys.argv)==3:
        pack(int(sys.argv[1]),int(sys.argv[2]));sys.exit()
    def run(pair):
        subprocess.run([sys.executable,__file__,*map(str,pair)],check=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
        list(pool.map(run,[(i,j) for i in range(7) for j in range(7)]))
    # Appended after throw/Reptile records; existing archive offsets stay valid.
    meta_path=O/'fatal-sprites.json'
    meta=json.loads(meta_path.read_text()) if meta_path.exists() else {}
    archive=bytearray((O/'FATAL.DAT').read_bytes())
    packed=json.loads((O/'throw-victim-pack.json').read_text())
    base=packed['fatality_base_bytes']+packed['archive_bytes'];assert len(archive)>=base;del archive[base:]
    offsets=[];clips=[]
    for i in range(7):
        for j in range(7):
            folder=R/f'build/fatal-sprites-{i}-{j}'
            offsets.append(len(archive));archive.extend((folder/'sprites.bin').read_bytes())
            clips.append(dict(offset=offsets[-1],**json.loads((folder/'sprites.json').read_text())))
    (O/'FATAL.DAT').write_bytes(archive)
    import re
    header=O/'fatality_assets.h'
    header.write_text(re.sub(r'#define MK_FATALITY_BYTES \d+UL',f'#define MK_FATALITY_BYTES {len(archive)}UL',header.read_text()))
    pit=[c['offset'] for c in json.loads((O/'fatalities.json').read_text())['clips'][49:56]]
    (O/'fatal_sprite_assets.h').write_text('static const u32 mk_pit_offsets[7] PROGMEM={'+','.join(str(n)+'UL' for n in pit)+'};\n'+'static const u32 mk_fatal_sprite_offsets[49] PROGMEM={'+','.join(str(n)+'UL' for n in offsets)+'};\n')
    meta_path.write_text(json.dumps(dict(base=base,bytes=len(archive)-base,clips=clips),indent=2))
