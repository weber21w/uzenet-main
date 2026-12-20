"""Series state, exact reflected collision maps and lossless flash artwork."""
from pathlib import Path
import re,json,subprocess,shutil,tempfile
R=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'series'
    subprocess.run([shutil.which('gcc'),'-O2','-std=c99','-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Itools/nes_equiv/shim','-I.','tools/series_host_test.c','rcp_series.c','rcp_results.c','-o',str(exe)],cwd=R,check=True)
    subprocess.run([str(exe)],check=True)
def array(file,name):
    s=(R/file).read_text().split('const uint8_t '+name,1)[1].split('={',1)[1].split('};',1)[0]
    return bytes(int(v,16) for v in re.findall(r'0x([0-9a-f]{2})',s))
raw=array('assets/car_sprites.c','rcproam_car_frame_pixels')
packed=array('assets/car_frames_compact.c','rcproam_car_frames3')
expanded=bytearray()
for i in range(0,len(packed),3):
    n=int.from_bytes(packed[i:i+3],'big');px=[(n>>shift)&7 for shift in range(21,-1,-3)]
    expanded.extend(px[k]*16+px[k+1] for k in range(0,8,2))
assert expanded==raw and len(packed)==1632
pal=array('assets/car_frames_compact.c','rcproam_car_palette3')
original=array('assets/car_sprites.c','rcproam_car_palettes')
assert pal==b''.join(original[i:i+8] for i in range(0,64,16))
from car_decoder_model import decode_flash_frame
lz=array('assets/car_frames_compact.c','rcproam_car_frames_lz')
text=(R/'assets/car_frames_compact.c').read_text().split('rcproam_car_frame_offsets',1)[1].split('={',1)[1].split('};',1)[0]
offsets=list(map(int,re.findall(r'\d+',text)))+[len(lz)]
for i in range(17): assert decode_flash_frame(lz[offsets[i]:offsets[i+1]])==raw[128*i:128*(i+1)]
print('PASS all 17 flash frames and four palettes preserve every pixel, including actual decoder instruction model')
collision=array('assets/track_surface.c','rcproam_track_surface')
def decimal_array(name):
    body=(R/'assets/track_surface.c').read_text().split('const uint8_t '+name,1)[1].split('={',1)[1].split('};',1)[0]
    return list(map(int,re.findall(r'\d+',body)))
codes=decimal_array('rcp_surface_codes');pairs=decimal_array('rcp_surface_pairs')
assert bytes(v for c in codes for v in (pairs[c&15],pairs[c>>4]))==collision
print('PASS compressed AVR collision lookup matches every original quadrant')
surfaces=[(v&15,v>>4,w&15,w>>4) for v,w in zip(collision[::2],collision[1::2])]
data=(R/'assets/track_catalog.bin').read_bytes();meta=json.loads((R/'assets/mirrored_tracks.json').read_text())
assert len(data)==14*0x20000
for track in range(14):
    route=data[track*0x20000+0x4000:track*0x20000+0x4000+237*5]
    assert all(route[i]<=64 for i in range(len(route)) if i%5 in (3,4)), 'AI 16-bit wander product bound'
for track in range(7):
    src=data[track*0x20000:(track+1)*0x20000];dst=data[(track+7)*0x20000:(track+8)*0x20000]
    for y in range(128):
        for x in range(128):
            tile=src[y*128+127-x];assert dst[y*128+x]==meta['tile_map'][tile]
            for k in range(4):
                tile=src[min(y+k,127)*128+127-x];physics=dst[0x10000+4*(y*128+x)+k]
                a=surfaces[tile];assert surfaces[physics]==(a[1],a[0],a[3],a[2])
    for i in range(237):
        a=src[0x4000+i*5:0x4000+(i+1)*5];b=dst[0x4000+i*5:0x4000+(i+1)*5]
        assert b==bytes((255-a[0],a[1],a[2],a[4],a[3]))
    for car in range(4):
        off=0x4600+5*car;a=src[off:off+5];b=dst[off:off+5]
        assert int.from_bytes(b[:2],'little')==1024-int.from_bytes(a[:2],'little')
        assert b[2:4]==a[2:4] and b[4]==(-a[4])&255
print('PASS all seven mirrored maps: existing artwork, exact collision quadrants, route clearances and grid headings')
