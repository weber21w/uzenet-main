"""Stage the crystal room and global Bottle switch-block art from source code.

No installation or bundle writes: the current full regression stays frozen.
"""
import hashlib,json
from export_bottle_stalfos import ROOT,source,pose
from export_hideout import object_tiles
from export_ladx import dac,pack4
from room_assets import rgb555
from compile_rooms import entities
from pack_sprites import encode
from export_dungeons import tail_dialogue
OUT=ROOT/'default/bottle-east';ROOM=19;RAW_ROOM=0x33
ATLAS=13568;META=15500;DIALOG=16000;PATCH=17000

def switch_art(room,inherit=None):
    a,record=source(room,inherit);g=a['g'];colors=list(map(dac,rgb555(a['palettes'][:64])))
    cells=[(i,int(obj==0xdc)) for i,obj in enumerate(a['physical']) if obj in (0xdb,0xdc)]
    if not cells:return a,record,[],[],[]
    def capture():return [object_tiles(g,cells[0][0],obj,colors) for obj in (0xdb,0xdc)]
    states={};states[0]=capture();paths={}
    for initial in (0,2):
        frames=[]
        for stage in range(1,10):
            g.r[7]=stage;g.call(0x1ed7)
            frames.append(dict(input_stage=stage,next_stage=g.read(0xd6f8),state=g.read(0xd6fb),art=capture()))
        states[initial^2]=frames[-1]['art'];paths[initial]=frames
    templates=[states[0][0],paths[0][2]['art'][0],states[2][0],states[2][1],paths[0][4]['art'][1],states[0][1]]
    transitions=[]
    for initial,frames in paths.items():
        seq=[]
        for f in frames:
            indices=[]
            for kind in (0,1):
                indices.append(next(i for i in range(kind*3,kind*3+3) if templates[i]==f['art'][kind]))
            seq.append({k:f[k] for k in ('input_stage','next_stage','state')}|dict(patches=indices))
        transitions.append(dict(initial_state=initial,frames=seq))
    return a,record,cells,templates,transitions

def repack(raw,a,templates,room,extra=(),slots=(0,1,2,3,10,11),fixed=()):
    colors=list(map(dac,rgb555(a['palettes'][:64])))
    bg=[[colors[(attr&7)*4+c] for c in tile] for attr,tile in zip(a['attrs'],a['tiles'])]
    # Preserve the established Stalfos/key inks, hero, powder and effects.
    groups=[]
    for tile in sorted(bg+[t for patch in templates+list(extra) for t in patch],key=lambda t:-len(set(t))):
        ink=set(tile)
        if any(ink<=g for g in groups):continue
        fits=[g for g in groups if len(g|ink)<=len(slots)]
        if fits:min(fits,key=lambda g:len(g|ink)).update(ink)
        else:groups.append(ink)
    assert len(groups)<=7,(room,groups)
    pal=bytearray(raw[11960:12088])
    for i,g in enumerate(groups):
        for ink,color in zip(slots,sorted(g)+[0]*8):pal[i*16+ink]=color
    # Existing actor/effect inks must survive in other rooms. Only this new
    # room needs the owl's red and the Spark's alternate yellow palette.
    if room==RAW_ROOM:
        for i in range(8):pal[i*16+4]=31;pal[i*16+12]=111
    for p in range(8):
        for ink,color in fixed:pal[p*16+ink]=color
    maps=[{c:ink for ink,c in zip(slots,sorted(g))} for g in groups]
    def pack(data):
        group=next(i for i,g in enumerate(groups) if set(data)<=g)
        return bytes([group])+pack4([maps[group][c] for c in data])
    for i,tile in enumerate(bg):
        data=pack(tile);raw[i*32:i*32+32]=data[1:];raw[11520+i]=data[0]|(a['attrs'][i]&128)
    raw[11960:12088]=pal
    payload=b''.join(pack(t) for patch in templates for t in patch)
    assert PATCH+len(payload)<18552;raw[PATCH:PATCH+len(payload)]=payload
    if extra:
        raw[16000:16000+len(extra)*132]=b''.join(pack(t) for patch in extra for t in patch)
    return len(groups)

