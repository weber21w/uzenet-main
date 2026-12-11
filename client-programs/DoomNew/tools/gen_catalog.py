#!/usr/bin/env python3
from __future__ import annotations
import argparse,concurrent.futures,json,os,re,subprocess,sys
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from gen_iwad_map import load_wad
from gen_episode_bundle import parse_level,SECTIONS,align

MAP_RE=re.compile(r'^E([1-4])M([1-9])$')
MAP2_RE=re.compile(r'^MAP(\d\d)$')


# should add variety, not make the wireframe renderer spend dramatically more
# time in BSP/seg traversal than the current game was tuned for.
PWAD_DETAIL_LIMITS={
    'vertexes':1100,
    'segs':1500,
    'ssectors':500,
    'nodes':500,
    'sectors':200,
}
PWAD_MIN_FAMILY_FRACTION=0.25
PWAD_BSP_DEPTH_MAX=64

PWAD_SPECS=[
    # family, argparse attribute, selector prefix, human name
    ('gothicdm','gothicdm_wad','GD','GothicDM'),
    ('dwango5','dwango5_wad','D5','DWANGO5'),
    ('dwango6','dwango6_wad','D6','DWANGO6'),
    ('pgraw','pgraw_wad','PG','PG-RAW'),
    ('requiem','requiem_wad','RQ','Requiem'),
    ('tntblood','tntblood_wad','TB','TNTBlood'),
]


def wad_maps(path:Path):
    directory,_=load_wad(path)
    names=[]
    for name,_payload in directory:
        u=name.upper()
        if MAP_RE.match(u) or MAP2_RE.match(u):names.append(u)
    # PWAD directories are not always numerically ordered (GothicDM is one
    # example).  The selector should be deterministic and intuitive.
    def key(s):
        m=MAP2_RE.match(s)
        if m:return (1,int(m.group(1)))
        m=MAP_RE.match(s);return (0,int(m.group(1)),int(m.group(2))) if m else (2,s)
    return sorted(dict.fromkeys(names),key=key)


def wad_map_stats(path:Path):
    directory,_=load_wad(path)
    out={}
    for i,(name,_payload) in enumerate(directory):
        u=name.upper()
        if not MAP2_RE.match(u):continue
        seq={n.upper():p for n,p in directory[i+1:i+11]}
        needed={'THINGS':10,'VERTEXES':4,'SEGS':12,'SSECTORS':4,'NODES':28,'SECTORS':26}
        if any(k not in seq for k in needed):continue
        row={}
        good=True
        for k,sz in needed.items():
            if len(seq[k])%sz:good=False;break
            row[k.lower()]=len(seq[k])//sz
        if good:out[u]=row
    return out


def detail_reasons(stats:dict)->list[str]:
    reasons=[]
    for k,lim in PWAD_DETAIL_LIMITS.items():
        v=stats.get(k)
        if v is not None and v>lim:reasons.append(f'{k} {v}>{lim}')
    return reasons


def reject_class(msg:str)->str:
    low=msg.lower()
    if any(k in low for k in ('overflow','exceeds','too many','out of range','<=255','one 64k','int8')):
        return 'too-large'
    return 'converter-limit'


def convert_many(candidates,work_dir:Path):
    def convert_candidate(item):
        code,family,wad,display=item
        stem=(family+'_'+code).lower()
        h=work_dir/f'{stem}.h'; b=work_dir/f'{stem}_support.bin'
        # Safe incremental cache: useful on the large PWAD catalog and also
        # allows interrupted generation to resume. Rebuild whenever the WAD or
        # converter is newer than either output.
        conv=ROOT/'tools/gen_iwad_map.py'
        if h.exists() and b.exists():
            fresh=max(wad.stat().st_mtime,conv.stat().st_mtime)
            if min(h.stat().st_mtime,b.stat().st_mtime)>=fresh:
                return code,family,h,b,None
        cmd=[sys.executable,str(conv),'--layout','hybrid',
             '--wad',str(wad),'--map',code,'--display-name',display,
             '--output',str(h),'--support-output',str(b),'--support-uze-name','DOOM.UZE']
        p=subprocess.run(cmd,text=True,capture_output=True)
        if p.returncode:
            txt=(p.stderr or p.stdout).strip()
            msg=txt.splitlines()[-1] if txt else 'conversion failed'
            return code,family,None,None,msg
        return code,family,h,b,None
    workers=min(8,max(1,os.cpu_count() or 1))
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
        return list(pool.map(convert_candidate,candidates))


def envelope(entries):
    """Return fixed native-hot map envelope for an ordered entry list."""
    levels=[parse_level(h,s,i) for i,(_c,h,s,_src,_fam) in enumerate(entries)]
    support_slot=align(max(len(l['support']) for l in levels),16)
    maxima={name:max(len(l['data'][name]) for l in levels) for name,_ in SECTIONS}
    return support_slot,maxima,envelope_size(support_slot,maxima)


