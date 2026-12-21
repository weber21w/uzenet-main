"""Append taunt playback to the existing sequence bank without moving its ABI."""
import json
from pathlib import Path
import struct

ROOT=Path(__file__).resolve().parents[1]
TAUNT_MOVE=98
TAUNT_HEADER_OFFSET=98*6

def append_taunt(name,bank,attributes):
    source=ROOT/'assets/resources/combat/taunts.json'
    if not source.exists():return bank
    record=json.loads(source.read_text())['fighters'].get(name)
    if record is None:return bank
    # Existing per-bank cue tails are replaced by the same-size global cue
    # directory at packaging. Keep their first sixteen unused bytes as this header.
    bank=bytearray(bank)
    header=attributes+TAUNT_HEADER_OFFSET
    if len(bank)<header+16:bank.extend(bytes(header+16-len(bank)))
    combat=len(bank)
    bank.extend(b''.join(bytes.fromhex(r) for r in record['combat']))
    bank.extend(bytes(-(len(bank)-392)%5))
    first=(len(bank)-392)//5
    bank.extend(b''.join(struct.pack('<BBbBB',*f) for f in record['frames']))
    cues=record['voice_cues']+[[0,255]]*(2-len(record['voice_cues']))
    struct.pack_into('<HHHBBBB',bank,header,first,len(record['frames']),combat,*[v for c in cues for v in c])
    assert len(bank)<65536,(name,len(bank))
    return bytes(bank)

AIR_POINTER_OFFSET=10
AIR_HEADER_BYTES=54
AIR_NODE_BYTES=107

def append_air_throw(name,bank,attributes):
    source=ROOT/'assets/resources/combat/air-throws.json'
    record=json.loads(source.read_text())['fighters'].get(name) if source.exists() else None
    bank=bytearray(bank)
    pointer=attributes+TAUNT_HEADER_OFFSET+AIR_POINTER_OFFSET
    assert pointer+2<=len(bank)
    struct.pack_into('<H',bank,pointer,len(bank) if record else 0)
    if record is None:return bytes(bank)
    start=len(bank);pcs=sorted(map(int,record['nodes']))
    index={pc:i for i,pc in enumerate(pcs)}
    roots=record['roots']
    bank.extend(struct.pack('<bBbBHBBBBhhhh',*record['acquisition'],start+AIR_HEADER_BYTES,
        index[roots['2']],index[roots.get('6',roots['2'])],index[roots.get('8',roots['2'])],record['damage'],*record['launch_velocity']))
    for jump in record['jumps']:bank.extend(struct.pack('<hhhhhh',*jump['initializer']))
    assert len(bank)-start==AIR_HEADER_BYTES
    for pc in pcs:
        node=record['nodes'][str(pc)]
        bank.extend(bytes([node['pose'],node['duration'],node['flags'],index[node['next']]]))
        bank.extend(bytes.fromhex(node['combat']))
        bank.extend(bytes(v for row in node['attachments'] for v in row))
    assert len(bank)==start+AIR_HEADER_BYTES+len(pcs)*AIR_NODE_BYTES
    assert len(bank)<65536,(name,len(bank))
    return bytes(bank)

def append_jump_seed(name,bank,attributes):
    source=ROOT/'assets/resources/combat/jump-seeds.json'
    if not source.exists():return bank
    record=json.loads(source.read_text())['fighters'][name]
    bank=bytearray(bank);header=attributes+TAUNT_HEADER_OFFSET
    struct.pack_into('<H',bank,header+12,len(bank))
    struct.pack_into('<H',bank,header+14,0) # Reserved Custom Combo directory.
    for jump in record['jumps']:bank.extend(struct.pack('<hhhhhh',*jump['initializer']))
    assert len(bank)<65536,(name,len(bank))
    return bytes(bank)

CUSTOM_DIRECTORY_BYTES=100*4
CUSTOM_HEADER_BYTES=CUSTOM_DIRECTORY_BYTES+18+100*4

