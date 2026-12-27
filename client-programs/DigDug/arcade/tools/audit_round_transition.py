#!/usr/bin/env python3
"""Audit transition milestones and verify READY updates against native captured RAM."""
from pathlib import Path
import argparse,gzip,hashlib,json
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--trace',type=Path,required=True);p.add_argument('--reference',type=Path,default=ROOT/'arcade/generated/mame-digdug-iter83');p.add_argument('--output',type=Path,required=True);a=p.parse_args();sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
t=json.loads(gzip.decompress(a.trace.read_bytes()));rows=t['rows'];manifest=json.loads((a.reference/'inspection.json').read_text());raw=gzip.decompress((a.reference/'reference-ram.bin.gz').read_bytes())
assert t['source_sha256']==manifest['source_sha256']
assert manifest['reference_playback_verified'] and manifest['deterministic_passes']>=2 and hashlib.sha256(raw).hexdigest()==t['reference_ram_sha256']==manifest['reference_ram_sha256']
parent=a.trace.with_name(a.trace.name.replace('.transitions.json.gz','.json'));report=json.loads(parent.read_text());assert report['elf_sha256']==t['elf_sha256'] and report['source_sha256']==t['source_sha256'] and report['transition_state_trace_sha256']==sha(a.trace)
assert report['passed'] and len(report['round_transitions'])==1
transition=report['round_transitions'][0];start=transition['from_native_frame'];last=transition['to_native_frame']-1
assert len(rows)==transition['excluded_port_fields']+1 and [r['port_field'] for r in rows]==list(range(len(rows)))
def ram(f):return raw[f*8208+16:(f+1)*8208]
native=[ram(f) for f in range(start,last+1)];round_to=transition['round_to'];reserves=native[0][0x40a]
first=lambda values,predicate:next(i for i,v in enumerate(values) if predicate(v))
native_ready=first(native,lambda m:m[0x40d]==round_to and m[0x5d5]==120)
port_ready=first(rows,lambda r:r['arcade_life'][:2]==[5,120])
native_milestones=dict(jingle_complete=first(native,lambda m:m[0x1a88]==0),round_counter=first(native,lambda m:m[0x40d]==round_to),reserve_consumed=first(native,lambda m:m[0x40a]==(reserves-1)&255),ready120=native_ready,ready0=len(native)-1)
port_milestones=dict(jingle_complete=first(rows,lambda r:r['arcade_sound_ram'][8]==0),round_counter=first(rows,lambda r:r['arcade_game_state'][7]==round_to),reserve_consumed=first(rows,lambda r:r['arcade_life'][2]==(reserves-1)&255),ready120=port_ready,ready0=len(rows)-1)
assert [m[0x5d5] for m in native[native_ready:]]==list(range(120,-1,-1))
# Verify each actual port endpoint against the corresponding native READY tick.
# The rational clock can execute two native updates within one video field.
NUM,DEN=23842000,23624997;updates=0;doubles=0;checks=0
for i,r in enumerate(rows[port_ready:]):
 if i:
  previous=rows[port_ready+i-1]['arcade_game_state'];phase=int.from_bytes(bytes(previous[13:17]),'little');ticks=1+int(phase+NUM-DEN>=DEN);updates+=ticks;doubles+=ticks-1
 m=native[native_ready+updates];g=r['arcade_game_state'];l=r['arcade_life'];s=r['arcade_sound_ram'];bcd=lambda b:(b>>4)*10+(b&15)
 score=bcd(m[0x414])+100*bcd(m[0x415])+10000*bcd(m[0x416]);port_score=10*(g[9]+256*g[10]+(65536 if g[53]&4 else 0))
 assert l[:2]==[5,m[0x5d5]] and r['arcade_load_state']==[0] and r['arcade_intro']==[0],(i,updates,l)
 assert g[0:2]==list(m[0x18a2:0x18a4]) and g[7]==m[0x40d] and l[2]==m[0x40a] and port_score==score
 assert g[5]&0xdd==m[0x401]&0xdd and (g[2]&7)==(m[0x5ae]&7) and g[24]==m[0x646]
 assert s[1]==m[0x1a81]==0 and s[8]==m[0x1a88]==0
 checks+=1
assert updates==120 and rows[-1]['arcade_life'][:2]==[5,0]
result=dict(passed=True,scope='READY countdown and position/round/score/reserves/masked player flags/direction/status plus opening/clear sound idle at actual endpoints; transition milestones diagnostic only',full_transition_parity_verified=False,elf_sha256=t['elf_sha256'],transition_trace_sha256=sha(a.trace),source_sha256=t['source_sha256'],reference_ram_sha256=t['reference_ram_sha256'],from_native_frame=start,to_native_frame=last,transition_port_fields=len(rows)-1,ready_native_updates=updates,ready_port_field_endpoints=checks-1,ready_double_tick_fields=doubles,native_tick_milestones=native_milestones,port_video_field_milestones=port_milestones,excluded_scope=['transition entry and wall-clock alignment','loader intermediate state','READY sprite artwork/animation','native physical controller samples during the excluded interval','complete audio/video waveforms'])
a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(result,indent=2)+'\n');print('Transition audit: PASS (120 native READY updates / '+str(checks-1)+' port endpoints; milestones remain diagnostic)')
