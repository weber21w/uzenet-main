"""Replace sprite-extent guesses with reproducible native collision probes."""
import json,re,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/actors';m=json.loads((O/'assets.json').read_text())
windows=[];recovery=[];records=[]
for f,name in enumerate(m['fighters']):
 probe=json.loads((O/f'contact-probe-{name}.json').read_text());ws=[];rs=[]
 for n,result in enumerate(probe['results']):
  assert 'error' not in result,(name,n,result)
  assert result['native_damage']==m['strike_damage'][f][n],(name,n,result['native_damage'],m['strike_damage'][f][n])
  start=result['first_contact_field'];end=max(start,result['last_entry_field']);reach=result['reach_source_pixels']//2
  assert 0<=start<=end<48 and 16<=reach<=48,(name,n,start,end,reach)
  # The native actor leaves its attack action state before the later idle
  # artwork settles. Trimming on visual similarity incorrectly locked control.
  active=False;release=None
  for t in range(0,64,2):
   raw=(R/f'build/strikes-{name}/{2120+n*100+t:06d}.wram').read_bytes()
   state=struct.unpack_from('<H',raw,0xcab4)[0]
   if state==0xb770:active=True
   elif active and state in (0xb7ac,0xb798):release=t;break
  assert release is not None and release>end,(name,n,release,end)
  ws.append([start,end,reach]);rs.append(release)
  records.append(dict(fighter=name,kind=n,contact_fields=[start,end],reach_pixels=reach,source_reach=result['reach_source_pixels'],recovery_fields=release,native_damage=result['native_damage'],close_variants=[s for s in result['samples'] if s['damage'] and s['damage']!=result['native_damage']]))
 windows.append(ws);recovery.append(rs)
p=O/'strike_assets.h';text=p.read_text();text=re.sub(r'static const u8 mk_strike_windows\[7\]\[8\]\[3\] PROGMEM=\{.*?\};','static const u8 mk_strike_windows[7][8][3] PROGMEM={'+','.join('{'+','.join('{'+','.join(map(str,w))+'}' for w in f)+'}' for f in windows)+'};',text)
text=re.sub(r'\nstatic const u8 mk_strike_recovery.*?;','',text)
text+='\nstatic const u8 mk_strike_recovery[7][8] PROGMEM={'+','.join('{'+','.join(map(str,r))+'}' for r in recovery)+'};\n';p.write_text(text)
m['strike_windows']=windows;m['strike_recovery']=recovery;(O/'assets.json').write_text(json.dumps(m,indent=2))
cursor=[]
for f in range(7):
 t=windows[f][2][1]
 for step,(_,ticks) in enumerate(m['strike_sequences'][f][2]):
  if t<ticks:break
  t-=ticks
 else:raise AssertionError(('HK contact outside sequence',f))
 cursor.append([step,t])
text=re.sub(r'\nstatic const u8 mk_kick_contact_cursor.*?;','',p.read_text())
p.write_text(text+'\nstatic const u8 mk_kick_contact_cursor[7][2] PROGMEM={'+','.join('{%d,%d}'%tuple(c) for c in cursor)+'};\n')
(O/'contact-reference.json').write_text(json.dumps(dict(method='Native health/reaction changes and action-state transitions, not sprite extents',precision='One logical pixel reach; recovery captures sampled every two source fields',defender='Standing source capture opponent; crouching/airborne hurtboxes still approximated',records=records),indent=2))
print(json.dumps(dict(measured_normals=len(records),recovery=recovery)))
