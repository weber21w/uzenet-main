"""Build an optional SFA-style single-plane arena from native captured planes.

Keep animation phases and per-row foreground scroll rates. Relative motion
between overlapping planes is intentionally removed; center-camera pixels must
remain identical for every captured phase. Native WORLD.DAT stays untouched.
"""
import json
from pathlib import Path
import numpy as np

def generate(out):
    source=json.loads((out/'world.json').read_text())
    blob=(out/'WORLD.DAT').read_bytes()
    text=(out/'scroll_assets.h').read_text()
    rules=json.loads(text[text.index('={')+1:text.rindex(';')].replace('{','[').replace('}',']'))
    result=bytearray(); records=[]; rates=[]; runs=[]; offsets=[]
    def packed(a):
        a=np.concatenate((a,a[:,:160]),axis=1)
        return ((a[:,::2]<<4)|a[:,1::2]).tobytes()
    def plane(stage,desc,phase):
        start=stage['disk']+desc['base']
        a=np.frombuffer(blob[start:start+16384],np.uint8).reshape(128,128).copy()
        if desc['frame_bytes']:
            start=stage['disk']+desc['animation']+desc['sequence'][phase]*desc['frame_bytes']
            a[desc['top']:desc['bottom']]=np.frombuffer(blob[start:start+desc['frame_bytes']],np.uint8).reshape(-1,128)
        return np.stack((a>>4,a&15),axis=-1).reshape(128,256)
    for ident,stage in enumerate(source['stages']):
        frames=[]
        for phase in range(32):
            far,near=[plane(stage,d,phase) for d in stage['layers']]
            frames.append(np.where(near,near,far))
        changed=np.flatnonzero(np.any(np.stack(frames)!=frames[0],axis=(0,2)))
        top=int(changed[0]) if len(changed) else 0
        bottom=int(changed[-1])+1 if len(changed) else 0
        data=bytearray(packed(frames[0])); sequence=[]; unique={}
        for frame in frames:
            strip=packed(frame[top:bottom])
            if strip not in unique: unique[strip]=len(unique);data.extend(strip)
            sequence.append(unique[strip])
        for phase,expected in enumerate(frames):
            encoded=np.frombuffer(bytes(data[:26624]),np.uint8).reshape(128,208).copy()
            size=(bottom-top)*208
            at=26624+sequence[phase]*size
            encoded[top:bottom]=np.frombuffer(bytes(data[at:at+size]),np.uint8).reshape(bottom-top,208)
            actual=np.stack((encoded>>4,encoded&15),axis=-1).reshape(128,416)[:,:256]
            assert np.array_equal(actual,expected),(ident,phase,'precomposed artwork')
        assert len(data)<=65535
        desc=dict(base=0,animation=26624,top=top,bottom=bottom,frame_bytes=(bottom-top)*208,sequence=sequence,unique=len(unique))
        records.append(dict(stage,disk=len(result),bytes=len(data),layers=[desc]))
        result.extend(data)
        rate=[(v&15) if v>>8==1 else (v>>4)&15 for v in rules[ident]]
        # SFA-style floor depth uses the existing single read per row. The
        # distant floor stays at actor speed; nearer rows move progressively
        # faster. No extra plane, bitmap, or animation phase is loaded.
        floor=114
        for y in range(floor,128):rate[y]=4+(y-floor)*4//(127-floor)
        rates.append([[v*4 for v in rate]])
        offsets.append(len(runs));start=0
        while start<128:
            end=start+1
            while end<128 and rate[end]==rate[start]:end+=1
            runs.append((end,256+rate[start]));start=end
    assert source['slot']+max(s['bytes'] for s in records)<=61*65536
    meta=dict(source,bytes=len(result),stages=records,width=416,scroll_rates_q4=rates,background_mode='sfa-single-plane',center_camera_phase_comparisons=224)
    (out/'WORLD_FAST.DAT').write_bytes(result)
    (out/'world-fast.json').write_text(json.dumps(meta,indent=2))
    h=f'#define MK_WORLD_BYTES {len(result)}UL\n#define MK_WORLD_SLOT {source["slot"]}UL\n#define MK_WORLD_STAGES 7\n'
    h+='typedef struct {u16 base,animation,bytes;u8 top,bottom;} MkWorldLayer;\n'
    for name,key in [('offsets','disk'),('sizes','bytes')]:
        h+='static const u32 mk_world_'+name+'[7] PROGMEM={'+','.join(str(s[key])+'UL' for s in records)+'};\n'
    h+='static const MkWorldLayer mk_world_layers[7][1] PROGMEM={'+','.join('{{%d,%d,%d,%d,%d}}'%(d['base'],d['animation'],d['frame_bytes'],d['top'],d['bottom']) for s in records for d in s['layers'])+'};\n'
    h+='static const u8 mk_world_sequences[7][1][32] PROGMEM={'+','.join('{{'+','.join(map(str,s['layers'][0]['sequence']))+'}}' for s in records)+'};\n'
    seqs=[s['layers'][0]['sequence'] for s in records];assert all(v<4 for row in seqs for v in row)
    assert not any(v for i,row in enumerate(seqs) if i not in (0,1,3) for v in row);seqs=[seqs[i] for i in (0,1,3)]
    h+='static const u8 mk_world_packed[3][8] PROGMEM={'+','.join('{'+','.join(str(sum(row[t+j]<<(j*2) for j in range(4))) for t in range(0,32,4))+'}' for row in seqs)+'};\n'
    (out/'world_fast_assets.h').write_text(h)
    h='typedef struct __attribute__((packed)){u8 end;u16 info;} MkWorldRun;\n'
    h+='static const u8 mk_world_run_offsets[7] PROGMEM={'+','.join(map(str,offsets))+'};\n'
    h+='static const MkWorldRun mk_world_runs[] PROGMEM={'+','.join('{%d,%d}'%r for r in runs)+'};\n'
    (out/'scroll_fast_runs.h').write_text(h)
    return meta

if __name__=='__main__':
    m=generate(Path(__file__).resolve().parents[1]/'build/actors')
    print('single-plane world bytes:',m['bytes'])
