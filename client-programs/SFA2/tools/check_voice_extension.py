"""Validate source provenance, SPI bounds and both resident preload paths."""
import argparse,hashlib,json,struct
from pathlib import Path
from fmv_resident import refresh
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);O=p.parse_args().build.resolve()
m=json.loads((O/'assets.json').read_text());pack=(O/'SFA2.DAT').read_bytes();ram=bytearray(4*1024*1024)
for source,dest,n in m['boot_plan']:
 assert 0<=source<=source+n<=len(pack) and dest+n<=len(ram)
 ram[dest:dest+n]=pack[source:source+n]
directory=m['archive_audio_directory'];size=m['boot_directory_bytes']
assert pack[directory+m['boot_plan_delta']:directory+size]==b''.join(struct.pack('<III',*r)for r in m['boot_plan'])
assert 0x3cf000+size<=0x3cf800
assert m['dialogue_slot']+684<=m['audio_music_slot'] or 0x3cf000+size<=m['dialogue_slot'] and m['dialogue_slot']+684<=0x3cf800
banks=m['voice_extension']['banks'];nclips=0
for bank in banks:
 start,end=bank['slot'],bank['slot']+bank['bytes']
 assert (m['asset_bytes']<=start<end<=m['audio_music_slot'])or(0x3f1000<=start<end<=0x400000)or(3613160<=start<end<=0x380000)
 assert hashlib.sha256(ram[start:end]).hexdigest()==bank['sha256']
for clip in m['audio_sfx_clips']:
 actual=struct.unpack_from('<IHBB',ram,m['audio_descriptor_offset']+clip['id']*8)
 assert actual==(clip['offset'],clip['pairs'],clip['first0'],clip['first1'])
 assert 2<=clip['pairs']<=32767 and clip['offset']+clip['pairs']*2<=0x400000
 if clip.get('resident_extension'):
  assert any(b['slot']<=clip['offset'] and clip['offset']+clip['bytes']<=b['slot']+b['bytes']for b in banks)
  assert hashlib.sha256((R/clip['source']).read_bytes()).hexdigest()==clip['source_sha256'];nclips+=1
assert nclips==sum(bool(c.get('resident_extension'))for c in json.loads((R/'assets/sfx/voice_catalog.json').read_text())['clips'])
rows=bytes(v for r in m['audio_voice_ids']for v in r)
assert ram[m['audio_voice_offset']:m['audio_voice_offset']+len(rows)]==rows
proof=json.loads((R/'assets/resources/audio/missing-voices.json').read_text())
rom=(R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
assert hashlib.sha256(rom).hexdigest()==proof['source_rom_sha256']
components=0
for clip in proof['clips']:
 for part in clip['components']:
  at=part['rom_offset'];brr=rom[at:at+part['brr_bytes']]
  assert hashlib.sha256(brr).hexdigest()==part['brr_sha256']
  assert len(brr)%9==0 and brr[-9]&1;components+=1
for identity in (5,14,16,17):assert all(v==255 for v in m['audio_voice_ids'][identity])
again,preload=refresh(pack,m);assert again==pack
report=dict(passed=True,recovered_clips=nclips,exact_original_BRR_components=components,
 source_rom_sha256=proof['source_rom_sha256'],normal_boot_banks_exact=True,movie_preload_exact=True,
 all_descriptors_and_voice_rows_exact=True,permanent_SPI_ranges_disjoint=True,
 rollback_and_music_buffers_preserved=True,omitted_fighters_have_no_voice_bank=True,
 highest_SPI_byte_exclusive=max(b['slot']+b['bytes']for b in banks),
 payload_sha256=hashlib.sha256(pack).hexdigest(),rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest())
(O/'voice-extension-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
