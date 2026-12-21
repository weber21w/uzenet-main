"""Preload only the selected arcade execution without removing source frames."""
from pathlib import Path
import concurrent.futures,hashlib,json,multiprocessing,os,pickle,struct
from samsho4_storage import share_rows
from samsho4_bounds import compress as compress_bounds

def pose_roles(exporter):
    body=set();effects=set()
    for fighter in getattr(exporter,'weapon_paths',[]):
        for path in fighter:
            effects.update(struct.unpack_from('<H',path,n)[0]&32767 for n in range(0,len(path),7))
    for row in getattr(exporter,'heal_fx',[]):
        effects.update(pose for a,b,_,_ in row for pose in (a,b) if pose!=65535)
    if hasattr(exporter,'art_paths'):
        from samsho4_arts import path_poses
        for fighter in range(len(exporter.art_paths)):effects.update(path_poses(exporter,fighter))
    for offset in range(0,len(exporter.frames),41):
        body.add(struct.unpack_from('<H',exporter.frames,offset+1)[0])
        if exporter.frames[offset+5]&32:
            for position in (31,36):
                pose=struct.unpack_from('<H',exporter.frames,offset+position)[0]
                if pose!=65535:effects.add(pose&32767)
    return dict(body=body,effects=effects)

def memberships(exporter,counts):
    frame=exporter.frames
    def poses(clips):
        result=set()
        for clip in clips:
            first,count=exporter.clips[clip]
            for offset in range(first*41,(first+count)*41,41):
                result.add(struct.unpack_from('<H',frame,offset+1)[0])
                if frame[offset+5]&32:
                    for field in (31,36):
                        pose=struct.unpack_from('<H',frame,offset+field)[0]
                        if pose!=65535:result.add(pose&32767)
        return result
    result=[]
    bases=[x[0] for x in exporter.profiles]+[len(exporter.clips)]
    for fighter in range(len(counts)):
        specific=set(exporter.execution_clips[fighter])
        for pair in exporter.execution_reactions[fighter]:specific.update(pair)
        specific.discard(255)
        common=poses(set(range(bases[fighter],bases[fighter+1]))-{bases[fighter]+i for i in specific})
        if hasattr(exporter,'heal_fx'):
            common.update(p for a,b,_,_ in exporter.heal_fx[fighter] for p in (a,b) if p!=65535)
        for path in getattr(exporter,'weapon_paths',[[] for _ in counts])[fighter]:
            common.update(struct.unpack_from('<H',path,n)[0]&32767 for n in range(0,len(path),7))
        if hasattr(exporter,'art_paths'):
            from samsho4_arts import path_poses
            common.update(path_poses(exporter,fighter))
        variants=[]
        for opponent in range(len(counts)):
            selected={exporter.execution_clips[fighter][opponent],*exporter.execution_reactions[fighter][opponent]}
            selected.discard(255)
            variants.append(common|poses(bases[fighter]+i for i in selected))
        result.append(variants)
    return result


_FLAT=_ACTIVE=_COUNTS=_STARTS=_BODY=_TRIM=_CACHE=_KEY=_OFFSET=None

def _pack_fighter(fighter):
    paths=[_CACHE/f'{fighter}-{opponent}-{_KEY}.pkl' for opponent in range(len(_COUNTS))]
    if all(p.exists() for p in paths):return [pickle.loads(p.read_bytes()) for p in paths]
    first=_STARTS[fighter];count=_COUNTS[fighter]
    # Each controller already loads its own descriptor table. Let each costume
    # choose its own row locations instead of forcing both palettes to share
    # offsets. Costume two is needed only by the mirrored matchup.
    source=_FLAT[4][fighter]
    local=(_FLAT[0],{},_FLAT[2][first*14:(first+count)*14],[_FLAT[3][fighter]],[[source[0],source[0]]],b'',[],b'')
    body={p-first for p in _BODY if first<=p<first+count}
    trim={p-first for p in _TRIM if first<=p<first+count}
    baseline=dict(poses=body,trim_poses=trim,counts=[count],active={p-first for p in _ACTIVE[fighter][11]},retain_seed=True)
    os.environ.pop('SAMSHO4_EXPORT_CHECKPOINT',None)
    share_rows(local,_OFFSET,baseline)
    results=[]
    for opponent,path in enumerate(paths):
        if path.exists():results.append(pickle.loads(path.read_bytes()));continue
        active={pose-first for pose in _ACTIVE[fighter][opponent]}
        assert all(0<=pose<count for pose in active),(fighter,opponent,'Pose outside fighter bank')
        packed,report=share_rows(local,_OFFSET,dict(poses=body,trim_poses=trim,counts=[count],active=active,seed=baseline['seed_result']))
        pixels=packed[4][0];second=packed[2];second_bounds=packed[3][0]
        if opponent==fighter:
            alternate=(*local[:4],[[source[1],source[1]]],*local[5:])
            other,other_report=share_rows(alternate,_OFFSET,dict(poses=body,trim_poses=trim,counts=[count],active=active))
            assert other_report[0]['passed']
            pixels=[pixels[0],other[4][0][0]];second=other[2];second_bounds=other[3][0]
        result=(pixels,packed[3][0],packed[2],dict(**report[0],fighter=fighter,opponent=opponent,active_poses=len(active)),second,second_bounds)
        temporary=path.with_suffix('.tmp');temporary.write_bytes(pickle.dumps(result));temporary.replace(path)
        results.append(result)
    return results


