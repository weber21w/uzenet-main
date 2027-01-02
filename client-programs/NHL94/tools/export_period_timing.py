#!/usr/bin/env python3
"""Export a contiguous original-ROM period trace into the recorded-timing fixture format.

Fails closed on missing NMI samples, active initial music, noncontiguous updates
or incompatible field mappings. This tool does not run the production scheduler.
"""
from pathlib import Path
import argparse,csv,hashlib,json,re,struct,zlib

p=argparse.ArgumentParser();p.add_argument('--period',type=int,default=1,help='Zero-based period index')
p.add_argument('--capture',type=Path,required=True)
p.add_argument('--out',type=Path,required=True)
p.add_argument('--reference-ram',type=Path,required=True,help='Original transcription ram.h, before compact native layout')
p.add_argument('--rom',type=Path,required=True,help='User-provided normalized ROM; SHA-256 provenance only')
a=p.parse_args();root=Path(__file__).resolve().parents[1]
sha=lambda x:hashlib.sha256(x).hexdigest()
template=zlib.decompress((root/'tests/fixtures/stream-timing.zlib').read_bytes())
gsize,nf=struct.unpack_from('<HH',template,8);desc=template[32+gsize:32+gsize+36*nf]
orig=a.reference_ram.read_text()
offsets={n:int(v,16)for n,v in re.findall(r'_Static_assert\(offsetof\(struct G, (\w+)\) == (0x\w+)',orig)}
aliases={'tmpasses':'tmpassatt','padlast1':'padlast','OldVcount':'oldvcount','native_stream_left':'SPCStreamLeft'}
fields=[]
for i in range(nf):
 name,at,n=struct.unpack_from('<32sHH',desc,36*i);name=name.split(b'\0')[0].decode()
 off=offsets.get(name,offsets.get(aliases.get(name,'')));assert off is not None,name
 fields.append((name,at,n,off))
game=(root/'src/native/game.c').read_text()
ranges=[tuple(map(int,r))for r in re.findall(r'\{(\d+),(\d+),(\d+)\}',game.split('static const uint16_t ram_ranges[][3]={',1)[1].split('};',1)[0])]
trace=a.capture/'phases.bin';records=[];selected=[]
with trace.open('rb')as f:
 assert f.read(8)==b'NH94OR01';f.read(8);i=0
 while True:
  chunk=f.read(27684)
  if not chunk:break
  assert len(chunk)==27684
  m=struct.unpack_from('<8I',chunk);b=chunk[32:32+0x3600];c=chunk[32+0x3600:-4]
  if struct.unpack_from('<H',b,0x1630)[0]==a.period:
   records.append((m,b,c));selected.append(i)
  i+=1
assert records and selected==list(range(selected[0],selected[-1]+1)),('not contiguous',selected[:3],selected[-3:])
count=len(records);first,last=records[0][0][0],records[-1][0][0]
initial=bytearray(gsize)
for off,n,target in ranges:initial[target:target+n]=records[0][1][off:off+n]
# Unused initial pitch is excluded by the existing replay and unused by a free slot.
for name,at,n,off in fields:
 if name=='VoicePitch':initial[at:at+n]=bytes(n)
word=lambda b,o:struct.unpack_from('<H',b,o)[0]
assert word(records[0][1],0x7f3)==0,'Initial music is active; derive its control remainder first'
left=0;start_v=word(records[0][1],0x83);end_v=word(records[-1][2],0x83)
clock=list(csv.DictReader((a.capture/'clock.csv').open()))
init_rows=[r for r in clock if int(r['frame'])<=first and int(r['vcount'])==start_v]
assert init_rows,'No original initial field phase observation'
field_bit=int(init_rows[-1]['field_bit'])
locked=[tuple(int(r[k])for k in ['phase_frame','vcount','queue_ordinal'])for r in clock if int(r['phase_active'])and int(r['locked'])and first<=int(r['phase_frame'])<=last]
syms={n:int(v,16)for n,v in re.findall(r'#define SYM_(\w+) (0x\w+)u',(root/'src/native/symbols_gen.h').read_text())}
names=['updateplayers_9','updateplayers_10','updateplayers_1xxx','updateplayers_2xx','updateplayers_3x','updateplayers_11']
bounds=[(syms[n],min(v for v in syms.values()if v>syms[n]))for n in names];cost=[]
for r in clock:
 if not int(r['phase_active'])or int(r['locked'])or not first<=int(r['phase_frame'])<=last:continue
 for lo,hi in bounds:
  if lo<=int(r['origin_pc'])<hi:cost.append((int(r['phase_frame']),int(r['vcount']),lo,int(r['curobj'])));break
