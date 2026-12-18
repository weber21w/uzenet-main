"""Move pause-only masks out of flash into the existing presentation cache."""
import json,re,struct

def generate(out):
 meta=json.loads((out/'frontend.json').read_text());head=(out/'presentation_assets.h').read_text()
 core=meta.get('effects_core_bytes',meta['effects_bytes']);disk=meta['effects_disk'];slot=meta['effects_slot']
 blob=bytearray((out/'FRONT.DAT').read_bytes()[:disk+core]);audio=(out/'audio_assets.h').read_text()
 def values(name):
  return bytes(map(int,re.search(name+r'[^=]*=\{([^}]+)\}',audio)[1].split(',')))
 ids=values('mk_pause_row_ids');rows=values('mk_pause_rows');assert len(ids)==64 and len(rows)==384
 assets=json.loads((out/'assets.json').read_text());groups=[];offsets=[]
 assert 'directional_kick_startup_sequences' in assets,'Install measured art with tools/pack_air_kick_startup.py before building this runtime'
 for f,actions in enumerate(assets['combat_sequences']):
  steps=actions[2][:];offsets.append(sum(map(len,groups)))
  if 'directional_kick_startup_sequences' in assets:
   assert len(steps)<=34 and len(assets['directional_kick_startup_sequences'][f])==16
   steps+=([0]*(34-len(steps)))+assets['directional_kick_startup_sequences'][f]
  groups.append(steps)
 hits=b''.join(struct.pack('<H',v) for group in groups for v in group)
 assert (slot+core+64+len(rows))>>16==(slot+core+64+len(rows)+len(hits)-1)>>16,'HitPose lookup must stay inside one SPI bank'
 combat_header=out/'combat_assets.h'
 combat_header.write_text(re.sub(r'(mk_hit_offsets[^=]*=)\{[^}]+\}',lambda match:match[1]+'{'+','.join(map(str,offsets))+'}',combat_header.read_text()))
 blob.extend(ids+rows+hits);size=core+len(ids)+len(rows)+len(hits)
 # Load-time offsets and frontend IDs do not belong in scarce program flash.
 fatal=b''.join(struct.pack('<I',int(v.removesuffix('UL'))) for v in re.search(r'mk_fatal_cache_offsets[^=]*=\{([^}]+)\}',(out/'fatal_runtime_offsets.h').read_text())[1].split(','))
 menus=bytes(meta['menu_sequence'])
 (out/'cold_cache.h').write_text(f'#define MK_FATAL_OFFSETS_CACHE {slot+size}UL\n#define MK_MENU_IDS_DISK {disk+size+len(fatal)}UL\n')
 blob.extend(fatal+menus);size+=len(fatal)+len(menus);assert size<=10000
 (out/'hit_cache.h').write_text(f'#define MK_HIT_CACHE {slot+core+64+len(rows)}UL\n')
 head=re.sub(r'#define MK_EFFECTS_BYTES \d+UL',f'#define MK_EFFECTS_BYTES {size}UL',head)
 head=re.sub(r'#define MK_PAUSE_CACHE \d+UL\n','',head)+f'#define MK_PAUSE_CACHE {slot+core}UL\n'
 extra=(out/'PUNCH_EXTRA.DAT')
 if extra.exists():
  head=re.sub(r'#define MK_PUNCH_EXTRA_\w+ \d+UL\n','',head)
  payload=extra.read_bytes();extra_slot=2797266
  reaction=out/'JUMP_REACTION.DAT'
  if reaction.exists() and assets.get('recovery_storage')!='resident-packed':
   extra_slot=2795000;prefix=reaction.read_bytes()
   assert len(prefix)<=2797266-extra_slot
   payload=prefix+bytes(2797266-extra_slot-len(prefix))+payload
  head+=f'#define MK_PUNCH_EXTRA_DISK {len(blob)}UL\n#define MK_PUNCH_EXTRA_SLOT {extra_slot}UL\n#define MK_PUNCH_EXTRA_BYTES {len(payload)}UL\n'
  blob.extend(payload)
 (out/'presentation_assets.h').write_text(head);(out/'FRONT.DAT').write_bytes(blob)
 p=out/'front_assets.h';p.write_text(re.sub(r'#define MK_FRONT_BYTES \d+UL',f'#define MK_FRONT_BYTES {len(blob)}UL',p.read_text()))
 meta.update(bytes=len(blob),effects_core_bytes=core,effects_bytes=size);(out/'frontend.json').write_text(json.dumps(meta,indent=2))
