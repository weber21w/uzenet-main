"""Relocate unchanged encoded audio after graphics growth; no lossy re-encode."""
import json,re,struct
from pathlib import Path
OUT=Path(__file__).resolve().parents[1]/'build/actors'
m=json.loads((OUT/'audio.json').read_text());base=((max((OUT/'MK.DAT').stat().st_size,(OUT/'FRONT.DAT').stat().st_size)+65535)//65536)*65536;delta=base-m['base']
assert m['end']+delta<61*65536
p=OUT/'audio_assets.h';s=p.read_text()
# Only absolute SPI addresses occupy this numeric range; disk offsets/lengths
# are smaller. Restrict substitutions to address-bearing declarations.
for prefix in ['#define MK_AUDIO_BASE ','#define MK_MUSIC_SLOT ','#define MK_AUDIO_EFFECT_TABLE ','static const u32 mk_audio_offsets','static const struct {u32 address;u16 quads;} mk_music_segments','static const struct {u32 address;u16 pairs;u8 first0,first1;} mk_effects']:
 lines=s.splitlines();s='\n'.join(re.sub(r'(\d+)UL',lambda x:str(int(x[1])+delta)+'UL',line) if line.startswith(prefix) else line for line in lines)+'\n'
p.write_text(s)
for key in ['base','music_slot','end']:m[key]+=delta
if 'effect_table_disk' in m:
 data=bytearray((OUT/'AUDIO.DAT').read_bytes())
 for i in range(len(m['clips'])):
  pos=m['effect_table_disk']+i*8;address=struct.unpack_from('<I',data,pos)[0]
  if address and i<45:struct.pack_into('<I',data,pos,address+delta)
 (OUT/'AUDIO.DAT').write_bytes(data);m['effect_table_address']+=delta
m['free_before_framebuffers']=61*65536-m['end']
for i,clip in enumerate(m['clips']):
 if i<45 or 'cues_slot' not in m:clip['offset']+=delta
for segment in m['segments']:segment['address']+=delta
(OUT/'audio.json').write_text(json.dumps(m,indent=2));print(dict(base=base,free=m['free_before_framebuffers']))