def append_custom(name,bank,attributes):
    """Parallel source timelines; ordinary directory/frame ABI stays intact."""
    source=ROOT/'assets/resources/combat/custom-playback.json'
    if not source.exists():return bank
    record=json.loads(source.read_text())['fighters'][name]
    bank=bytearray(bank);directory=len(bank)
    if name in ('ryu','ken'):
        # The legacy engine never consumes these ordinary action rows. The
        # mode sequence path needs explicit defaults rather than zero-filled
        # shot IDs/contact counts. Existing legacy projectile strengths are
        # 3..5; their original reader remains the projectile owner.
        for move in range(96):
            action=[0,0,255,0,255,1]
            if 30<=move<33:action[4:]=[move-27,move-27]
            bank[attributes+move*6:attributes+(move+1)*6]=bytes(action)
    struct.pack_into('<H',bank,attributes+TAUNT_HEADER_OFFSET+14,directory)
    bank.extend(bytes(CUSTOM_HEADER_BYTES))
    bank[directory+418:directory+818]=bytes([0,255,0,255])*100
    combat=len(bank);bank.extend(b''.join(bytes.fromhex(r) for r in record['combat']))
    combat_ids={r:i for i,r in enumerate(record['combat'])}
    # Reaction shapes share this same directory. Keep compact source scripts
    # in the retained resource, and expand durations only in the SPI bank.
    reactions={}
    for move,reaction in record['reactions'].items():
        frames=[]
        for entry in reaction['entries']:
            if entry['combat'] not in combat_ids:
                combat_ids[entry['combat']]=len(combat_ids)
                bank.extend(bytes.fromhex(entry['combat']))
            frame=[entry['pose'],0,0,0,combat_ids[entry['combat']]]
            frames.extend([frame]*min(entry['duration'],1 if entry['duration']==255 else 64))
        reactions[int(move)]=frames
    assert len(combat_ids)<=256,(name,len(combat_ids))
    bank.extend(bytes(-(len(bank)-392)%5))
    first=(len(bank)-392)//5;metadata=[]
    for move in sorted(set(map(int,record['profiles']))|reactions.keys()):
        at=(len(bank)-392)//5
        if move in reactions:
            frames=reactions[move];meta=[[8,0,0]]*len(frames)
        else:
            p=record['profiles'][str(move)];frames=[f[:] for f in p['frames']]
            meta=[[m[0],m[1],s[12]] for m,s in zip(p['metadata'],p['source'])]
            if move in (3,4,5):meta=[[8,0,0]]*len(frames)
            if 18<=move<30:
                # Sequence air normals read age13 on their entry update.
                # The overlay counter is incremented for the following read.
                # One shared virtual
                # prefix keeps this established input/overlay ABI unchanged.
                at-=12
                for m in meta:m[0]=8;m[2]=0
                frames.append([frames[-1][0],0,0,0,frames[-1][4]])
                meta.append([8,0,0])
            if name=='m-bison' and 78<=move<82:
                for frame,m in zip(frames,meta):
                    if frame[3]&128:m[2]=0
        count=len(frames)+(12 if 18<=move<30 else 0)
        struct.pack_into('<HH',bank,directory+move*4,at,count)
        bank.extend(b''.join(struct.pack('<BBbBB',*f) for f in frames))
        metadata.extend(meta)
    # Custom cues96..98 are unused (Alpha Counters/taunts use their ordinary
    # directories). Their four-byte rows hold the three air-startup profiles.
    for direction,p in enumerate(record['airborne_startup']):
        at=(len(bank)-392)//5
        struct.pack_into('<HH',bank,directory+802+direction*4,at,len(p['frames']))
        bank.extend(b''.join(struct.pack('<BBbBB',*f) for f in p['frames']))
        metadata.extend([[8,0,0]]*len(p['frames']))
    for move,entries in record['ordinary_air_normals'].items():
        move=int(move);position=move+24 if move<27 else move-27
        assert position not in record['profiles'] and str(position) not in record['profiles']
        at=(len(bank)-392)//5;frames=[]
        for entry in entries:
            frames.extend([[entry['pose'],1,0,entry['runtime_flags'],entry['combat']]]*(1 if entry['duration']==255 else entry['duration']))
        recovery=record.get('air_recovery',{}).get(str(move))
        if recovery:
            frames.append([recovery['pose'],1,0,0,recovery['combat']])
        frames.append([frames[-1][0],0,0,0,frames[-1][4]])
        struct.pack_into('<HH',bank,directory+position*4,at-12,len(frames)+12)
        bank.extend(b''.join(struct.pack('<BBbBB',*f) for f in frames))
        metadata.extend([[8,0,0]]*len(frames))
    meta_at=len(bank)
    bank.extend(b''.join(struct.pack('<BBh',*m) for m in metadata))
    # Reuse the unused96..98 directory rows for twelve recovery delays.
    # The old combat pointer is redundant (combat always follows byte818).
    recovery=record.get('air_recovery',{})
    if recovery:
        common={(v['pose'],v['combat'])for v in recovery.values()}
        assert len(common)==1,(name,'Air recovery needs multiple resume shapes')
        bank[directory+400:directory+402]=bytes(common.pop())
        for move,v in recovery.items():
            assert 0<=v['delay']<64
            bank[directory+384+int(move)-18]=v['delay']+1
    struct.pack_into('<HH',bank,directory+402,first,meta_at)
    bank[directory+406:directory+418]=bytes(record['drift_table'])
    assert len(bank)<65536,(name,len(bank))
    return bytes(bank)
