"""Independent native windup objects in the existing shot-directory format."""
import hashlib,json,struct
from source_forming import program
from source_object_flags import SOURCE

FIELDS=40
KINDS=((0,0,'knife'),(1,1,'ice'),(2,2,'rings'),(3,3,'high'),
       (8,1,'sky'),(9,3,'air'),(10,3,'low'))

def export(out,sources,casts,shots,shot_record,allocate):
    roots=[0]*12;records=[];reuse={}
    for slot,engine in ((0,1),(1,2),(2,3),(3,5)):
        shot=next(q for q in shots if q['engine_slot']==engine)
        for raw,picture in zip(shot['raw_frames'],shot['pictures']):
            reuse[slot,raw,shot['palette_sha256']]=picture
    for index,slot,kind in KINDS:
        fighter=sources[slot];p=program(fighter,kind)
        assert len(p['poses'])<FIELDS and p['poses'][0] is None
        # GMO selects a palette at creation. Low/air's first visible frame
        # is already the successor, so it cannot select that palette.
        initial=next((e['created_pose'] for e in p['events'] if e['created']),
                     fighter.animation(55)[0] if kind=='knife' else None)
        assert initial is not None
        palette=fighter.frame_palette(initial)
        palette_hash=hashlib.sha256(struct.pack('<%dH'%len(palette),*palette)).hexdigest()
        pictures={};plane=[]
        for pose in p['poses']+[None]*(FIELDS-len(p['poses'])):
            if pose is None:plane.append(bytes(11));continue
            key=slot,pose,palette_hash
            if key not in reuse:
                q=shot_record(fighter,[pose],palette,18+index,1,0,track_palette=False)
                reuse[key]=q['pictures'][0]
            picture=reuse[key];pictures[pose]=picture
            plane.append(struct.pack('<IBBhbh',picture['offset'],picture['width'],picture['height'],
                                     *picture['origin'],picture['bound_left']))
        assert plane[0]==plane[-1]==bytes(11),'Entry and capped terminal records must both be empty'
        roots[index]=allocate(b''.join(plane))
        frames,length,release=casts[index]
        records.append(dict(index=index,slot=slot,program=p,frames=frames,length=length,
                            release=release,pictures=pictures,palette_sha256=palette_hash,
                            initial_palette_frame=initial,directory=roots[index],stored_orientations=1))
    report=dict(runtime_enabled=True,programs=records,forming_fields=FIELDS,record_bytes=11,
                cast_pointer_format='low24 body-stream address; high8 forming directory ID, or zero',
                source_sha256={n:hashlib.sha256((SOURCE/n).read_bytes()).hexdigest()
                               for n in ('MKANI.C','MKANI.H','MKZAP.C','MKUTIL.C')},
                source='MKANI SLADD/SLANI/SLANI_SLEEP/double_next_a9; MKZAP supported projectile casters; supplied PS1 scripts',
                storage='One bitmap orientation, mirrored by the inherited SPI blitter; reuse flight pictures where possible',
                palette_statistics='New forming art does not retrain the existing shared fighter/arena palette',
                scope='Caster-side artwork, source-visible field sequence and matched roots; not a full retail gameplay parity claim')
    (out/'forming.json').write_text(json.dumps(report,indent=2)+'\n')
    return roots

def shot_phases(shots):
    """The old linked selector's complete byte domains, stored in SPI.

    Active flight uses projectile_age; sky ice and ended shots use sky_break.
    Sektor's velocity-dependent angle still uses its native C implementation.
    """
    metadata=[];payload=[]
    for kind in range(19):
        q=next((q for q in shots if q['engine_slot']==kind),None)
        if q:
            assert 1<=q['frames']<=16 and 1<=q['animation_rate']<=4
            m=((q['frames']-1)<<2)|(q['animation_rate']-1)
        else:m=0
        if kind<18:metadata.append(m)
        count=m>>2;rate=(m&3)+1
        for age in range(256):
            if kind==4:phase=1+int(((age&127)-1)/3) if age else 0
            elif kind==18:phase=int((age-1)/4)
            elif age<2 or not count:phase=0
            else:
                n=(age-2)//rate
                phase=min(n+1,count) if kind==2 else 1+n%count
            payload.append(phase)
    return bytes(payload),metadata
