"""Export native somersault artwork and separate forward/backward field timing."""
import struct
from pathlib import Path

source=Path(__file__).with_name('export_strikes.py').read_text()
prefix=source[:source.index('damages=[];windows=[]')]
prefix=prefix.replace("base=m.get('strikes_base_bytes',m['asset_bytes'])", "base=m['asset_bytes']")
prefix=prefix.replace("poses=m['combat_poses'][:m.get('strikes_base_pose_count',len(m['combat_poses']))]", "poses=m['combat_poses'][:]")
exec(prefix)
assert 'directional_jump_sequences' not in m, 'Restore baseline assets before regenerating'
physics=json.loads((OUT/'physics-reference.json').read_text())
movement=[]
for f,actions in enumerate(m['movement_sequences']):
    actions=[[step[:] for step in seq] for seq in actions]
    refs=physics['fighters'][f]
    ids=[p for p,t,h in actions[3] for _ in range(t)]
    assert len(ids)==len(refs['jump_heights'])
    actions[3]=[[p,1,h|(128 if move else 0)] for p,h,move in zip(ids,refs['jump_heights'],refs['jump_moves'])]
    movement.append(actions)
directional=[]
def word(b,a):return struct.unpack_from('<H',b,a)[0]
def fixed(b,a):return word(b,a)*65536+word(b,a+2)
for f,(name,origin) in enumerate(zip(m['fighters'],m['walk_origins'])):
    references=[];native_frames={}
    for direction in ('forward','backward'):
        folder=ROOT/'build'/f'physics-{name}-{direction}-clear'
        previous=(folder/'002339.wram').read_bytes()
        floor=fixed(previous,0xcb4c);idle=word(previous,0xcab4)
        started=False;seq=[];heights=[];moves=[];images=[]
        for t in range(2340,2420):
            path=folder/f'{t:06d}.vdp';ram=path.with_suffix('.wram').read_bytes()
            action=word(ram,0xcab4)
            if started and action==idle:break
            started|=action!=idle
            v=VDP(path)
            root=word(ram,0xcb48)
            hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs
            x=root+hs-origin['x_calibration'];y=origin['crop_top']-63
            sprites=[s for s in v.sprites() if s['palette']==0 and s['w']>=16]
            canvas=Image.new('RGBA',(768,256))
            for sp in reversed(sprites):canvas.alpha_composite(sp['image'],(sp['x']+224,sp['y']+104-word(ram,0xcb4c)))
            a=np.asarray(canvas.crop((x+96,y,x+416,y+217)).resize((160,124),Image.Resampling.NEAREST)).astype(int)
            q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
            pixels=lookup[q].astype(np.uint8);pixels[a[:,:,3]==0]=0
            key=word(ram,0xcaf6)
            if key not in native_frames:native_frames[key]=add_pose(pixels,name,'jump-'+direction,t)
            pose=native_frames[key]
            height=max(0,(floor-fixed(ram,0xcb4c))*4//(7*65536))
            delta=(fixed(ram,0xcb48)-fixed(ram,0xcc48))-(fixed(previous,0xcb48)-fixed(previous,0xcc48))
            assert delta in (0,3*65536 if direction=='forward' else -3*65536)
            move=int(delta!=0);heights.append(height);moves.append(move)
            seq.append([pose,1,height|(move<<7)]);previous=ram
            images.append(Image.fromarray(colors[pixels].astype(np.uint8)))
        assert sum(moves)==40 and max(heights)==45
        movement[f].append(seq)
        references.append(dict(direction=direction,heights=heights,moves=moves,fields=len(seq),poses=[s[0] for s in seq]))
        images[0].save(OUT/f'{name}-jump-{direction}.gif',save_all=True,append_images=images[1:],duration=17,loop=0)
    directional.append(references)
print('New art bytes',len(blob)-base,'new descriptors',len(poses)-original_count,flush=True)

# Reuse only explicitly retired stage/teleport storage, excluding every live
# image and table. Neither the audio base nor the resident asset size moves.
regions=[(4096,30976),(964000,966296),tuple(m['teleport_reuse_region']),(m['pose_directory_base'],m['fatality_banner_base']),(m['close_directory'],m['throws_base_bytes'])]
# Retire only descriptors with no remaining table or source reference.
refs=set()
for key in ('ending_sequences','movement_sequences','mechanics_sequences','strike_sequences','dizzy_sequences','close_sequences'):
    for actions in m[key]:
        for seq in actions:refs.update(s[0] for s in seq)
for rows in m['throw_rows']:refs.update(s[0] for s in rows)
for path in list(OUT.glob('*.h'))+list((ROOT/'actor_video').glob('*.c'))+list((ROOT/'actor_video').glob('*.inc')):
    # The late combat-art pass reassigns retired ID 644 to Scorpion's kick.
    # Ignore only that explicit late reference, never a pose-table dependency.
    if path.name=='combat_art_fixes.h':continue
    text=path.read_text()
    if path.name=='mechanics.inc':text=text.replace('return f<6?745+f:644;', 'return 0;')
    refs.update(map(int,re.findall(r'\b\d+\b',text)))
retired=[]
for ident in [644,648,649,650,651,655,656,657,660,661,662,663,667,671,672,673,677,678,679,680,834,835,836,837,838,874]:
    assert ident not in refs, ('Referenced retired pose',ident)
    p=poses[ident-base_count];regions.append((p['offset'],p['offset']+(p['width']+4)*p.get('height',84)))
    retired.append(ident);poses[ident-base_count]=dict(poses[0])
extra_regions=[(4047056,4063032),(4100980,4128768)]
regions+=extra_regions
merged=[]
for lo,hi in sorted(regions):
    if merged and lo<=merged[-1][1]:merged[-1][1]=max(hi,merged[-1][1])
    else:merged.append([lo,hi])
regions=merged
occupied=[]
for p in poses:
    if p['offset']<base:occupied.append((p['offset'],p['offset']+(p['width']+4)*p.get('height',84)))
free=[]
for lo,hi in regions:
    mask=np.ones(hi-lo,dtype=bool)
    for a,b in occupied:
        if b>lo and a<hi:mask[max(0,a-lo):min(hi,b)-lo]=False
    start=None
    for i,value in enumerate(np.append(mask,False)):
        if value and start is None:start=lo+i
        if not value and start is not None:free.append([start,lo+i]);start=None
allocated={};new_bytes=0;extra=[bytearray() for _ in extra_regions]
def allocate(data):
    global new_bytes
    for span in free:
        if span[1]-span[0]>=len(data):
            a=span[0];span[0]+=len(data)
            if a<base:blob[a:a+len(data)]=data
            else:
                slot=next(i for i,(lo,hi) in enumerate(extra_regions) if lo<=a<a+len(data)<=hi)
                assert a==extra_regions[slot][0]+len(extra[slot])
                extra[slot].extend(data)
            new_bytes+=len(data);return a
    raise AssertionError(('Insufficient reclaimed storage',len(data),free))
for p in sorted(poses[original_count:],key=lambda p:-(p['width']+4)*p['height']):
    old=p['offset']
    if old<base:continue
    if old not in allocated:allocated[old]=allocate(bytes(blob[old:old+(p['width']+4)*p['height']]))
    p['offset']=allocated[old]
del blob[base:]
directory=m['throw_directory']
data=b''.join(struct.pack('<IBbBb',p['offset'],p['width'],p['x_offset'],p.get('height',84),p.get('y_offset',0)) for p in poses)
blob[directory:directory+len(data)]=data
table=directory+len(data);flat=[];offsets=[];lengths=[]
for actions in movement:
    offsets.append([]);lengths.append([])
    for seq in actions:
        runs=[]
        for pose,ticks,h in seq:
            if runs and runs[-1][0]==pose and runs[-1][2]==h:runs[-1][1]+=ticks
            else:runs.append([pose,ticks,h])
        offsets[-1].append(len(flat));lengths[-1].append(len(runs));flat.extend(runs)
data=b''.join(struct.pack('<HBB',*r) for r in flat)
assert table+len(data)<=964000
blob[table:table+len(data)]=data
(OUT/'movement_assets.h').write_text('typedef struct {u16 pose;u8 ticks,height;} MkMovementStep;\n'+f'#define MK_MOVEMENT_TABLE {table}UL\n'+
    'static const u16 mk_movement_offsets[7][6] PROGMEM={'+','.join('{'+','.join(map(str,a))+'}' for a in offsets)+'};\n'+
    'static const u8 mk_movement_lengths[7][6] PROGMEM={'+','.join('{'+','.join(map(str,a))+'}' for a in lengths)+'};\n')
m.update(reclaimed_sprite_regions=regions,combat_poses=poses,directional_jump_sequences=[a[4:] for a in movement],movement_runtime_sequences=movement,
         movement_table=table,movement_table_bytes=len(data),directional_jump_reference=directional,retired_jump_pose_ids=retired)
front=bytearray((OUT/'FRONT.DAT').read_bytes());extras=[];header=''
for i,chunk in enumerate(extra):
    extras.append(dict(disk=len(front),slot=extra_regions[i][0],bytes=len(chunk)))
    for key,value in extras[-1].items():header+=f'#define MK_JUMP_EXTRA{i}_{key.upper()} {value}UL\n'
    front.extend(chunk)
m['directional_jump_extra']=extras
(OUT/'directional_jump_assets.h').write_text(header)
(OUT/'FRONT.DAT').write_bytes(front)
p=OUT/'front_assets.h';p.write_text(re.sub(r'MK_FRONT_BYTES \d+',f'MK_FRONT_BYTES {len(front)}',p.read_text()))
p=OUT/'frontend.json';front_meta=json.loads(p.read_text());front_meta['bytes']=len(front);front_meta['directional_jump_extra']=extras;p.write_text(json.dumps(front_meta,indent=2))
(OUT/'MK.DAT').write_bytes(blob);(OUT/'assets.json').write_text(json.dumps(m,indent=2))
(OUT/'directional-jumps.json').write_text(json.dumps(dict(fighters=directional,art_bytes=new_bytes,table_bytes=len(data)),indent=2))
physics['remaining_approximations']=[note for note in physics['remaining_approximations'] if note!='Neutral jump artwork is reused for directional jumps']
physics['directional_jump_reference']='assets.json:directional_jump_reference'
(OUT/'physics-reference.json').write_text(json.dumps(physics,indent=2))
print('Allocated',new_bytes,'movement table',len(data),'directory',len(poses)*8,flush=True)
