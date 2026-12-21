"""GLZ1: exact level images, shared delta parents and a regenerated panorama.

Cold-loader bytecode: top two bits select literal/fill/backreference/skip;
low six bits are length, zero extends it with a little-endian word. Copies
use a little-endian backwards distance in the compact (panorama-free) image.
"""
from pathlib import Path
from bisect import bisect_left
import argparse,hashlib,json,struct,time
import numpy as np

ROOT=Path(__file__).resolve().parents[1]
PACK_SIZE=108225
COMPACT_SIZE=43905
MAX_CHAIN=16
LITERAL,FILL,COPY,SKIP=0,1,2,3
LOAD_COST_VERSION=1


def load_cost(stream,root):
    """Planning score, not a timing promise: SD bytes, SPI writes/reads, tokens.

    Counting only changed bytes picks cheap edges but expensive entire paths.
    This score lets an ancestor shortcut spend savings elsewhere in the file.
    Runtime measurements remain the authority for the resulting load times.
    """
    i=at=written=copied=tokens=0
    while at<COMPACT_SIZE:
        command=stream[i];i+=1;kind=command>>6;length=command&63
        if not length:length=struct.unpack_from('<H',stream,i)[0];i+=2
        assert 0<length<=COMPACT_SIZE-at
        if kind==LITERAL:i+=length
        elif kind==FILL:i+=1
        elif kind==COPY:i+=2;copied+=length
        if kind!=SKIP or root:written+=length
        at+=length;tokens+=1
    assert i==len(stream)
    return i*370+written*100+copied*150+tokens*100+40000


def optimize_load_tree(plan,candidates,growth=0):
    """Greedy ancestor shortcuts with a strict archive-size budget.

    The original topological order stays valid because candidates are original
    ancestors. Each accepted shortcut lowers the score for that entire subtree.
    Negative-size shortcuts fund positive-size shortcuts within the same budget.
    """
    parents=plan['parent'][:];order=plan['order'];n=len(parents)
    sizes={(i,p):size for i,p,size,_ in candidates}
    costs={(i,p):cost for i,p,_,cost in candidates}
    def paths():
        result=[0]*n;descendants=[1]*n
        for i in order:result[i]=costs[i,parents[i]]+(result[parents[i]] if parents[i]>=0 else 0)
        for i in reversed(order):
            if parents[i]>=0:descendants[parents[i]]+=descendants[i]
        return result,descendants
    size=original_size=sum(sizes[i,p] for i,p in enumerate(parents))
    original_score=sum(paths()[0]);changes=[]
    while True:
        path,descendants=paths();best=None
        for (i,p),cost in costs.items():
            if p==parents[i]:continue
            added=sizes[i,p]-sizes[i,parents[i]]
            if size+added>original_size+growth:continue
            gain=path[i]-cost-(path[p] if p>=0 else 0)
            if gain<=0:continue
            gain*=descendants[i]
            score=(int(added<=0),gain if added<=0 else gain/added)
            if best is None or score>best[0]:best=score,i,p,added
        if best is None:break
        _,i,p,added=best;parents[i]=p;size+=added;changes.append((i,p,added))
    depth=[0]*n
    for i in order:depth[i]=0 if parents[i]<0 else depth[parents[i]]+1
    assert max(depth)<MAX_CHAIN and size<=original_size+growth
    return dict(signature=plan['signature'],parent=parents,order=order,depth=depth,
                load_shortcuts=len(changes),payload_before=original_size,payload_after=size,
                planning_score_before=original_score,planning_score_after=sum(paths()[0]),
                growth_budget=growth,cost_version=LOAD_COST_VERSION)


def fast_tree(raws,plan,report_dir,growth=0):
    # Cache only measured stream lengths/scores, never trust a stale asset tree.
    # A cold search encodes every original ancestor; unchanged builds reuse it.
    identity=dict(signature=plan['signature'],parent=plan['parent'],cost_version=LOAD_COST_VERSION)
    cache=report_dir/'load-candidates.json'
    old=json.loads(cache.read_text()) if cache.exists() else {}
    if old.get('identity')==identity:candidates=old['candidates']
    else:
        candidates=[];zero=bytes(COMPACT_SIZE)
        for i,raw in enumerate(raws):
            parent=plan['parent'][i]
            while True:
                encoded=encode(zero if parent<0 else raws[parent],raw)
                candidates.append((i,parent,len(encoded),load_cost(encoded,parent<0)))
                if parent<0:break
                parent=plan['parent'][parent]
            if i%20==0:print('Load-path candidates',i,'/',len(raws),flush=True)
        cache.write_text(json.dumps(dict(identity=identity,candidates=candidates))+'\n')
    result=optimize_load_tree(plan,candidates,growth)
    (report_dir/'load-tree.json').write_text(json.dumps(result,indent=2)+'\n')
    return result

