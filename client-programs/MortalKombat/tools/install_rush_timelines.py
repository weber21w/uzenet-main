"""Install native rush follow-throughs and falls in proven-free sprite storage."""
import json,re,struct
from pathlib import Path
from sprite_storage import allocate,merge,record
from pack_native_sweeps import directory

def generate(out):
 out=Path(out);m=json.loads((out/'assets.json').read_text());art=json.loads((out/'native-rush-timelines.json').read_text())
 if not m.get('native_rush_timelines'):
  base=len(m['poses']+m['combat_poses']);assert base==art['base_pose_count']==1880
  data=bytearray((out/'MK.DAT').read_bytes());old=m['packed_pose_directory'];free=merge(m['packed_free_spans']+[[old,old+base*8]])
  def table(raw):
   """Lookups stay within one 64 KiB SPI bank."""
   for span in sorted(free,key=lambda s:s[1]-s[0]):
    bank=span[0]//65536*65536
    if span[1]-span[0]>=len(raw) and span[0]+len(raw)<=bank+65536:return allocate(data,free,raw,[span[0],span[1]])
   raise AssertionError('No table span')
  pose_dir=table(bytes((base+len(art['poses']))*8));records=[]
  for i,p in enumerate(art['poses']):
   q=dict(p);raw=bytes.fromhex(q.pop('payload'));q['offset']=allocate(data,free,raw);m['combat_poses'].append(q);records.append(dict(pose=base+i,offset=q['offset'],bytes=len(raw)))
  entries=b'';tables=[]
  def add(raw,fields,ko):
   nonlocal entries
   a=table(raw);entries+=struct.pack('<IBB',a,fields,ko);tables.append(dict(address=a,bytes=len(raw)))
  for group in art['victims']:
   for r in group:add(b''.join(struct.pack('<Hb',p|h<<11,dx) for p,h,dx in r['steps']),len(r['steps']),r['ko'])
  for steps in art['attackers']:add(b''.join(struct.pack('<HBb',p,h,dx) for p,h,dx in steps),len(steps),255)
  rows=b''.join(bytes(f+[255]*(48-len(f))) for f in art['flights']);assert len(rows)==480
  # Row 10 is Scorpion's teleport height (teleport_reference.h).
  rise=[int(v) for v in re.search(r'mk_teleport_height\[25\] PROGMEM=\{([^}]*)',(out/'teleport_reference.h').read_text())[1].split(',')]
  rows+=bytes(rise+[0]*(48-len(rise)));flight=table(rows);index=table(entries)
  # Rows: skull (boss_reference), the wave's own drop, then the two air falls.
  wave=m['native_sonya_moves']['flight'];drop=bytes(data[wave['address']:wave['address']+wave['bytes']])
  text=(out/'skull_reference.h').read_text();skull=[int(v) for v in re.search(r'mk_skull_flight\[34\] PROGMEM=\{([^}]*)',text)[1].split(',')][:33]
  skull=struct.pack('64b',*[a-b for a,b in zip([1]+skull,skull)],*[1]*31)
  arcs=skull+drop+bytes(64-len(drop))+b''.join(struct.pack('64b',*a) for a in art['arcs']);air=table(arcs)
  m.update(packed_pose_directory=pose_dir,native_rush_timelines=dict(old_directory=[old,old+base*8],records=records,tables=tables,
   directory=dict(address=index,bytes=len(entries)),flight=dict(address=flight,bytes=len(rows)),air=dict(address=air,bytes=len(arcs))))
  record(m,free);(out/'MK.DAT').write_bytes(data);(out/'assets.json').write_text(json.dumps(m,indent=2))
 e=m['native_rush_timelines']
 (out/'rush_assets.h').write_text(f'''#define MK_RUSH_DIRECTORY {e["directory"]["address"]}UL
#define MK_RUSH_ENTRIES {e["directory"]["bytes"]}UL
#define MK_KICK_FLIGHT {e["flight"]["address"]}UL
#define MK_KICK_FLIGHT_BYTES {e["flight"]["bytes"]}UL
#define MK_AIR_FLIGHT {e["air"]["address"]}UL
#define MK_AIR_FLIGHT_BYTES {e["air"]["bytes"]}UL
#define MK_KICK_POSE {e["records"][0]["pose"]}
/* Native values: native-shot-path, native-rush-poses, native-hit-reactions. */
/* native-sound-common-requests: fields from the move to its cast sound, shots then rushes. */
static const u8 mk_cast_sound[14] PROGMEM={{7,3,13,0,3,10,12,0,0,8,8,5,0,0}};
static const u8 mk_shot_spawn[7] PROGMEM={{20,22,23,18,16,14,12}};
static const u8 mk_shot_reach[7] PROGMEM={{62,50,57,43,75,48,41}};
static const u8 mk_rush_contact[7][2] PROGMEM={{{{9,34}},{{13,23}},{{11,30}},{{10,39}},{{10,30}},{{7,40}},{{2,31}}}};
static const u8 mk_hit_fields[7] PROGMEM={{41,36,28,28,25,22,28}};
''')
 # Root motion: the shadow kick covers 20 steps, the ball starts and ends in view.
 r=json.loads((out/'dynamics-reference.json').read_text());r['rows'][0]=[60,26,8,52,3,25];r['rows'][1]=[45,22,7,60,13,42];r['rows'][4][1]=22;r['rows'][6][5]=28
 (out/'dynamics-reference.json').write_text(json.dumps(r,indent=2));h=out/'dynamics_assets.h'
 h.write_text(re.sub(r'mk_special_motion\[7\]\[6\] PROGMEM=\{.*?\};',lambda _:'mk_special_motion[7][6] PROGMEM={'+','.join('{'+','.join(map(str,q))+'}' for q in r['rows'])+'};',h.read_text()))
 h=out/'special_reference.h';h.write_text(h.read_text().replace('PROGMEM={56,64,60,58,62,58,0}','PROGMEM={56,64,60,58,62,58,69}'))
 directory(out)
 from compact_walk import generate as walking
 walking(out)

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'build/actors')
