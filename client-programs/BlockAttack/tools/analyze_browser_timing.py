"""Summarize public packet metadata captured by check_browser_live.js."""
import json,statistics
from pathlib import Path

root=Path(__file__).resolve().parents[1]
data=json.loads((root/'default/browser-test/timing.json').read_text(encoding='utf-8'))
traffic=data['traffic']
def stats(values):
    values=sorted(values)
    return {'count':len(values),'median_ms':round(statistics.median(values),2),'p95_ms':round(values[int((len(values)-1)*.95)],2),'max_ms':round(max(values),2)} if values else {}
summary=[]
for player,events in enumerate(traffic):
    tx=[e for e in events if e['direction']=='tx' and e['kind'] in (11,12) and not e['lane']]
    peer=next(e['peer'] for e in tx)
    received=[e for other in traffic for e in other if e['direction']=='rx' and e['kind'] in (138,139) and e['source']>>4==peer and not e['lane']]
    key=lambda e:(e['kind']&127,e['id'],e['offset'],e['count'])
    # The server maps outgoing kinds 11/12 to incoming 138/139.
    for e in received:e['kind']+=1
    delays=[];matched=set()
    for e in received:
        prior=[(i,t) for i,t in enumerate(tx) if key(t)==key(e) and t['at']<=e['at'] and i not in matched]
        if prior:
            i,t=prior[-1];matched.add(i);delays.append(e['at']-t['at'])
    missing=[t for i,t in enumerate(tx) if i not in matched and t['at']<tx[-1]['at']-500]
    gaps=[b['at']-a['at'] for a,b in zip(tx,tx[1:])]
    new=[t for i,t in enumerate(tx) if t['kind']==11 and not any(p['kind']==11 and p['id']==t['id'] for p in tx[:i])]
    cycles=[b['at']-a['at'] for a,b in zip(new,new[1:])]
    summary.append({'player':player,'outgoing':len(tx),'forwarded':len(matched),'unmatched_excluding_final_500ms':len(missing),'forwarding_delay':stats(delays),'transmit_gap':stats(gaps),'new_batch_interval':stats(cycles),'missing_preceding_gaps_ms':[round(t['at']-tx[tx.index(t)-1]['at'],2) for t in missing if tx.index(t)]})
print(json.dumps(summary,indent=2))
(root/'default/browser-test/timing-summary.json').write_text(json.dumps(summary,indent=2)+'\n',encoding='utf-8')