def crc16(data,crc=65535):
    table=[]
    for b in range(256):
        for _ in range(8):b=(b>>1)^(0xa001 if b&1 else 0)
        table.append(b)
    for b in data:crc=(crc>>8)^table[(crc^b)&255]
    return crc

def compact(pack):return pack[:16384]+pack[80704:]

def panorama(pack):
    codec=np.array(json.loads((ROOT/'tools/codec.json').read_text())['s240_bg_encode'],dtype=np.uint8)
    tiles=np.frombuffer(pack[32:4128],dtype=np.uint8).reshape(256,8,2)
    refs=np.frombuffer(pack[4128:7968],dtype=np.uint8).reshape(60,64)
    rows=codec[tiles[refs].transpose(0,2,1,3).reshape(480,128)]
    return np.concatenate((rows,rows[:,:6]),axis=1).tobytes()

def token(kind,length):
    assert 0<length<=65535
    return bytes([(kind<<6)|length]) if length<64 else bytes([kind<<6])+struct.pack('<H',length)

def encode(parent,target,use_copy=True):
    n=len(target);assert len(parent)==n
    equal=[0]*(n+1);run=[0]*(n+1)
    for i in range(n-1,-1,-1):
        equal[i]=equal[i+1]+1 if parent[i]==target[i] else 0
        run[i]=run[i+1]+1 if i+1<n and target[i]==target[i+1] else 1
    positions={}
    if use_copy:
        for i in range(n-3):positions.setdefault(target[i:i+4],[]).append(i)
    out=bytearray();i=start=0
    while i<n:
        options=[(equal[i]-(1 if equal[i]<64 else 3),equal[i],SKIP,0),
                 (run[i]-(2 if run[i]<64 else 4),run[i],FILL,target[i])]
        if use_copy and i+4<=n:
            ps=positions.get(target[i:i+4],[]);end=bisect_left(ps,i)
            for p in ps[max(0,end-16):end]:
                # Binary search the full matching span, including overlap.
                lo=4;hi=n-i
                while lo<hi:
                    mid=(lo+hi+1)//2
                    if target[p:p+mid]==target[i:i+mid]:lo=mid
                    else:hi=mid-1
                options.append((lo-(3 if lo<64 else 5),lo,COPY,i-p))
        saving,length,kind,value=max(options,key=lambda v:(v[0],-v[2]))
        if saving<2:i+=1;continue
        if i>start:out+=token(LITERAL,i-start)+target[start:i]
        out+=token(kind,length)
        if kind==FILL:out.append(value)
        elif kind==COPY:out+=struct.pack('<H',value)
        i+=length;start=i
    if i>start:out+=token(LITERAL,i-start)+target[start:i]
    return bytes(out)

def decode(parent,data):
    out=bytearray(parent);i=at=0;n=len(out)
    while at<n:
        cmd=data[i];i+=1;kind=cmd>>6;length=cmd&63
        if not length:length=struct.unpack_from('<H',data,i)[0];i+=2
        if not length or length>n-at:raise ValueError('Invalid GLZ length')
        if kind==LITERAL:out[at:at+length]=data[i:i+length];i+=length
        elif kind==FILL:out[at:at+length]=bytes([data[i]])*length;i+=1
        elif kind==COPY:
            distance=struct.unpack_from('<H',data,i)[0];i+=2
            if not 0<distance<=at:raise ValueError('Invalid GLZ distance')
            for j in range(length):out[at+j]=out[at+j-distance]
        at+=length
    if i!=len(data):raise ValueError('Trailing GLZ bytes')
    return bytes(out)

def load(folder):
    packs=[];rooms=[]
    hero_crc=(folder/'HEROES.DAT').read_bytes()[8:10]
    for level in range(101):
        data=(folder/f'LVL{level:03}.DAT').read_bytes()
        if data[:4]==b'GAU1':parts=[data];seed=salt=0
        else:
            assert data[508:511]==b'GEX'
            count=data[511];seed=data[506]
            # Recover the salt from the captured directory, verifying all phases.
            salts=[s for s in range(256) if all(data[p]==(((p-1)&255)^s)%count for p in range(256))]
            assert salts; salt=salts[0]
            parts=[data[512+i*PACK_SIZE:512+(i+1)*PACK_SIZE] for i in range(count)]
            assert len(data)==512+len(parts)*PACK_SIZE
        records=[]
        for variant,pack in enumerate(parts):
            assert len(pack)==PACK_SIZE and pack[:4]==b'GAU1'
            assert panorama(pack)==pack[16384:80704],(level,variant,'panorama differs')
            checksum=crc16(pack);asset_crc=crc16(hero_crc,checksum)
            if len(parts)>1:assert asset_crc==struct.unpack_from('<H',data,256+variant*2)[0]
            records.append((len(packs),asset_crc));packs.append((pack,checksum))
        rooms.append((seed,salt,records))
    return packs,rooms

