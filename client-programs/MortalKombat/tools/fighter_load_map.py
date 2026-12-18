"""Build a conservative sector ownership map without relocating sprite data.

Unknown/non-image bytes stay shared. Aliased images and cross-fighter pose
references union their owners. Sector boundaries deliberately overfetch.
"""
import json, re, struct
from pathlib import Path
import numpy as np

def generate(out):
    out = Path(out)
    m = json.loads((out/'assets.json').read_text())
    blob = (out/'MK.DAT').read_bytes()
    poses = m['poses'] + m['combat_poses']
    owners = [1 << m['fighters'].index(p['fighter']) for p in poses]
    for key in ('sequences', 'walk_sequences', 'combat_sequences'):
        def ids(value):
            if isinstance(value, int): yield value
            else:
                for child in value: yield from ids(child)
        for fighter, group in enumerate(m[key]):
            if key=='combat_sequences' and m.get('recovery_storage')=='resident-packed':group=group[2:]
            for ident in ids(group): owners[ident] |= 1 << fighter
    for key in ('ending_sequences','movement_sequences','mechanics_sequences',
                'strike_sequences','dizzy_sequences','close_sequences','directional_jump_sequences','recovery_sequences','punch_chain_sequences','slide_recovery_sequences'):
        if key not in m:continue
        for fighter, group in enumerate(m[key]):
            for action,sequence in enumerate(group):
                if key=='mechanics_sequences' and m.get('recovery_storage')=='resident-packed' and (action in (0,2,5) or (fighter==0 and action==8) or (fighter in (2,6) and action==7)):continue
                for step in sequence: owners[step[0]] |= 1 << fighter
    for fighter, rows in enumerate(m.get('native_jump_recovery_sequences',[])):
        for step in rows:owners[step[0]] |= 1 << fighter
    for fighter, rows in enumerate(m['throw_rows']):
        for step in rows: owners[step[0]] |= 1 << fighter
    for fighter,sequence in enumerate(m.get('directional_kick_startup_sequences',[])):
        for ident in sequence:
            if ident: owners[ident] |= 1 << fighter  # Zero means live jump art.
    coverage = np.zeros(len(blob), dtype=np.uint8)
    bounds = int(re.search(r'MK_BOUNDS_OFFSET (\d+)', (out/'assets.h').read_text())[1])
    intervals = []
    for ident,p in enumerate(poses):
        if ident < len(m['poses']) and m.get('sprite_storage')!='unified-packed':
            ranges = [(m['pose_offset']+ident*3840,3840),(bounds+ident*320,320)]
        else:
            ranges = [(p['offset'],(p['width']+4)*p.get('height',84))]
        for start,size in ranges:
            if start>=len(blob):
                assert any(r['slot']<=start<start+size<=r['slot']+r['bytes'] for r in m.get('directional_jump_extra',[])+([m['punch_extra']] if 'punch_extra' in m else []))
                continue
            assert 0 <= start < start+size <= len(blob)
            coverage[start:start+size] |= owners[ident]
            intervals.append((start,size,owners[ident]))
    for record in m.get('reptile_inline_records',[]):
        a=record['offset'];n=record['bytes'];coverage[a:a+n] |= 1<<6
        intervals.append((a,n,1<<6))
    coverage[coverage==0] = 128
    if m.get('sprite_storage')=='unified-packed':
        coverage[m['packed_free_start']:m['packed_base_region'][1]]=0
        for a,z in m.get('packed_free_spans',[]):coverage[a:z]=0
    # Explicitly retain runtime descriptor tables, including reclaimed holes.
    directory = int(re.search(r'MK_POSE_DIRECTORY (\d+)', (out/'combat_assets.h').read_text())[1])
    count=len(poses) if m.get('sprite_storage')=='unified-packed' else len(m['combat_poses'])
    coverage[directory:directory+8*count] = 128
    if 'movement_table' in m:coverage[m['movement_table']:m['movement_table']+m['movement_table_bytes']]=128
    masks = [int(np.bitwise_or.reduce(coverage[a:a+512])) for a in range(0,len(blob),512)]
    runs = []
    for mask in masks:
        if runs and runs[-1][1]==mask: runs[-1][0]+=1
        else:runs.append([1,mask])
    encoded=b''.join(struct.pack('<HB',count,mask) for count,mask in runs)
    assert len(encoded)<=4096
    world=json.loads((out/'world.json').read_text())
    assert world['slot']+max(stage['bytes'] for stage in world['stages'])<=61*65536-4096
    # Byte-level dependency coverage for every pose, not just its named owner.
    for start,size,owner in intervals:
        for sector in range(start//512,(start+size-1)//512+1):
            assert masks[sector]&128 or masks[sector]&owner==owner
    sizes = [sum(min(512,len(blob)-i*512) for i,x in enumerate(masks) if x&(mask|128)) for mask in range(128)]
    (out/'fighter_load_map.h').write_text(
        f'#define MK_LOAD_MAP_BYTES {len(encoded)}UL\n'
        f'#define MK_LOAD_MAP_SLOT (61UL*65536-4096)\n'
        'typedef struct {u16 sectors;u8 mask;} MkLoadRun;\n')
    report=dict(bytes=len(encoded),runs=runs,sector_bytes=512,shared_bytes=sizes[0],
                selected_bytes=sizes,combat_bytes=len(blob),pose_dependencies=len(intervals))
    (out/'fighter-load-map.json').write_text(json.dumps(report,indent=2))
    return encoded
