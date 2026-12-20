"""Match diagnostic browser packet headers with the loopback Room capture."""
import json,struct,statistics
from pathlib import Path

root=Path(__file__).resolve().parents[1]/'default/browser-test'
browser=json.loads((root/'timing.json').read_text(encoding='utf-8'))
matches={e['match'] for es in browser['traffic'] for e in es if e['kind']==11}
blob=(root/'server.pcap').read_bytes();assert blob[:4]==b'\xd4\xc3\xb2\xa1'
position=24;incoming=[];outgoing=[]
while position<len(blob):
    sec,usec,n,full=struct.unpack_from('<IIII',blob,position);position+=16
    frame=blob[position:position+n];position+=n
    if len(frame)<74 or frame[12:14]!=b'\x08\x00':continue
    ip=frame[14:];ihl=(ip[0]&15)*4
    src,dst=struct.unpack_from('!HH',ip,ihl);p=ip[ihl+8:]
    if p[:4]!=b'UNR2' or p[6:14].hex() not in matches or p[4] not in (11,12,138,139):continue
    direction=dst==34567
    key=(p[4] if direction else p[4]-127,p[5] if direction else p[22]>>4,struct.unpack_from('<I',p,18)[0],p[26],p[27],p[29])
    item=dict(at=sec*1000+usec/1000,key=key)
    (incoming if direction else outgoing).append(item)
used=set();latencies=[]
for out in outgoing:
    possible=[(i,e) for i,e in enumerate(incoming) if i not in used and e['key']==out['key'] and e['at']<=out['at']]
    if possible:
        i,e=possible[-1];used.add(i);latencies.append(out['at']-e['at'])
last={};drops=[]
for i,e in enumerate(incoming):
    peer=e['key'][1]
    if i in used:last[peer]=e['at']
    elif e['at']<incoming[-1]['at']-500:
        drops.append(dict(peer=peer,kind=e['key'][0],id=e['key'][2],gap_since_last_forwarded_ms=round(e['at']-last.get(peer,e['at']),3)))
latencies.sort()
result=dict(incoming=len(incoming),forwarded=len(used),forwarding_median_ms=round(statistics.median(latencies),3),forwarding_p99_ms=round(latencies[int((len(latencies)-1)*.99)],3),forwarding_max_ms=round(max(latencies),3),drops=drops)
print(json.dumps(result,indent=2))
(root/'room-timing-summary.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
