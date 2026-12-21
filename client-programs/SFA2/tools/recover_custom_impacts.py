"""Retain Custom Combo damage/physics tables and independent executed vectors.

--check needs only assets/custom-combo-impacts.json, not the ROM or captures.
Captured execution coverage remains Ryu/Ken and ordinary weight. All original
weight-class tables are retained, with that distinction stated explicitly.
"""
import argparse,collections,csv,gzip,hashlib,json,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1];RESOURCE=R/'assets/custom-combo-impacts.json'
ROM_SHA='910a29f834199c63c22beddc749baba746da9922196a553255deade59f4fc127'
TABLES={'base':(0x1fa0f8,1024),'variance':(0x62d55,1024),'defense':(0x63155,576),
 'low_hp':(0x633f5,576),'combo':(0x657ab,352),'weight':(0x1fa0e3,18),
 'launch_ordinary':(0x1fa8bc,336),'launch_heavy':(0x1faa0c,336),
 'bounce_ordinary':(0x1fab5c,336),'bounce_heavy':(0x1facac,336),
 'launch_custom':(0x1fadfc,288),'launch_custom_secondary':(0x1faf1c,288)}

def damage(t,v):
 custom,ahp,hp,identity,level,combo,victim_custom,raw,owner_level,r1,r2,guard,actual=v
 r=bytes.fromhex(raw);base=t['base'][((r[22] if custom else r[4])&31)*32+owner_level]
 base=(base+t['variance'][r[11 if ahp<48 else 10]*32+(r1&31)])&255
 if base&128:return 1
 base=min(base,127)
 if guard:
  if not r[16]:return 0
  base=(base+7)//8
 defense=t['defense'][identity*32+level]
 if combo>=31:defense+=31
 else:
  offset=128 if victim_custom else 0
  if victim_custom and r[24]:offset,defense=224,0
  elif r[4]&128:offset+=32+(32 if r[4]&64 else 0)
  at=256+(64 if r[19] else 0) if offset==128 else offset
  defense+=t['combo'][at+combo]
 if hp<48:defense+=t['low_hp'][identity*32+(r2&31)]
 return max(1,(base*(32-min(32,defense))+16)//32)

def physics(t,v):
 routine,custom,index,juggle,weight,facing,x,y,vx,vy,ax,ay,*expected=v
 if routine==0:
  x=(x+vx)&0xffffff
  y=((y&0xff0000)|max(0,(y&65535)-vy)) if vy>0 else (y-vy)&0xffffff
  wrap=lambda n:(n+32768)%65536-32768
  return [x,y,wrap(vx+ax),wrap(vy+ay),ax,ay]
 if routine==1:
  name=('launch_custom_secondary' if juggle>=2 else 'launch_custom') if custom else 'launch_heavy' if weight else 'launch_ordinary'
  at=index*8
 else:
  name='bounce_heavy' if weight else 'bounce_ordinary';at=0 if custom else index*8
 vx,ax,vy,ay=struct.unpack_from('<hhhh',bytes(t[name]),at)
 if not facing:vx,ax=-vx,-ax
 return [x,y,vx,vy,ax,ay]

def validate(s):
 assert s['source_rom_sha256']==ROM_SHA and s['runtime_implemented'] is False
 t={n:list(bytes.fromhex(v['hex'])) for n,v in s['tables'].items()}
 for n,(at,count) in TABLES.items():assert s['tables'][n]['rom_offset']==at and len(t[n])==count
 for v in s['damage_vectors']:assert damage(t,v)==v[-1],v
 for v in s['physics_vectors']:assert physics(t,v)==list(v[12:]),v
 assert s['capture_coverage']['contacts']==183 and s['capture_coverage']['physics_calls']==7771
 # Exhaustively retain the original damage-table identity used at runtime.
 for defense,base,actual in s['damage_table_vectors']:
  assert max(1,(base*(32-defense)+16)//32)==actual
 assert len(s['damage_table_vectors'])==4224
 return dict(passed=True,damage_vectors=len(s['damage_vectors']),physics_vectors=len(s['physics_vectors']),
             original_damage_table_entries=4224,capture_coverage=s['capture_coverage'],runtime_implemented=False)

def recover():
 rom=(R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes();assert hashlib.sha256(rom).hexdigest()==ROM_SHA
 tables={n:dict(rom_offset=a,hex=rom[a:a+c].hex()) for n,(a,c) in TABLES.items()}
 damages=set();motions=set();proof={};counts=collections.Counter()
 def opened(p):
  p=p if p.exists() else p.with_suffix(p.suffix+'.gz')
  proof[str(p.relative_to(R))]=hashlib.sha256(p.read_bytes()).hexdigest()
  return gzip.open(p,'rt',newline='') if p.suffix=='.gz' else p.open(newline='')
 for name in ('damage-main-ryu','damage-main-ken','damage-edges-ryu'):
  folder=R/'build/custom-combo'/name;stages=collections.defaultdict(dict)
  for row in csv.reader(opened(folder/'damage-stages.csv')):stages[int(row[1])][row[2]]=row
  for row in csv.reader(opened(folder/'contacts.csv')):
   field,serial,owner,victim=map(int,row[:4]);a,b,record,g=map(bytes.fromhex,row[4:]);current=stages[serial]
   hp=int.from_bytes(b[62:64],'little');ahp=int.from_bytes(a[62:64],'little')
   actual=hp-int(current['c0a917'][3]) if 'c0a917' in current else int('c0a949' in current)
   v=(int(bool(a[39])),ahp,hp,b[162],b[199],b[79],int(bool(b[116])),record.hex(),g[6],
      int(current['c0a6d4'][3])&31,int(current['c0a876'][3])&31 if 'c0a876' in current else 0,int(b[67]==255),actual)
   assert not a[144] and not b[144] and not b[237] and not a[154] and g[0]==1 and not any(g[1:6])
   damages.add(v);counts['contacts']+=1;counts['custom_contacts' if a[39] else 'ordinary_contacts']+=1
  for row in csv.reader(opened(folder/'physics.csv')):
   field,pc,actor,rb,ra=row;b,a=bytes.fromhex(rb),bytes.fromhex(ra)
   routine={'c1ef44':0,'c1fb54':1,'c1fbd6':2}[pc];weight=rom[0x1fa0e3+b[162]]
   if routine:assert weight==0
   axes=struct.unpack_from('<hhhh',b,50);out=struct.unpack_from('<hhhh',a,50)
   v=(routine,int(bool(b[116])),b[69]&63,b[78],weight,int(bool(b[37])),int.from_bytes(b[8:11],'little'),
      int.from_bytes(b[11:14],'little'),*axes,int.from_bytes(a[8:11],'little'),int.from_bytes(a[11:14],'little'),*out)
   motions.add(v);counts['physics_calls']+=1
 s=dict(schema=1,source_rom_sha256=ROM_SHA,runtime_implemented=False,tables=tables,
    damage_vectors=sorted(damages),physics_vectors=sorted(motions),
    damage_table_vectors=[[d,b,rom[0x63695+d*128+b]] for d in range(33) for b in range(128)],
    capture_coverage=dict(counts),limitations=['Executed contacts/launches: Ryu and Ken, default damage setting, ordinary weight class.',
    'Other weight-class tables are original ROM data; their branch selection still needs executed coverage.',
    'Counter/Auto modifiers and custom reaction pose selection are separate recovery work.'],source_sha256=proof)
 validate(s);RESOURCE.write_text(json.dumps(s,indent=2)+'\n');return s

if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--check',action='store_true');a=p.parse_args()
 s=json.loads(RESOURCE.read_text()) if a.check else recover();print(json.dumps(validate(s)))
