"""Stage room39's inherited graphics, floor button, chest and floating powder."""
import hashlib,json
from export_bottle_stalfos import ROOT,source,pose
from export_bottle_south import sword_boxes
from export_bottle_east import switch_art,repack
from export_hideout import object_tiles
from room_assets import rgb555,pixels
from export_ladx import dac,pack4
from pack_sprites import encode
from compile_rooms import entities
from ladx_rooms import assembly_bytes,section
OUT=ROOT/'default/bottle-button';ROOM=25;RAW=0x39;ATLAS=13000
FIXED=((4,31),(5,0),(6,104),(7,175),(8,156),(9,74),(10,11),(11,30),(12,111),(13,6),(14,225),(15,175))
def floating(g,phase):
    # Render the actual source handler at zero visual lift. Z/bob and pickup
    # rules are separate; terminate at its interaction guard after rendering.
    original=g.step
    def step():
        if g.pc==0x64c6:g.pc=g.pop();g.pc=g.pop();g.steps+=1
        else:original()
    g.step=step
    for at,v in {0xffec:80,0xffee:80,0xffef:80,0xfff1:1,0xffea:5,0xc3c0:0,0xc124:0,0xc125:0,0xc123:0,0xff70:1,0xc340:209,0xc470:0,0xc310:15,0xc155:0,0xc3c1:0,0xffed:0,0xfff5:0,0xfff9:0,0xffe7:phase*8,0xc200:80,0xc210:80,0xdbaf:6,0xffe8:6,0xc3b0:1}.items():g.write(at,v)
    g.mem[0xc030:0xc0d0]=bytes(160);g.setpair(0,0);g.call(0x7b0b,6);g.step=original
    oam=[list(g.mem[0xc030+i:0xc034+i]) for i in range(0,g.read(0xc3c0),4)];colors=list(map(dac,rgb555(g.mem[0xdc50:0xdc90])));ink={}
    for sy,sx,t,flags in reversed(oam):
        tile=[*pixels(g.vram[(flags>>3)&1][t*16:t*16+16]),*pixels(g.vram[(flags>>3)&1][t*16+16:t*16+32])]
        for y in range(16):
            for x in range(8):
                c=tile[(15-y if flags&64 else y)*8+(7-x if flags&32 else x)]
                if c:ink[sx-80+x,sy-80+y]=colors[(flags&7)*4+c]
    return dict(oam=oam,ink=[[x,y,c] for (x,y),c in sorted(ink.items())],bob=g.read(0xc310))
