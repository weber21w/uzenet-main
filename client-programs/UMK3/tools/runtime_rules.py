"""Shared immutable port tables, loaded from the single embedded front bank.

These are the former C flash tables byte for byte. Keep the native source
exports independent; this only changes storage on the ATmega644.
"""
import json,re,struct


def payload(oil,pairs):
    tables={}
    traits=[(0,3,0,0,45,3,8,2,45,27,0),(1,9,38,47,45,3,8,3,-13,0,0),
        (2,12,0,0,45,3,8,4,-13,0,0),(5,8,-19,40,45,6,8,15,-13,0,oil*17),
        (3,12,0,0,40,4,7,6,-13,0,0),(4,8,5,38,45,3,8,7,-13,0,oil*17),
        (6,9,25,27,45,3,8,17,-13,0,0),(7,6,0,34,45,6,8,18,-13,0,oil*17)]
    from source_run import audio,RUN_VOICE_BASE
    groups=audio()['groups']
    traits=[t[:5]+(RUN_VOICE_BASE+groups[t[0]],)+t[6:] for t in traits]
    tables['fighters']=b''.join(struct.pack('<BBbbBBBBbbB',*t) for t in traits)
    from source_cpu import odds
    tables['cpu_odds']=odds()
    tables['cpu_plans']=bytes((32,64,66,32,64,66,32,0,129,32,0,129,32,0,129,32,0,129,
        64,0,80,128,32,40,128,0,130,128,0,130,128,0,129,128,0,144,
        32,64,65,32,64,66,64,0,65,128,0,144))
    tables['reaction_shakes']=bytes((0,0,0,0,0x46,0,0x06,0x40,0x04,0x04,0x44,0,0,0,0,0,
        0x66,0x08,0x05,0,0x66,0x66,0x6a,0x66,0x04))
    tables['corner_threshold']=bytes((255,255,31,17,241,242,241,255,240,255,17,255,17,255,31,63,255,255,255,255,255,255,31,241,241,63,241,255,255))
    tables['pair_rules']=struct.pack('<5I',*pairs)
    tables['blood_spans']=bytes((24,42,0,42,6,24,6,48))
    tables['blood_nibbles']=bytes((0,15,240,255,0,240,15,255))
    tables['ice']=bytes((0,1)+ (3,)*13 +(15,))
    tables['world_speeds']=bytes((2,4,5,6,8,12,14,16,20))
    tables['cpu_buttons']=struct.pack('<4H',2,1,512,256)
    tables['directions']=bytes((16,128,32,64))
    tables['roster']=bytes((1,2,3,5,6,4,7,8))
    blob=b'';meta={}
    for name,data in tables.items():meta[name]=dict(offset=len(blob),bytes=len(data));blob+=data
    assert len(blob)==280
    return blob,meta


def split_native_cpu_tables(data,meta,run_metadata=None):
    """Keep obsolete adapted CPU tables cold; native code replaces their users."""
    resident=b'';cold=b'';warm_meta={};cold_meta={}
    for name,record in meta.items():
        part=data[record['offset']:record['offset']+record['bytes']]
        if name in ('cpu_odds','cpu_plans','cpu_buttons'):
            cold_meta[name]=dict(offset=len(cold),bytes=len(part));cold+=part
        else:
            warm_meta[name]=dict(offset=len(resident),bytes=len(part));resident+=part
    assert len(resident)==295 and len(cold)==65 and len(data)==360
    if run_metadata is not None:
        from source_native_cpu_run import plan
        tail=plan(run_metadata)['smoke_tail']
        warm_meta['cpu_run_tail']=dict(offset=len(resident),bytes=len(tail))
        resident+=tail;cold=bytes(360-len(resident));cold_meta={}
    return resident+cold,warm_meta,cold_meta


def export(out,oil,front_offset):
    pairs=[]
    for filename,name in [('psx_bike_assets.h','PSX_BIKE_RULES'),('psx_leg_assets.h','PSX_LEG_RULES'),
                          ('psx_liu_bike_assets.h','PSX_LIU_BIKE_RULES'),('psx_clone_assets.h','PSX_CLONE_RULES'),
                          ('psx_air_slam_assets.h','PSX_AIR_SLAM_OWNER')]:
        # Sonya's existing exporter calls this file psx_sonya_bike_assets.h.
        p=out/filename
        if not p.exists():
            matches=[q for q in out.glob('*.h') if re.search(r'#define '+name+r'\s+\d+UL',q.read_text())]
            assert len(matches)==1,(name,matches);p=matches[0]
        pairs.append(int(re.search(r'#define '+name+r'\s+(\d+)UL',p.read_text())[1]))
    data,meta=payload(oil,pairs)
    for filename,name,width,shape in [
        ('psx_collision_assets.h','psx_ground',1,'const u8 *'),
        ('psx_ground_assets.h','psx_idle_fields',1,'const u8 *'),
        ('psx_combo_assets.h','psx_combo_starts',1,'const u8 *'),
        ('psx_combo_assets.h','psx_combo_roots',1,'const u8 (*)[2]'),
        ('psx_movement_assets.h','psx_walk_q12',2,'const u16 *'),
        ('psx_combo_message.h','psx_combo_slide',1,'const u8 *')]:
        p=out/filename;text=p.read_text()
        match=re.search(r'static const u(?:8|16) '+name+r'\[[^;]+;',text)
        assert match,(filename,name)
        values=[int(v) for v in re.findall(r'-?\d+',match[0].split('=',1)[1])]
        part=struct.pack('<'+('H' if width==2 else 'B')*len(values),*values)
        meta[name]=dict(offset=len(data),bytes=len(part));data+=part
        text=text[:match.start()]+f'#define {name} (({shape})(runtime_rules+MK_RULE_{name.upper()}))'+text[match.end():]
        p.write_text(text)
    assert len(data)==360
    run_metadata=json.loads((out/'run.json').read_text())
    data,meta,cold_meta=split_native_cpu_tables(data,meta,run_metadata)
    resident_bytes=sum(r['bytes'] for r in meta.values())
    from source_native_cpu_run import header
    (out/'native_cpu_run_assets.h').write_text(header(run_metadata))
    lines=['#pragma once',f'#define MK_RUNTIME_FRONT {front_offset}UL',f'#define MK_RUNTIME_BYTES {resident_bytes}']
    from source_cpu import definitions,export as export_cpu
    lines+=definitions();export_cpu(out)
    lines += [f'#define MK_RULE_{name.upper()} {r["offset"]}' for name,r in meta.items()]
    (out/'runtime_assets.h').write_text('\n'.join(lines)+'\n')
    (out/'runtime-rules.json').write_text(json.dumps(dict(front_offset=front_offset,bytes=resident_bytes,tables=meta,cold_cpu_tables=cold_meta,cold_offset=front_offset+resident_bytes),indent=2)+'\n')
    return data