def envelope_size(support_slot:int,maxima:dict)->int:
    cur=align(support_slot+80,16)
    for name,_ in SECTIONS:cur=align(cur+maxima[name],2)
    return align(cur,512)


def envelope_with(level,support_slot,maxima):
    ns=max(support_slot,align(len(level['support']),16))
    nm={name:max(maxima[name],len(level['data'][name])) for name,_ in SECTIONS}
    return ns,nm,envelope_size(ns,nm)


def native_bsp_depth(level):
    import struct
    raw=level['data']['nodes'];meta=level['meta'];memo={};active=set()
    def rec(n):
        if n in memo:return memo[n]
        if n in active:raise SystemExit('BSP cycle in converted optional map')
        if n>=meta['node_count']:raise SystemExit('bad BSP child in converted optional map')
        active.add(n);_x,_y,_dx,_dy,c0,c1=struct.unpack_from('<hhhhHH',raw,n*12)
        ds=[]
        for c in (c0,c1):
            if c&0x8000:ds.append(1)
            else:ds.append(1+rec(c))
        active.remove(n);memo[n]=max(ds);return memo[n]
    return rec(meta['bsp_root'])


def main():
    ap=argparse.ArgumentParser(description='Build the runtime-selected Doom map catalog dependency')
    ap.add_argument('--doom1-wad',type=Path,required=True)
    ap.add_argument('--doom2-wad',type=Path,required=True)
    ap.add_argument('--freedm-wad',type=Path,default=None)
    ap.add_argument('--gothicdm-wad',type=Path,default=None)
    ap.add_argument('--dwango5-wad',type=Path,default=None)
    ap.add_argument('--dwango6-wad',type=Path,default=None)
    ap.add_argument('--pgraw-wad',type=Path,default=None)
    ap.add_argument('--requiem-wad',type=Path,default=None)
    ap.add_argument('--tntblood-wad',type=Path,default=None)
    ap.add_argument('--base-map-dir',type=Path,default=ROOT/'maps')
    ap.add_argument('--base-support-dir',type=Path,default=ROOT/'data')
    ap.add_argument('--work-dir',type=Path,required=True)
    ap.add_argument('--output-header',type=Path,required=True)
    ap.add_argument('--output-bin',type=Path,required=True)
    ap.add_argument('--manifest',type=Path,required=True)
    a=ap.parse_args();a.work_dir.mkdir(parents=True,exist_ok=True)

    entries=[];rejected=[];family_summary={}
    # Preserve the already-optimized Jaguar-derived E1M1-E1M8 geometry.
    for i in range(1,9):
        code=f'E1M{i}';h=a.base_map_dir/f'doom_map_e1m{i}.h';s=a.base_support_dir/f'doom_e1m{i}_support.bin'
        if not h.exists() or not s.exists():raise SystemExit(f'missing base {code} assets')
        entries.append((code,h,s,'jaguar-derived','doom1'))

    d1=wad_maps(a.doom1_wad);d2=wad_maps(a.doom2_wad)
    official=[(m,'doom1',a.doom1_wad,m) for m in d1 if m not in {f'E1M{i}' for i in range(1,9)}]
    official += [(m,'doom2',a.doom2_wad,m) for m in d2]
    if a.freedm_wad and a.freedm_wad.exists():
        fdm=wad_maps(a.freedm_wad);official += [(m,'freedm',a.freedm_wad,'FD'+m[3:]) for m in fdm]
    else:fdm=[]
    for code,family,h,b,msg in convert_many(official,a.work_dir):
        if msg is not None:
            rejected.append({'map':code,'family':family,'reason':msg,'class':reject_class(msg)})
            print(f'skip {family}:{code}: {msg}')
        else:
            src='freedm' if family=='freedm' else 'pc-iwad';entries.append((code,h,b,src,family));print(f'add  {family}:{code}')


    # envelope. Optional PWAD maps may fill unused bytes inside it, but may not
    # enlarge the fixed slot and steal the existing 2 KiB runtime scratch.
    base_support_slot,section_max,base_image=envelope(entries)
    optional_image=base_image
    print(f'optional-map envelope: {base_image} bytes (must not grow)')

    pwad_paths={fam:getattr(a,attr) for fam,attr,_p,_h in PWAD_SPECS}
    for family,attr,prefix,human in PWAD_SPECS:
        wad=getattr(a,attr)
        if not wad or not wad.exists():
            family_summary[family]={'wad':str(wad) if wad else None,'status':'absent','maps':0,'included':0}
            continue
        maps=wad_maps(wad);stats=wad_map_stats(wad);detail=[]
        fit=[]
        for code in maps:
            rs=detail_reasons(stats.get(code,{}))
            if rs:
                rejected.append({'map':code,'family':family,'reason':'PWAD detail budget: '+', '.join(rs),'class':'detail-budget'})
                detail.append(code)
            else:fit.append(code)
        raw_fraction=(len(fit)/len(maps)) if maps else 0.0
        if maps and raw_fraction<PWAD_MIN_FAMILY_FRACTION:
            reason=f'whole WAD skipped: only {len(fit)}/{len(maps)} maps meet the conservative PWAD detail budget'
            for code in fit:rejected.append({'map':code,'family':family,'reason':reason,'class':'wad-too-detailed'})
            family_summary[family]={'wad':wad.name,'human':human,'status':'skipped-too-detailed','maps':len(maps),'detail_fit':len(fit),'included':0}
            print(f'skip {human}: {reason}')
            continue
        candidates=[(m,family,wad,prefix+m[3:]) for m in fit]
        converted=convert_many(candidates,a.work_dir)
        good=[]
        for code,_family,h,b,msg in converted:
            if msg is not None:
                rejected.append({'map':code,'family':family,'reason':msg,'class':reject_class(msg)})
                print(f'skip {family}:{code}: {msg}')
            else:good.append((code,h,b))
        final_fraction=(len(good)/len(maps)) if maps else 0.0
        if maps and final_fraction<PWAD_MIN_FAMILY_FRACTION:
            reason=f'whole WAD skipped: only {len(good)}/{len(maps)} maps survive detail + converter limits'
            for code,h,b in good:rejected.append({'map':code,'family':family,'reason':reason,'class':'wad-too-detailed'})
            family_summary[family]={'wad':wad.name,'human':human,'status':'skipped-too-detailed','maps':len(maps),'detail_fit':len(fit),'converted':len(good),'included':0}
            print(f'skip {human}: {reason}')
            continue

        accepted=0;slot_reject=0;depth_reject=0
        for code,h,b in good:
            lvl=parse_level(h,b,0)
            depth=native_bsp_depth(lvl)
            if depth>PWAD_BSP_DEPTH_MAX:
                msg=f'optional map BSP depth {depth}>{PWAD_BSP_DEPTH_MAX}; keep current AVR traversal-stack budget'
                rejected.append({'map':code,'family':family,'reason':msg,'class':'bsp-depth'})
                depth_reject+=1;print(f'skip {family}:{code}: {msg}');continue
            ns,nm,new_image=envelope_with(lvl,base_support_slot,section_max)
            if new_image>base_image:
                msg=f'optional map would grow SPI map slot {optional_image}->{new_image} and reduce runtime scratch'
                rejected.append({'map':code,'family':family,'reason':msg,'class':'spi-slot-impact'})
                slot_reject+=1;print(f'skip {family}:{code}: {msg}');continue
            entries.append((code,h,b,'pwad:'+human,family));accepted+=1
            base_support_slot,section_max,optional_image=ns,nm,new_image
            print(f'add  {family}:{code}')
        family_summary[family]={'wad':wad.name,'human':human,'status':'included','maps':len(maps),'detail_fit':len(fit),'converted':len(good),'depth_rejected':depth_reject,'slot_rejected':slot_reject,'included':accepted}

    if len(entries)>255:raise SystemExit(f'catalog has {len(entries)} entries; uint8 runtime index supports at most 255')
    codes=[e[0] for e in entries];headers=[e[1] for e in entries];supports=[e[2] for e in entries];families=[e[4] for e in entries]
    cmd=[sys.executable,str(ROOT/'tools/gen_episode_bundle.py'),'--headers',*[str(x) for x in headers],
         '--supports',*[str(x) for x in supports],'--map-codes',*codes,'--families',*families,
         '--doom1-wad',str(a.doom1_wad),'--doom2-wad',str(a.doom2_wad),
         *(['--freedm-wad',str(a.freedm_wad)] if a.freedm_wad else []),
         *sum(([f'--{attr.replace("_","-")}',str(getattr(a,attr))] for _fam,attr,_p,_h in PWAD_SPECS if getattr(a,attr)),[]),
         '--recover-spheres-wad',str(a.doom1_wad),'--output-header',str(a.output_header),'--output-bin',str(a.output_bin)]
    p=subprocess.run(cmd,text=True,capture_output=True)
    if p.stdout:print(p.stdout,end='')
    if p.returncode:
        if p.stderr:print(p.stderr,file=sys.stderr,end='')
        raise SystemExit(p.returncode)

    manifest={
        'version':88,'count':len(entries),
        'policy':{'pwad_detail_limits':PWAD_DETAIL_LIMITS,'pwad_min_family_fraction':PWAD_MIN_FAMILY_FRACTION,'pwad_bsp_depth_max':PWAD_BSP_DEPTH_MAX,
                  'optional_map_spi_image_cap':base_image},
        'included':[{'index':i,'map':c,'source':src,'family':family} for i,(c,_h,_s,src,family) in enumerate(entries)],
        'rejected':rejected,'family_summary':family_summary,
        'doom1_maps_present':d1,'doom2_maps_present':d2,'freedm_maps_present':fdm,
    }
    a.manifest.parent.mkdir(parents=True,exist_ok=True);a.manifest.write_text(json.dumps(manifest,indent=2)+'\n')
    print(f'catalog: {len(entries)} included, {len(rejected)} rejected -> {a.manifest}')

if __name__=='__main__':main()
