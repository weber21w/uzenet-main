"""Remove exact repeated animation periods; runtime commands stay unchanged."""
import struct


def compact(raw):
    total,loop,event_count,affected,maximum,verified=struct.unpack_from('<6H',raw)
    cursor=12; events={}
    for _ in range(event_count):
        frame,n=struct.unpack_from('<HH',raw,cursor); cursor+=4
        events[frame]=[struct.unpack_from('<HH',raw,cursor+i*4) for i in range(n)]
        cursor+=n*4
    assert cursor==len(raw)
    current={}; states=[]
    for frame in range(total):
        current.update(events.get(frame,[]))
        states.append(tuple(sorted(current.items())))
    tail=states[loop:]
    period=next(n for n in range(1,len(tail)+1)
                if len(tail)%n==0 and all(s==tail[i%n] for i,s in enumerate(tail)))
    last_mismatch=max((i for i in range(total-period) if states[i]!=states[i+period]),default=-1)
    first=last_mismatch+1
    final=first+period
    commands=bytearray(); count=0; max_writes=0; previous={}
    for frame,state in enumerate(states[:final]):
        patches=[(cell,ref) for cell,ref in state if frame in (0,first) or previous.get(cell)!=ref]
        if patches:
            commands.extend(struct.pack('<HH',frame,len(patches)))
            for cell,ref in patches:
                commands.extend(struct.pack('<HH',cell,ref))
            count+=1; max_writes=max(max_writes,len(patches))
        previous=dict(state)
    result=struct.pack('<6H',final,first,count,affected,max_writes,verified)+commands
    # Verify two additional periods against the untrimmed stream.
    for frame in range(total+512):
        old=frame if frame<total else loop+(frame-loop)%(total-loop)
        new=frame if frame<final else first+(frame-first)%period
        assert states[old]==states[new]
    return result,dict(source_frames=final,loop_frame=first,events=count,
                       max_map_writes_per_event=max_writes)


def compact_existing():
    import hashlib
    import json
    from pathlib import Path
    out=Path(__file__).resolve().parents[1]/'default/rooms'
    manifest=json.loads((out/'manifest.json').read_text())
    saved=0
    for row in manifest['rooms']:
        path=out/'packs'/f'{row["name"]}.RPK'
        data=path.read_bytes(); start=row['sections']['animation']['offset']
        raw,stats=compact(data[start:])
        changed=bytearray(data[:start]+raw)
        struct.pack_into('<I',changed,4,len(changed))
        struct.pack_into('<I',changed,16+10*8+4,len(raw))
        saved+=len(data)-len(changed)
        path.write_bytes(changed)
        row['sections']['animation']['bytes']=len(raw)
        row['animation'].update(stats)
        row['pack_bytes']=len(changed)
        row['sha256']=hashlib.sha256(changed).hexdigest()
        row['spi_bytes_with_default_music']=len(changed)+row['music_bytes']
        row['spi_remaining_128k']=131072-row['spi_bytes_with_default_music']
    manifest['summary']['total_pack_bytes']=sum(r['pack_bytes'] for r in manifest['rooms'])
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print(json.dumps(dict(saved_bytes=saved,summary=manifest['summary'])))


if __name__=='__main__': compact_existing()
