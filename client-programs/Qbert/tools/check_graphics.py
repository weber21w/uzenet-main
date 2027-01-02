#!/usr/bin/env python3
"""Verify imported sprite pixels, masks, flips and the actual linked scanout map."""
import hashlib,json,re,subprocess
from collections import Counter
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
header=(ROOT/'data/QbertCoprocAssets.h').read_text()
def array(name):
    m=re.search(r'\b'+name+r'\[\] PROGMEM = \{(.*?)\};',header,re.S)
    assert m,name
    return [int(n) for n in re.findall(r'\d+',m[1])]
def macro(name):return int(re.search(r'#define '+name+r' (\d+)',header)[1])
a={n:array(n) for n in ['cp_art','cp_art_offsets','cp_p2_offsets','cp_art_width','cp_art_height',
    'cp_art_dx','cp_art_dy','cp_cube_masks','cp_cube_offsets','cp_black_glyph','cp_long_masks']}
source=(ROOT/'reference/qbert08-gfx.bin').read_bytes()
info=json.loads((ROOT/'reference/graphics-source.json').read_text())
assert hashlib.sha256(source).hexdigest()==info['gfx_sha256']
report=json.loads((ROOT/'verification/graphics-assets.json').read_text())
def original(sprite,w,h):
    x0=sprite%16*8;y0=sprite//16*8
    return [[(source[((y0+y)*128+x0+x)//2]>>(4*((x0+x)&1)))&15 for x in range(w)] for y in range(h)]
def overlay(canvas,data,glyph,w,h,colour):
    stride=(w+7)//8;offset=glyph*stride*h
    for y in range(min(h,len(canvas))):
        for x in range(min(w,len(canvas[0]))):
            if data[offset+y*stride+x//8]&(128>>(x&7)):canvas[y][x]=colour
count=0
for rec in report['sprites']:
    sprite=rec['sprite'];w,h=rec['source_size'];raw=original(sprite,w,h)
    variants=[False,True] if a['cp_p2_offsets'][sprite]!=65535 else [False]
    for blue in variants:
        for flip in ([False] if sprite in (128,130,132,139,224) else [False,True]):
            background=3;actual=[[background]*w for _ in range(h)]
            cw=a['cp_art_width'][sprite];ch=a['cp_art_height'][sprite]
            dx=a['cp_art_dx'][sprite];dy=a['cp_art_dy'][sprite]
            off=a['cp_p2_offsets' if blue else 'cp_art_offsets'][sprite]
            for cy in range(ch):
                for cx in range(cw):
                    b=a['cp_art'][off+cy*(cw//2)+cx//2]
                    colour=(b>>(0 if cx&1 else 4))&15
                    px=dx+cx
                    if flip:px=w-1-px
                    if colour:actual[dy+cy][px]=colour
            black=a['cp_black_glyph'][sprite]
            if black!=255:overlay(actual,a['cp_cube_masks'],black+int(flip),16,16,0)
            if sprite in (128,130,132):
                frame={128:0,130:5,132:6}[sprite]
                # Cubes are not mirrored by the game; mask position is native.
                if flip:continue
                overlay(actual,a['cp_cube_masks'],frame*2,16,16,8)
                overlay(actual,a['cp_cube_masks'],frame*2+1,16,16,11)
            if sprite==139:overlay(actual,a['cp_cube_masks'],macro('CP_SCORE_GLYPH'),16,16,11)
            if sprite==224:overlay(actual,a['cp_long_masks'],1,72,16,11)
            expected=[]
            for row in raw:
                out=[]
                for colour in row:
                    value=background if colour==0 else colour
                    if colour==2 and black!=255:value=0
                    if blue:value={9:12,4:1,10:6}.get(value,value)
                    out.append(value)
                expected.append(out[::-1] if flip else out)
            assert actual==expected,(sprite,blue,flip)
            count+=1
# Every transition frame reconstructs the exact source pixel pattern.
for i,sprite in enumerate([128,160,162,164,166,130,132]):
    raw=original(sprite,16,16)
    base=original(128 if sprite>=160 else sprite,16,16)
    actual=[[0 if y<8 and c in (8,11) else c for c in row] for y,row in enumerate(base)]
    overlay(actual,a['cp_cube_masks'],i*2,16,16,8)
    overlay(actual,a['cp_cube_masks'],i*2+1,16,16,11)
    assert actual==raw,sprite
for colour in range(1,16):
    off=a['cp_cube_offsets'][colour]
    if off==65535:continue
    actual=[[(a['cp_art'][off+y*8+x//2]>>(0 if x&1 else 4))&15 for x in range(16)] for y in range(16)]
    assert actual==[[colour if c in (8,11) else c for c in row] for row in original(128,16,16)]
logo=original(192,72,16);actual=[[0]*72 for _ in range(16)]
overlay(actual,a['cp_long_masks'],0,72,16,10)
assert actual==logo
elf=ROOT/'default/Qbert.elf'
symbols={p[3]:(int(p[0]),int(p[1])) for l in subprocess.check_output(['avr-nm','-S','--radix=d',str(elf)],text=True).splitlines() if len(p:=l.split())==4}
addr,n=symbols['qbert_scanline_map'];assert n==224
binary=ROOT/'build/graphics-check-text.bin'
binary.parent.mkdir(parents=True,exist_ok=True)
subprocess.run(['avr-objcopy','-O','binary','-j','.text',str(elf),str(binary)],check=True)
scan=binary.read_bytes()[addr:addr+n];last=-1
for item in scan:
    row=item&127
    if item&128:assert row==last
    else:assert row==last+1;last=row
assert last==127 and sum(x>=128 for x in scan)==96
assert set(Counter(x&127 for x in scan).values())=={1,2}
assert max((x&127)*64+63 for x in scan)==8191
all_symbols={p[-1]:int(p[0]) for l in subprocess.check_output(
    ['avr-nm','-n','--radix=d',str(elf)],text=True).splitlines() if len(p:=l.split())>=3}
start,end=all_symbols['__vector_13'],all_symbols['QbertDecodeRow']
row_io=symbols['g_row_io'][0]&65535
pixel_reads=[]
disassembly=subprocess.check_output(['avr-objdump','-d',str(elf)],text=True).splitlines()
for line in disassembly:
    m=re.match(r'\s*([0-9a-f]+):.*\blds\s+r30,\s*0x([0-9a-f]+)',line,re.I)
    if not m or not start<=int(m[1],16)<end:continue
    address=int(m[2],16)
    if row_io<=address<row_io+128:pixel_reads.append(address-row_io)
# Each of the write, TX-only and auxiliary-read raster loops must display
# all 64 even bytes in order. Odd bytes belong to UART/decoded row staging.
assert pixel_reads==list(range(0,128,2))*3,pixel_reads
# A controller timestamp must fit within scanout's interrupt-jitter allowance
# even at the line tail. Check compiled instructions, including compiler moves.
clock_start,clock_size=symbols['PadClock']
masked=None
for line in disassembly:
    m=re.match(r'\s*([0-9a-f]+):\s+(?:[0-9a-f]{2}\s+)+([a-z]+)\s*(.*)',line)
    if not m or not clock_start<=int(m[1],16)<clock_start+clock_size:continue
    op,args=m[2],m[3]
    if op=='cli':masked=0
    if masked is None:continue
    assert op in ('cli','lds','in','out'),('Unexpected masked controller instruction',line)
    masked+=2 if op=='lds' else 1
    if op=='out' and args.startswith('0x3f,'):break
else:raise AssertionError('Controller timestamp did not restore SREG')
assert masked<=12,('Controller timestamp masks interrupts too long',masked)
out=dict(result='PASS',source_gfx_sha256=info['gfx_sha256'],sprite_variants_checked=count,
    exact_cube_frames=7,precomposed_cube_colours=sum(off!=65535 for off in a['cp_cube_offsets']),original_logo=True,logical_rows=128,physical_active_lines=224,
    repeated_write_lines=96,last_framebuffer_byte=8191,skipped_rows=0,
    repeated_pixel_read_addresses_checked=len(pixel_reads),repeated_pixel_reads_match_even_display_slots=True,
    controller_snapshot_masked_cycles=masked)
(ROOT/'verification/graphics-verification.json').write_text(json.dumps(out,indent=2)+'\n')
print(json.dumps(out))