def main():
    OUT.mkdir(exist_ok=True);records=[bytearray((ROOT/f'default/bottle/{i:02X}.bin').read_bytes()) for i in range(32)]
    input_hashes=[hashlib.sha256(r).hexdigest() for r in records];reports=[]
    for index,raw in enumerate(records):
        a,record,cells,templates,transitions=switch_art(index+0x20)
        if not cells:
            assert raw[META:META+2]!=b'BS',index
            continue
        extra=[]
        if index==18:
            colors=list(map(dac,rgb555(a['palettes'][:64])))
            extra=[object_tiles(a['g'],cell,obj,colors) for cell,obj in ((74,0x2f),(75,0x30),(74,0x8c),(75,0x08))]
        groups=repack(raw,a,templates,index+0x20,extra)
        meta=bytes([0x42,0x53,len(cells),0]+[v for cell in cells for v in cell]);assert META+len(meta)<DIALOG
        raw[META:META+len(meta)]=meta
        reports.append(dict(index=index,room=index+0x20,cells=[list(c) for c in cells],background_groups=groups,templates=templates,transitions=transitions))
    rows=bytes(source(0x31)[0]['g'].mem[0xc193:0xc197]);a,record=source(RAW_ROOM,rows);g=a['g'];placed=entities()[1,RAW_ROOM]
    assert [e['id'] for e in placed]==[66,102,22]
    poses=[pose(g,6,0x6615,i) for i in range(2)]+[pose(g,0x15,0x4320,0),pose(g,0x18,0x5df7,0)]
    frames=[];mapping={0:5,175:7,111:12,225:14,31:4}
    for p in poses:
        frame=[0]*256
        for x,y,c in p['ink']:frame[y*16+x]=mapping[c]
        frames.append(pack4(frame))
    atlas,_,_=encode(frames,ATLAS);assert ATLAS+len(atlas)<META
    raw=records[ROOM];raw[ATLAS:ATLAS+len(atlas)]=atlas
    g.write(0xfff6,RAW_ROOM);g.write(0xfff7,1);g.call(0x4a4c,0x36);hint=g.read(0xffd7);assert hint==0x8a
    dialogs=[tail_dialogue('dialog_3.asm','110'),tail_dialogue('dialog_dx.asm','28A')]
    for i,text in enumerate(dialogs):raw[DIALOG+i*160:DIALOG+(i+1)*160]=text.ljust(160,b'\0')
    props=[]
    for e in placed:
        g.setpair(0,0);g.setpair(1,e['id']);g.call(0x4871,3)
        props.append([g.read(at) for at in (0xc340,0xc350,0xc360,0xc430)])
    g.write(0xc200,40);g.write(0xc210,32);g.setpair(0,0);g.call(0x4ece,3);spark=[g.read(0xc200)-8,g.read(0xc210)-16];assert spark==[32,13]
    location=bytes([3,64,0,66,80,48,102,*spark,22]);raw[18552:18552+len(location)]=location
    for i,raw in enumerate(records):(OUT/f'{i:02X}.bin').write_bytes(raw)
    (OUT/'BOTTLE.DAT').write_bytes(b''.join(records))
    report=dict(status='source art and switch transition data staged; native interaction pending',room=RAW_ROOM,index=ROOM,
        input_record_sha256=input_hashes,switch_rooms=reports,patch_base=PATCH,metadata_base=META,atlas_base=ATLAS,atlas_bytes=len(atlas),
        inherited_sprite_rows=list(rows),inherited_from=0x31,source_poses=poses,entities=placed,entity_properties=props,
        spark_initial=spark,owl_visual_y_shift=1,owl_hint=0x200+hint,dialog_base=DIALOG,dialog_stride=160,record_bytes=len(raw))
    (OUT/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    (OUT/'assets.h').write_text(f'#define BOTTLE_EAST_ROOM {ROOM}\n#define BOTTLE_SWITCH_META {META}U\n#define BOTTLE_SWITCH_PATCH {PATCH}U\n#define BOTTLE_EAST_DIALOG {DIALOG}U\n')
    import sys
    if '--install' in sys.argv:
        live=ROOT/'default/bottle'
        for r in reports:(live/f"{r['index']:02X}.bin").write_bytes(records[r['index']])
        (live/'BOTTLE.DAT').write_bytes(b''.join(records))
        with (live/'assets.h').open('a') as f:f.write((OUT/'assets.h').read_text())
        m=json.loads((live/'manifest.json').read_text());m['east']=report;(live/'manifest.json').write_text(json.dumps(m,indent=2)+'\n')
    print('Staged crystal room, owl hint, inherited Spark/switch/statue sprites and all six global switch-block rooms; live bundle unchanged')
if __name__=='__main__':main()
