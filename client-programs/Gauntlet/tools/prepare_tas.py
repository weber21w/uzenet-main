"""Convert the supplied reset/power FCM into a checksum-verified FM2 reference.

Event timing follows FCEUX src/oldmovie.cpp (_addjoy). Never modify the movie.
Savestate-start movies are deliberately rejected rather than silently desynced.
"""
import argparse, hashlib, json, struct, uuid
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def convert(path, rom, out):
    b=path.read_bytes()
    assert b[:4]==b'FCM\x1a' and struct.unpack_from('<I',b,4)[0]==2
    flags,frames,rerecords,size,state,offset=struct.unpack_from('<6I',b,8)
    digest=hashlib.md5(rom.read_bytes()[16:]).digest()
    assert digest==b[32:48], 'Movie ROM checksum does not match PRG+CHR'
    assert flags&2, 'Savestate-start movie needs original emulator state import'
    assert not flags&4, 'This comparison currently requires NTSC'
    events={}; pos=offset; frame=0
    while pos<offset+size:
        command=b[pos];pos+=1;n=(command>>5)&3
        delta=int.from_bytes(b[pos:pos+n],'little');pos+=n
        # FCEUX compatibility with the pre-0.98.11 timestamp encoding bug.
        if n in (1,2) and delta==0:
            delta=b[pos]<<(n*8);pos+=1
        frame+=delta
        events.setdefault(frame,[]).append(command)
    first=next(c for cs in events.values() for c in cs if c!=128)
    assert first&128 and first&31 in (1,2), 'First event must reset or power on'
    pads=[0]*4; rows=[]
    for frame in range(frames):
        cmd=1 if frame==0 else 0
        for c in events.get(frame,[]):
            if c&128:
                control=c&31
                assert control in (0,1,2), f'Unsupported system command {control}'
                if control:cmd=control
            else:pads[(c>>3)&3]^=1<<(c&7)
        assert pads[2:]==[0,0], 'Four Score movies not supported'
        def buttons(p):return ''.join(k if p&(1<<(7-i)) else '.' for i,k in enumerate('RLDUTSBA'))
        rows.append(f'|{cmd}|{buttons(pads[0])}|{buttons(pads[1])}||\n')
    out.mkdir(parents=True,exist_ok=True)
    header=f'version 3\nemuVersion 20606\nrerecordCount {rerecords}\npalFlag 0\nromFilename Gauntlet (USA)\nromChecksum 0x{digest.hex()}\nguid {uuid.uuid5(uuid.NAMESPACE_URL,hashlib.sha256(b).hexdigest())}\nfourscore 0\nport0 1\nport1 1\nport2 0\n'
    (out/'reference.fm2').write_text(header+''.join(rows),encoding='ascii')
    info=dict(source=str(path.relative_to(ROOT)),sha256=hashlib.sha256(b).hexdigest(),rom_md5=digest.hex(),frames=frames,rerecords=rerecords,first_command=first&31,controller_bytes=size,ignored_trailing_bytes=len(b)-offset-size)
    (out/'movie.json').write_text(json.dumps(info,indent=2));print(json.dumps(info,indent=2))

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--movie',default='assets/foda-gauntlet.fcm');a=p.parse_args()
    convert(ROOT/a.movie,ROOT/'assets/Gauntlet (USA).nes',ROOT/'build/tas')
