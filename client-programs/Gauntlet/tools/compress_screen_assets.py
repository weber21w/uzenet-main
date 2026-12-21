"""Package unchanged music/route images with the shared GLZ token decoder."""
import hashlib,json,struct
from pathlib import Path
from level_compression import encode,decode,crc16,ROOT

def packed(raw):
    stream=encode(bytes(len(raw)),raw)
    assert decode_sized(stream,len(raw))==raw
    assert len(stream)<65536
    return struct.pack('<HH',len(stream),crc16(stream))+stream

def decode_sized(stream,size):
    # The reference decoder accepts any parent length, including short assets.
    return decode(bytes(size),stream)

def build(folder):
    music=bytearray(28);payload=bytearray();music_report=[]
    for track in (4,5,6,7,9,10):
        raw=(folder/f'MUS{track:02}.DAT').read_bytes();assert len(raw)==9520
        struct.pack_into('<I',music,(track-4)*4,len(music)+len(payload))
        encoded=packed(raw);payload+=encoded
        music_report.append(dict(track=track,raw=len(raw),compressed=len(encoded)))
    music+=payload+bytes(511);(folder/'MUSCMP.DAT').write_bytes(music)
    raw=(folder/'ROUTES.DAT').read_bytes();assert raw[:4]==b'GRA1'
    first=struct.unpack_from('<I',raw,16)[0]
    routes=bytearray(raw[:first]);routes[:4]=b'GRA2';report=[]
    for group in range(5):
        offset,size=struct.unpack_from('<IH',raw,16+group*6)
        image=raw[offset:offset+size];assert image[:4]==b'GRT2'
        assert crc16(image[16:])==struct.unpack_from('<H',image,8)[0]
        struct.pack_into('<IH',routes,16+group*6,len(routes),size)
        encoded=packed(image[16:]);routes+=encoded
        report.append(dict(group=group,raw=size,compressed=len(encoded)))
    routes+=bytes(511);struct.pack_into('<I',routes,4,len(routes))
    (folder/'ROUTCMP.DAT').write_bytes(routes)
    result=dict(music_before=57120,music_after=len(music),routes_before=len(raw),routes_after=len(routes),
                music=music_report,routes=report,lossless_roundtrips=True,
                sha256={n:hashlib.sha256((folder/n).read_bytes()).hexdigest() for n in ['MUSCMP.DAT','ROUTCMP.DAT']})
    out=ROOT/'build/burst-assets';out.mkdir(parents=True,exist_ok=True)
    (out/'export.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

if __name__=='__main__':build(ROOT/'default')