def pack_matchups(flat,active,counts,body,sprite_offset,cache,out):
    global _FLAT,_ACTIVE,_COUNTS,_STARTS,_BODY,_TRIM,_CACHE,_KEY,_OFFSET
    body,trim=(body['body'],body['body']-body['effects']) if isinstance(body,dict) else (body,set())
    _FLAT=flat;_ACTIVE=active;_COUNTS=counts;_BODY=body;_OFFSET=sprite_offset
    _TRIM=trim
    _STARTS=[sum(counts[:i]) for i in range(len(counts))]
    _CACHE=Path(cache)/'execution-match-assets';_CACHE.mkdir(exist_ok=True)
    # Set insertion order can change after a pickle round trip. Canonicalize
    # membership so capture reuse finds the same byte-identical packed banks.
    membership=([[sorted(poses) for poses in fighter] for fighter in active],counts,sorted(body),sorted(trim))
    from samsho4_storage import MIRROR
    signature=hashlib.sha256(b'independent-costumes-trim-v7'+bytes([MIRROR])+flat[2]+pickle.dumps(membership))
    for banks in flat[4]:
        for bank in banks:signature.update(bank)
    _KEY=signature.hexdigest()[:16]
    (Path(out)/'matchup-graphics-index.json').write_text(json.dumps(dict(
        directory=str(_CACHE),key=_KEY,counts=counts,pose_starts=_STARTS))+'\n')
    with concurrent.futures.ProcessPoolExecutor(max_workers=4,mp_context=multiprocessing.get_context('fork')) as pool:
        variants=[]
        for fighter,results in enumerate(pool.map(_pack_fighter,range(len(counts)))):
            variants.extend(results)
            print('Packed matchup graphics',fighter,max(len(v[0][0]) for v in variants),'maximum bytes',flush=True)
    for index,variant in enumerate(variants):
        if variant[3].get('bounds_codec')=='rle14x2':continue
        fighter,opponent=divmod(index,len(counts));start=_STARTS[fighter]
        body_local={pose-start for pose in body if start<=pose<start+counts[fighter]}
        compressed=variant[3].get('bounds_codec')=='rle14'
        records,bounds=compress_bounds(variant[2],variant[1],body_local,compressed)
        second,second_bounds=compress_bounds(variant[4],variant[5] if len(variant)>5 else variant[1],body_local,compressed)
        report=dict(variant[3],bounds_codec='rle14x2',bounds_before=variant[3].get('bounds_before',len(variant[1])),bounds=len(bounds))
        variants[index]=(variant[0],bounds,records,report,second,second_bounds)
        path=_CACHE/f'{fighter}-{opponent}-{_KEY}.pkl';temporary=path.with_suffix('.tmp')
        temporary.write_bytes(pickle.dumps(variants[index]));temporary.replace(path)
    references=[variants[i*len(counts)+11] for i in range(len(counts))]
    records=b''.join(v[2] for v in references)
    baseline=(flat[0],flat[1],records,[v[1] for v in references],[v[0] for v in references],*flat[5:])
    reports=[v[3] for v in variants]
    (Path(out)/'sprite-storage-checks.json').write_text(json.dumps(dict(passed=True,variants=reports),indent=2)+'\n')
    return (*baseline,variants,_STARTS)