def main():
    OUT.mkdir(exist_ok=True);rows=bytes(source(0x38)[0]['g'].mem[0xc193:0xc197]);assert list(rows)==[144,145,156,147]
    a,record,cells,templates,transitions=switch_art(RAW,rows);g=a['g'];assert a['physical'][58]==0xaa
    records=[bytearray((ROOT/f'default/bottle/{i:02X}.bin').read_bytes()) for i in range(32)];hashes=[hashlib.sha256(r).hexdigest() for r in records];raw=records[ROOM]
    colors=list(map(dac,rgb555(a['palettes'][:64])));extra=[object_tiles(g,c,obj,colors) for c,obj in ((28,0xa0),(28,0xa1),(38,0xa0),(38,0xa1))]
    # Capture the actual depressed button tiles copied by the home routine.
    g.call(0x1eb5);extra.append(object_tiles(g,58,0xaa,colors));extra.append(object_tiles(g,11,0x0d,colors))
    groups=repack(raw,a,templates,RAW,extra,slots=(0,1,2,3),fixed=FIXED)
    raw[18575:18707]=raw[16660:16792]
    poses=[pose(g,0x15,0x4320,0),pose(g,3,0x5c78,0,True),pose(g,3,0x5d36,0,True),pose(g,0x15,0,0,shadow=True)]
    floats=[floating(g,i) for i in range(8)];assert [p['bob'] for p in floats]==[15,15,16,17,17,17,16,15]
    mapping={color:ink for ink,color in FIXED};mapping[0]=5;mapping[175]=7
    frames=[]
    def add(frame):
        if frame not in frames:frames.append(frame)
        return frames.index(frame)
    indices=[]
    for p in poses:
        frame=[0]*256
        for x,y,c in p['ink']:frame[y*16+x]=mapping[c]
        indices.append(add(pack4(frame)))
    pieces=[]
    for p in floats[:2]:
        # The generic D1 renderer contributes a ground shadow at +10Y.
        # Keep it at ground level while only the powder/sparkles bob.
        assert p['oam'][1]==[90,84,38,0],p['oam']
        shadow_pose=poses[3]
        # Decode all non-shadow OAM entries, retaining the complete bottle.
        colors=list(map(dac,rgb555(g.mem[0xdc50:0xdc90])));ink={}
        for sy,sx,t,f in reversed(p['oam'][:1]+p['oam'][2:]):
            tile=[*pixels(g.vram[(f>>3)&1][t*16:t*16+16]),*pixels(g.vram[(f>>3)&1][t*16+16:t*16+32])]
            for yy in range(16):
                for xx in range(8):
                    c=tile[(15-yy if f&64 else yy)*8+(7-xx if f&32 else xx)]
                    if c:ink[sx-80+xx,sy-80+yy]=mapping[colors[(f&7)*4+c]]
        parts=[]
        for x in (-8,8):
            parts.append([x,0,add(pack4([ink.get((x+px,py),0) for py in range(16) for px in range(16)]))])
        pieces.append(parts)
    data,_,_=encode(frames,ATLAS);assert ATLAS+len(data)<15500,(len(frames),len(data));raw[ATLAS:ATLAS+len(data)]=data
    raw[15368:15428]=bytes(v for b in sword_boxes() for v in b)
    raw[12408:12422]=b''.join(bytes([len(p),*[v&255 for q in p for v in q]]) for p in pieces)
    placed=entities()[1,RAW];assert [e['id'] for e in placed]==[102,45,45,134]
    raw[18552:18565]=bytes([4,128,96,102,16,16,45,16,32,45,80,64,134])
    for i,r in enumerate(records):(OUT/f'{i:02X}.bin').write_bytes(r)
    (OUT/'BOTTLE.DAT').write_bytes(b''.join(records))
    m=dict(status='source staged, native pending',index=ROOM,room=RAW,inherit_sprite_rows=list(rows),input_record_sha256=hashes,entities=placed,switch_cells=cells,switch_templates=templates,switch_transitions=transitions,background_groups=groups,poses=poses,pose_indices=indices,floating_poses=floats,floating_pieces=pieces,atlas=ATLAS,atlas_bytes=len(data),frame_count=len(frames),button_cell=58,patches=[dict(cell=c,object=o,base=16000+i*132) for i,(c,o) in enumerate(((28,0xa0),(28,0xa1),(38,0xa0),(38,0xa1),(58,0xaa)))])
    (OUT/'manifest.json').write_text(json.dumps(m,indent=2)+'\n');(OUT/'assets.h').write_text(f'#define BOTTLE_BUTTON_ROOM {ROOM}\n#define BOTTLE_BUTTON_ATLAS {ATLAS}U\n#define BOTTLE_BUTTON_POSES 12408U\n')
    import sys
    if '--install' in sys.argv:
        live=ROOT/'default/bottle';(live/'19.bin').write_bytes(raw);(live/'BOTTLE.DAT').write_bytes(b''.join(records))
        with (live/'assets.h').open('a') as f:f.write((OUT/'assets.h').read_text())
        m=json.loads((live/'manifest.json').read_text());m['button']=json.loads((OUT/'manifest.json').read_text());(live/'manifest.json').write_text(json.dumps(m,indent=2)+'\n')
    print('Staged floor-button room:',len(frames),'frames,',groups,'BG groups')
if __name__=='__main__':main()
