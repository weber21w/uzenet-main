#!/usr/bin/env python3
"""Classify WAD files relevant to DoomWireframe and report map structure/counts.

This intentionally does not claim gameplay compatibility.  It distinguishes the
classic Doom binary map layout from Strife's gameplay dialect and Doom 64's
nested extended map WADs, then reports raw geometry counts useful for deciding
whether a new converter/runtime format is required.
"""
from __future__ import annotations
import argparse, json, struct
from pathlib import Path

STD_CORE = ['THINGS','LINEDEFS','SIDEDEFS','VERTEXES','SEGS','SSECTORS','NODES','SECTORS','REJECT','BLOCKMAP']
D64_REC = {'THINGS':14,'LINEDEFS':16,'SIDEDEFS':24,'VERTEXES':4,'SEGS':12,'SSECTORS':4,'NODES':28,'SECTORS':24,'LIGHTS':6}
STD_REC = {'THINGS':10,'LINEDEFS':14,'SIDEDEFS':30,'VERTEXES':4,'SEGS':12,'SSECTORS':4,'NODES':28,'SECTORS':26}

def read_wad(path:Path):
    raw=path.read_bytes()
    if len(raw)<12 or raw[:4] not in (b'IWAD',b'PWAD'):
        raise ValueError('not an IWAD/PWAD')
    ident=raw[:4].decode('ascii'); count,dirof=struct.unpack_from('<II',raw,4)
    if dirof+count*16>len(raw): raise ValueError('truncated directory')
    lumps=[]
    for i in range(count):
        off,size,name=struct.unpack_from('<II8s',raw,dirof+i*16)
        name=name.rstrip(b'\0').decode('latin1')
        if off+size>len(raw): raise ValueError(f'lump {name} out of range')
        lumps.append({'name':name,'offset':off,'size':size})
    return raw,ident,lumps

def is_map_name(n:str):
    return (len(n)==4 and n[0]=='E' and n[1].isdigit() and n[2]=='M' and n[3].isdigit()) or (len(n)==5 and n.startswith('MAP') and n[3:].isdigit())

def count_records(sizes, rec):
    out={}
    for k,r in rec.items():
        if k in sizes:
            out[k.lower()]=sizes[k]//r if r and sizes[k]%r==0 else None
    return out

def analyze(path:Path):
    raw,ident,lumps=read_wad(path); names=[x['name'] for x in lumps]
    family='doom'
    if 'ENDSTRF' in names or 'XLATAB' in names: family='strife'
    elif 'FREEDM' in names or 'FREEDOOM' in names: family='freedm'
    # Doom64 stores each MAPxx as a lump whose payload is itself a mini WAD.
    nested=[]
    for x in lumps:
        if is_map_name(x['name']) and x['size']>=12 and raw[x['offset']:x['offset']+4] in (b'IWAD',b'PWAD'):
            nested.append(x)
    if nested: family='doom64'

    maps=[]
    if family=='doom64':
        for x in nested:
            blob=raw[x['offset']:x['offset']+x['size']]
            cnt,dirof=struct.unpack_from('<II',blob,4)
            inner=[]
            for i in range(cnt):
                off,size,name=struct.unpack_from('<II8s',blob,dirof+i*16)
                inner.append((name.rstrip(b'\0').decode('latin1'),size))
            sizes=dict(inner)
            rec=count_records(sizes,D64_REC)
            reasons=[]
            gates=[('vertexes',1023),('segs',2047),('ssectors',511),('nodes',511),('sectors',255)]
            for key,limit in gates:
                v=rec.get(key)
                if v is not None and v>limit: reasons.append(f'{key}>{limit}')
            maps.append({'name':x['name'],'container_bytes':x['size'],'records':rec,
                         'extra_lumps':[n for n,_ in inner if n in ('LEAFS','LIGHTS','MACROS')],
                         'passes_current_raw_id_gates':not reasons,'raw_gate_reasons':reasons})
    else:
        for i,x in enumerate(lumps):
            if not is_map_name(x['name']): continue
            seq=lumps[i+1:i+11]
            if len(seq)<10 or [q['name'] for q in seq]!=STD_CORE: continue
            sizes={q['name']:q['size'] for q in seq}
            maps.append({'name':x['name'],'records':count_records(sizes,STD_REC)})

    if family in ('doom','freedm'):
        compat='direct Doom-family converter input; individual maps still subject to runtime limits'
    elif family=='strife':
        compat='core geometry is classic Doom binary layout, but Thing IDs and line-special/gameplay semantics require a Strife translation layer'
    else:
        compat='requires a Doom64 nested-map/extended-record importer; LEAFS/LIGHTS/MACROS are not classic Doom map lumps'
    return {'file':path.name,'bytes':len(raw),'wad_type':ident,'family':family,'map_count':len(maps),'compatibility':compat,'maps':maps}

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--wads-dir',type=Path,required=True)
    ap.add_argument('--output',type=Path,required=True)
    a=ap.parse_args()
    results=[]
    for p in sorted(a.wads_dir.glob('*.WAD')):
        try: results.append(analyze(p))
        except Exception as e: results.append({'file':p.name,'error':str(e)})
    doc={'format':'DoomWireframe WAD compatibility scan','version':88,'wads':results}
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_text(json.dumps(doc,indent=2)+'\n')
    for r in results:
        if 'error' in r: print(f"{r['file']}: ERROR {r['error']}")
        else:
            extra=''
            if r['family']=='doom64':
                rawfit=sum(1 for m in r['maps'] if m.get('passes_current_raw_id_gates'))
                extra=f', {rawfit} pass current raw ID/count gates'
            print(f"{r['file']}: {r['family']}, {r['map_count']} maps{extra}")

if __name__=='__main__': main()