calls=[tuple(int(r[k])for k in ['phase_frame','kind','vcount'])for r in csv.DictReader((a.capture/'boundary.csv').open())if first<=int(r['phase_frame'])<=last]
pads=(a.capture/'pads-nmi.bin').read_bytes();assert pads[:8]==b'NH94PE45';nmi=[]
for i in range(8,len(pads),26):
 frame,vc,pc,bit=struct.unpack_from('<4I',pads,i)
 if frame<first:continue
 if len(nmi)==end_v-start_v:break
 if not nmi and vc<=start_v:continue
 # A returning update can span more than one display field. Stop by the
 # observed Vcount endpoint, not by an assumed last phase-frame + 1.
 assert vc==start_v+len(nmi)+1,('Missing/reset NMI before endpoint',frame,vc)
 nmi.append((vc,*struct.unpack_from('<5H',pads,i+16)))
assert [r[0]for r in nmi]==list(range(start_v+1,end_v+1)),(start_v,end_v,len(nmi))
resources=[tuple(int(r[k])for k in ['phase_frame','queue_ordinal','vcount','id','nmi'])for r in csv.DictReader((a.capture/'resources.csv').open())if int(r['phase_active'])and first<=int(r['phase_frame'])<=last]
blob=bytearray(b'NH94IP46'+struct.pack('<12H',gsize,nf,count,left,records[0][0][5],field_bit,len(locked),len(cost),len(calls),len(nmi),len(resources),word(records[0][1],offsets['SPCStreamLeft'])))
blob+=initial+desc
for rows,fmt in [(resources,'<5I'),(nmi,'<6H'),(locked,'<3I'),(cost,'<4I'),(calls,'<3I')]:
 for row in rows:blob+=struct.pack(fmt,*row)
reads=(a.capture/'input.bin').read_bytes();assert reads[:8]==b'NH94IP45';by_frame={}
for i in range(8,len(reads),256):
 seq,frame,inp,stages=struct.unpack_from('<4I',reads,i)
 assert frame not in by_frame,('duplicate input frame',frame)
 by_frame[frame]=(stages,reads[i+16:i+256])
for m,b,c in records:
 blob+=struct.pack('<IHHH',m[0],word(b,0xd01),word(b,0x83),word(c,0x83))+b[0xa9a:0xaa2]+b[0x776:0x780]
 stages,samples=by_frame[m[0]];assert stages==20;blob+=samples
 for name,at,n,off in fields:blob+=c[off:off+n]
a.out.parent.mkdir(parents=True,exist_ok=True);fixture=a.out.with_suffix('.zlib');fixture.write_bytes(zlib.compress(blob,9))
j=dict(source='User-supplied NHL94 ROM, reference execution without ROM/PC patches; original Intermission exited using Start input only',rom_sha256=sha(a.rom.read_bytes()),fixture_sha256=sha(fixture.read_bytes()),fixture_bytes=fixture.stat().st_size,uncompressed_bytes=len(blob),consecutive_updates=count,compared_fields=nf,compared_bytes_per_update=sum(r[2]for r in fields),first_reference_frame=first,last_reference_frame=last,first_gameclock=word(records[0][1],0xc29+0x0),last_gameclock=word(records[-1][2],offsets['gameclock']),initial_original_phase=selected[0],last_original_phase=selected[-1],init_field_bit=field_bit,locked_interrupts=len(locked),arithmetic_interrupts=len(cost),call_boundaries=len(calls),controller_nmi_events=len(nmi),resource_clock_boundaries=len(resources),recorded_cadence_supplied=True,runtime_schedule_prediction=False,raw_hashes={n:sha((a.capture/n).read_bytes())for n in ['phases.bin','input.bin','pads-nmi.bin','clock.csv','resources.csv','boundary.csv']},scope=f'One initial restoration at Period {a.period+1} start, then {count} consecutive returning original gameplay updates across 238 retained fields. Recorded clocks and raw controller samples supplied; no subsequent gameplay/RNG/state restoration. Production retains steady cadence; no original variable scheduling or whole-match equivalence claim.')
j['first_gameclock']=word(records[0][1],offsets['gameclock'])
a.out.with_suffix('.json').write_text(json.dumps(j,indent=2)+'\n');print(json.dumps(j,indent=2))
