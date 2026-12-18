"""Install Sonya's measured square wave and paired leg grab.

Drawings go into storage of the retired generic throw snapshots, which no pose
or table references. Every existing drawing keeps its bytes and its pose ID.
Victim drawings extend the unused tail of Sonya's seven throw-victim records.
"""
import json,re,struct
from pathlib import Path
from sprite_storage import allocate,merge,record
from pack_native_sweeps import directory

# Retired 48x84-era generic throw snapshots; see prove_retired().
RELEASED=[[1665502,1686446],[1859998,1877116],[1914678,1928984],[2017384,2038764],[2103794,2124340]]
STRIDE=69632;FIELDS=128

def prove_retired(m,before):
 """No drawing or fixed table may touch a span that is about to be reused."""
 used=[(p['offset'],p['offset']+(p['width']+4)*p.get('height',84)) for p in m['poses']+m['combat_poses']]
 def visit(v):
  if isinstance(v,dict):
   if 'address' in v and 'bytes' in v:used.append((v['address'],v['address']+v['bytes']))
   for x in v.values():visit(x)
  elif isinstance(v,list):
   for x in v:visit(x)
 visit(m)
 for a,z in RELEASED:
  assert all(z<=x or y<=a for x,y in used),('Span still referenced',a,z,[u for u in used if not(z<=u[0] or u[1]<=a)][:4])

def flight(rows):
 """Native airborne root drop in destination pixels, as per-field deltas."""
 rows=list(rows);step=rows[-1]-rows[-2]
 while rows[-1]<150:step+=len(rows)%3==0;rows.append(rows[-1]+step)
 scaled=[round(y*4/7) for y in rows];return [b-a for a,b in zip(scaled,scaled[1:])]

def generate(out):
 out=Path(out);m=json.loads((out/'assets.json').read_text());art=json.loads((out/'native-sonya-moves-art.json').read_text())
 if not m.get('native_sonya_moves'):
  poses=m['poses']+m['combat_poses'];base=len(poses);assert base==art['base_pose_count']==1838
  data=bytearray((out/'MK.DAT').read_bytes());prove_retired(m,data)
  old=m['packed_pose_directory'];free=merge(m['packed_free_spans']+RELEASED+[[old,old+base*8]])
  def table(raw):
   """Lookups stay within one 64 KiB SPI bank."""
   for span in sorted(free,key=lambda s:s[1]-s[0]):
    bank=span[0]//65536*65536
    if span[1]-span[0]>=len(raw) and span[0]+len(raw)<=bank+65536:return allocate(data,free,raw,[span[0],span[1]])
   raise AssertionError('No table span')
  # The larger directory moves whole into released space; its neighbors stay.
  pose_dir=table(bytes((base+len(art['poses']))*8))
  addresses={};records=[]
  for i,p in sorted(enumerate(art['poses']),key=lambda q:-len(q[1].get('payload',''))):
   if 'payload' in p:addresses[base+i]=allocate(data,free,bytes.fromhex(p['payload']))
  for i,p in enumerate(art['poses']):
   q=dict(p);raw=bytes.fromhex(q.pop('payload',''));alias=q.pop('image_alias',None)
   q['offset']=addresses[base+i] if alias is None else addresses[alias] if alias>=base else poses[alias]['offset']
   m['combat_poses'].append(q);records.append(dict(pose=base+i,offset=q['offset'],bytes=len(raw),image_alias=alias))
  steps=art['wave_miss']+art['wave_recoil'];assert len(art['wave_miss'])==61 and steps[60][1]==0 and steps[-1][1]==0
  wave=b''.join(struct.pack('<HbB',pid,dx,h) for pid,h,dx in steps);drops=flight(art['wave_flight']);assert len(drops)<60
  grabs=b''
  for v,g in enumerate(art['grabs']):
   assert g['victim']==v and len(g['rows'])==FIELDS and g['recovery']<g['rise']<g['free']<FIELDS
   grabs+=b''.join(struct.pack('<HbBB',pid,gap,h,dmg) for pid,gap,h,dmg in g['rows'])
  wave_at=table(wave);drop_at=table(struct.pack(f'{len(drops)}b',*drops));grab_at=table(grabs)
  m.update(packed_pose_directory=pose_dir,native_sonya_moves=dict(released=RELEASED,old_directory=[old,old+base*8],records=records,
   wave=dict(address=wave_at,bytes=len(wave),miss_fields=61,fields=len(steps)),flight=dict(address=drop_at,bytes=len(drops)),
   grab=dict(address=grab_at,bytes=len(grabs),fields=FIELDS,rules=[[g['recovery'],g['free'],g['rise'],g['drain']] for g in art['grabs']])))
  record(m,free);(out/'MK.DAT').write_bytes(data);(out/'assets.json').write_text(json.dumps(m,indent=2))
 e=m['native_sonya_moves'];w=e['wave'];g=e['grab']
 (out/'sonya_moves_assets.h').write_text(f'''#define MK_WAVE_TABLE {w["address"]}UL
#define MK_WAVE_MISS_FIELDS {w["miss_fields"]}
#define MK_WAVE_FIELDS {w["fields"]}
#define MK_WAVE_FLIGHT {e["flight"]["address"]}UL
#define MK_WAVE_FLIGHT_BYTES {e["flight"]["bytes"]}UL
#define MK_GRAB_SEQUENCE {g["address"]}UL
#define MK_GRAB_RISE {min(r[2] for r in g["rules"])}
#define MK_GRAB_VICTIM_SEQUENCE {STRIDE-FIELDS*2}UL
''')
 # Leg-grab recovery follows the seven ordinary throws in the same table.
 rules=m['throw_recovery']+[r[:2] for r in g['rules']];h=out/'throw_assets.h'
 h.write_text(re.sub(r'mk_throw_recovery\[\d+\]\[2\] PROGMEM=\{.*\};','mk_throw_recovery[14][2] PROGMEM={'+','.join('{%d,%d}'%tuple(r) for r in rules)+'};',h.read_text()))
 directory(out)
 from compact_walk import generate as walking
 walking(out)

def victims(out,packed):
 """Place leg-grab victim drawings after each of Sonya's throw records."""
 out=Path(out);art=json.loads((out/'native-sonya-moves-art.json').read_text());sizes=json.loads((out/'throw-victim-pack.json').read_text())['record_bytes'];packed=bytearray(packed)
 for g in art['grabs']:
  index=3*7+g['victim'];start=index*STRIDE;used=sizes[index];first=(used-208+7)//8;cursor=208+(first+len(g['poses']))*8;tail=STRIDE-FIELDS*2
  assert not any(packed[start+used:start+STRIDE]),'Victim record tail is not free'
  for i,p in enumerate(g['poses']):
   raw=bytes.fromhex(p['payload']);assert cursor+len(raw)<=tail,('Victim record full',index)
   packed[start+208+(first+i)*8:start+216+(first+i)*8]=struct.pack('<IBbBb',cursor,p['width'],p['x_offset'],p['height'],p['y_offset'])
   packed[start+cursor:start+cursor+len(raw)]=raw;cursor+=len(raw)
  packed[start+tail:start+STRIDE]=struct.pack(f'<{FIELDS}H',*(first+i for i in g['sequence']))
 packed=bytes(packed);(out/'FATAL_PACK.DAT').write_bytes(packed);return packed

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'build/actors')