def tree(raws,cache):
    signature=hashlib.sha256(b''.join(raws)).hexdigest()
    if cache.exists():
        old=json.loads(cache.read_text())
        if old.get('signature')==signature:return old
    data=np.array([np.frombuffer(v,dtype=np.uint8) for v in raws]);n=len(raws)
    best=np.count_nonzero(data,axis=1);parent=np.full(n,-1)
    used=np.zeros(n,bool);depth=np.zeros(n,int);order=[]
    for _ in range(n):
        v=int(np.argmin(np.where(used,10**9,best)));used[v]=True;order.append(v)
        depth[v]=0 if parent[v]<0 else depth[parent[v]]+1
        if depth[v]+1>=MAX_CHAIN:continue
        weight=np.count_nonzero(data!=data[v],axis=1)
        improve=(weight<best)&~used;best[improve]=weight[improve];parent[improve]=v
    result=dict(signature=signature,parent=parent.tolist(),order=order,depth=depth.tolist(),changed=best.tolist())
    cache.write_text(json.dumps(result,indent=2)+'\n');return result

def build(folder,report_dir,load_growth=0):
    report_dir.mkdir(parents=True,exist_ok=True);started=time.monotonic()
    packs,rooms=load(folder);assert len(packs)==354
    assert max(len(records) for _,_,records in rooms)<=24
    raws=[compact(v) for v,_ in packs]
    plan=fast_tree(raws,tree(raws,report_dir/'tree.json'),report_dir,load_growth)
    zero=bytes(COMPACT_SIZE);streams=[]
    for i,raw in enumerate(raws):
        parent=plan['parent'][i];base=zero if parent<0 else raws[parent]
        encoded=encode(base,raw);assert decode(base,encoded)==raw,i
        streams.append(encoded)
        if i%40==0:print('Compressed',i,'/',len(raws),flush=True)
    # The runtime discovers a chain child -> parent, then decodes root -> leaf.
    # Number index records in reverse topological order so discovery only seeks
    # forward. Payloads retain the opposite order for forward decoding seeks.
    node_ids={node:len(packs)-1-rank for rank,node in enumerate(plan['order'])}
    header=bytearray(512);header[:4]=b'GLZ1';struct.pack_into('<HH',header,4,len(packs),COMPACT_SIZE)
    index=bytearray(len(packs)*8);metadata=bytearray();base=512+len(index)
    for level,(seed,salt,records) in enumerate(rooms):
        struct.pack_into('<I',header,16+level*4,base+len(metadata))
        metadata+=bytes([len(records),seed,salt,0])
        for node,crc in records:metadata+=struct.pack('<HH',node_ids[node],crc)
    payload=bytearray();base+=len(metadata)
    # Parents precede children on disk, allowing the chain's payload seeks
    # to move forward through FAT instead of restarting from the file root.
    for i in plan['order']:
        encoded=streams[i];crc=packs[i][1]
        parent=plan['parent'][i]
        struct.pack_into('<HIH',index,node_ids[i]*8,65535 if parent<0 else node_ids[parent],base+len(payload),crc)
        payload+=encoded
    # Byte-reader refills are always complete sectors, including the last stream.
    result=header+index+metadata+payload+bytes(511)
    (folder/'LVLCMP.DAT').write_bytes(result)
    costs=[]
    for i in range(len(raws)):
        ids=[];j=i
        while j>=0:ids.append(j);j=plan['parent'][j]
        assert len(ids)<=MAX_CHAIN
        costs.append(sum(len(streams[j]) for j in ids))
    report=dict(packs=len(packs),rooms=len(rooms),raw_level_bytes=sum((folder/f'LVL{i:03}.DAT').stat().st_size for i in range(101)),
                compact_bytes=sum(map(len,raws)),compressed_bytes=len(result),payload_bytes=len(payload),
                largest_chain=max(plan['depth'])+1,average_chain=sum(d+1 for d in plan['depth'])/len(raws),
                maximum_chain_input_bytes=max(costs),average_chain_input_bytes=sum(costs)/len(costs),
                all_panoramas_exact=True,all_deltas_roundtrip=True,elapsed_seconds=time.monotonic()-started,
                payload_topological_order=True,index_reverse_topological_order=True,
                load_shortcuts=plan['load_shortcuts'],payload_before_load_optimization=plan['payload_before'],
                load_growth_budget=load_growth,
                sha256=hashlib.sha256(result).hexdigest())
    (report_dir/'export.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
    return report

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--folder',type=Path,default=ROOT/'default')
    parser.add_argument('--load-growth',type=int,default=0,help='extra payload bytes allowed for faster paths (default: none)')
    args=parser.parse_args();assert args.load_growth>=0
    build(args.folder,ROOT/'build/level-compression',args.load_growth)
