"""Losslessly compact walk poses; retain lookup bytes in shared SPI storage."""
import itertools,json
from sprite_storage import allocate,record

def generate(out):
 m=json.loads((out/'assets.json').read_text());pairs=[];offsets=[]
 for group in m['walk_sequences']:
  row=[]
  for seq in group:
   assert len(seq)==62;row.append(len(pairs));runs=[(p,len(list(items))) for p,items in itertools.groupby(seq)];assert [p for p,n in runs for _ in range(n)]==seq
   for p,n in runs:assert p<256 and n<256;pairs.extend((p,n))
  offsets.append(row)
 head='/* Lossless run lookup; input ticks remain 0..61. */\n'
 head+='static const u16 mk_walk_run_offsets[7][2] PROGMEM={'+','.join('{'+','.join(map(str,r))+'}' for r in offsets)+'};\n'
 if m.get('sprite_storage')=='unified-packed':
  data=bytearray((out/'MK.DAT').read_bytes());raw=bytes(pairs)
  if 'walk_run_table' in m:
   entry=m['walk_run_table'];assert entry['bytes']==len(raw);address=entry['address'];data[address:address+len(raw)]=raw
  else:
   free=[list(s) for s in m['packed_free_spans']];address=allocate(data,free,raw,m['packed_base_region']);record(m,free);m['walk_run_table']=dict(address=address,bytes=len(raw))
  assert address//65536==(address+len(raw)-1)//65536
  (out/'MK.DAT').write_bytes(data);(out/'assets.json').write_text(json.dumps(m,indent=2))
  head+=f'#define MK_WALK_RUNS {address}UL\n'
  head+='static u8 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) WalkPose(u8 f,u8 action,u8 tick){u16 p=pgm_read_word(&mk_walk_run_offsets[f][action]);u8 step[2];for(;;){SpiRamReadInto(MK_WALK_RUNS>>16,(u16)MK_WALK_RUNS+p,step,2);if(tick<step[1])return step[0];tick-=step[1];p+=2;}}\n'
 else:
  head+='static const u8 mk_walk_runs[] PROGMEM={'+','.join(map(str,pairs))+'};\n'
  head+='static u8 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) WalkPose(u8 f,u8 action,u8 tick){const u8 *p=mk_walk_runs+pgm_read_word(&mk_walk_run_offsets[f][action]);for(;;){u8 n=pgm_read_byte(p+1);if(tick<n)return pgm_read_byte(p);tick-=n;p+=2;}}\n'
 (out/'walk_packed.h').write_text(head);(out/'walk-packing.json').write_text(json.dumps(dict(source_bytes=868,packed_bytes=len(pairs)+28,source_fields=868,run_count=len(pairs)//2,storage='shared-spi' if 'walk_run_table' in m else 'flash'),indent=2))
