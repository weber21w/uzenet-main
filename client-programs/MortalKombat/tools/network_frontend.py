"""Build Uzenet waiting and shared-selection labels from resident palette indices."""
import importlib.util,json,re
from project_paths import SFA2
spec=importlib.util.spec_from_file_location('sfa_hud_glyphs',SFA2/'tools/hud_assets.py')
hud=importlib.util.module_from_spec(spec);spec.loader.exec_module(hud)
GLYPHS={**hud.GLYPHS,'1':'010110010010111','2':'110001010100111'}

def generate(out):
    meta=json.loads((out/'frontend.json').read_text())
    if 'network_ui' in meta:meta['frames']=meta['frames'][:meta['network_ui']['wait_image']]
    blob=bytearray((out/'FRONT.DAT').read_bytes());pal=blob[32:48]
    black,white,red,green=[pal.index(c) for c in (0,255,7,56)]
    def canvas(height):return bytearray([black*17])*(80*height)
    def text(pixels,label,y,ink,x=None):
        if x is None:x=(160-len(label)*4+1)//2
        for i,ch in enumerate(label):
            if ch==' ':continue
            for yy in range(5):
                for xx in range(3):
                    if GLYPHS[ch][yy*3+xx]!='1':continue
                    px=x+i*4+xx;offset=(y+yy)*80+px//2
                    pixels[offset]=(pixels[offset]&15)|(ink<<4) if px%2==0 else (pixels[offset]&240)|ink
    blob.extend(bytes((-len(blob))%256));wait_offset=len(blob);wait=canvas(128)
    for label,y in [('UZENET',32),('WAITING FOR OPPONENT',52),('OPEN UZENET ON BOTH CLIENTS',66),('B BACK',92)]:text(wait,label,y,white)
    blob.extend(wait);wait_image=len(meta['frames']);meta['frames'].append(dict(offset=wait_offset,palette=2));strip_offset=len(blob)
    for local in range(2):
        for ready in range(4):
            strip=canvas(16)
            for player in range(2):
                label=f'P{player+1} '+('YOU ' if player==local else 'PEER ')+('READY' if ready&(1<<player) else 'SELECTING')
                text(strip,label,1+8*player,red if player==0 else green,2)
            text(strip,'UZENET',1,white,130);text(strip,'A READY',9,white,126);blob.extend(strip)
    (out/'FRONT.DAT').write_bytes(blob)
    path=out/'front_assets.h';path.write_text(re.sub(r'#define MK_FRONT_BYTES \d+UL',f'#define MK_FRONT_BYTES {len(blob)}UL',path.read_text()))
    (out/'network_front_assets.h').write_text(f'#define MK_NET_WAIT_IMAGE {wait_image}\n#define MK_NET_STRIPS {strip_offset}UL\n')
    meta['bytes']=len(blob);meta['network_ui']=dict(wait_image=wait_image,wait_offset=wait_offset,strips_offset=strip_offset,strip_bytes=1280,local_seats=2,ready_masks=4)
    (out/'frontend.json').write_text(json.dumps(meta,indent=2));return meta['network_ui']
