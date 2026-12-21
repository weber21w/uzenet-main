"""Validate the disk archive and its non-overlapping 4 MB resident layout."""
import hashlib,json,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';m=json.loads((O/'assets.json').read_text());a=(O/'WALK.DAT').read_bytes();u=(O/'SFA2.uze').read_bytes();roster=json.loads((R/'assets/fighters.json').read_text())
assert len(a)==m['archive_bytes'] and u[61952:]==a
assert m['asset_bytes']<m['audio_music_slot']
assert m['audio_music_slot']+max(m['audio_music_sizes'])<0x3d0000
assert 0x3e0000+25600<=4*1024*1024
n=len(roster)
assert len(m['archive_fighters'])==len(m['archive_stages'])==n
assert len(m['archive_music'])==n+4 and len(m['archive_versus'])==n*n
assert 0x280000+max(m['audio_music_sizes'][:n])<=0x340000
assert 0x340000+sum(m['audio_music_sizes'][i] for i in (n,n+1,n+3))<=0x380000
assert 0x280000+m['audio_music_sizes'][n+2]<=0x340000
assert m['sprite_offset']+m['intro_bytes']<=m['scene_script_slot']
assert m['scene_script_slot']+m['scene_script_bytes']<=m['sprite_offset']+2*524288
assert m['selection_resident_offset']+(n+1)*25600<=m['sprite_offset']+m['fighter_bank_bytes']
assert 0x380000+25600<=0x3d0000
assert 0x380000+25600<=m['menu_idle_slot'] and m['menu_idle_slot']+m['menu_idle_bytes']<=0x3d0000
import struct
directory=b''.join(struct.pack('<IH',s['offset'],s['quads']) for s in m['audio_segments'])+bytes(v for row in m['audio_tracks'] for v in row)
assert len(directory)==m['fighter_directory_delta']
directory+=b''.join(struct.pack('<4I',*bank,stage) for bank,stage in zip(m['archive_fighters'],m['archive_stages']))
assert len(directory)==m['music_directory_delta']
directory+=b''.join(struct.pack('<2I',*entry) for entry in m['archive_music'])
directory+=b''.join(struct.pack('<III',*entry) for entry in m['boot_plan'])
assert a[m['archive_audio_directory']:m['archive_audio_directory']+len(directory)]==directory
assert m['asset_bytes']<=m['audio_music_slot']
assert m['menu_idle_slot']+m['menu_idle_bytes']<=m['ui_slot']
assert m['ui_slot']+m['ui_bytes']<=m['announcer_slot']
assert m['announcer_slot']+m['announcer_bytes']<=0x3cf000
assert m['announcer_disk_offset']+m['announcer_bytes']==m['archive_audio_directory']
assert m['archive_audio_directory']+len(directory)<=m['archive_fmv']
from export_sparks import generate as generate_sparks, combo_pixels, SPARK_SLOT
spark_pixels=generate_sparks(m['palettes'])+combo_pixels()
fmv_end=m['archive_fmv']+m.get('fmv_frames',825)*12800
assert m['archive_fmv']%512==0 and a[fmv_end:]==spark_pixels
assert 0x3cf000+len(directory)<=SPARK_SLOT and SPARK_SLOT+len(spark_pixels)<=0x3d0000
resident=bytearray(4194304)
for i in range(m.get('fmv_frames',825)):
 for j in range(5):
  pos=m['archive_fmv']+i*12800+10240+j*512
  address,size=struct.unpack_from('<IH',a,pos)
  assert size<=506 and address+size<=len(resident)
  if size:assert address+size<=0x10000 or address>=0x10000+32*10240
  resident[address:address+size]=a[pos+6:pos+6+size]
for source,address,size in m['boot_plan'][4:]:assert resident[address:address+size]==a[source:source+size]
assert 0x3cf000+len(directory)<=0x3d0000
for i in range(n,n+4):
 offset,size=m['archive_music'][i];assert a[offset:offset+size]==(O/f'music-{i}.bin').read_bytes()
for offset in m['archive_versus']:assert len(a[offset:offset+25600])==25600
stage_hashes=[]
for i,f in enumerate(roster):
 normal,alternate,size=m['archive_fighters'][i]
 assert 0<size<=m['fighter_bank_bytes']
 assert a[normal:normal+size]==(O/f'fighter-{i}-normal.bin').read_bytes()
 assert a[alternate:alternate+size]==(O/f'fighter-{i}-alternate.bin').read_bytes()
 for r in m['pose_library']:
  if r['fighter']==i:assert 0<=r['offset']-m['sprite_offset'] and r['offset']-m['sprite_offset']+r['bytes']<=size
 stage=m['archive_stages'][i];assert a[stage:stage+51200]==(O/f"stage-{f.get('key',f['name'].lower())}.bin").read_bytes()
 stage_hashes.append(hashlib.sha256(a[stage:stage+25600]).hexdigest())
 music,size=m['archive_music'][i];assert a[music:music+size]==(O/f'music-{i}.bin').read_bytes()
assert len(set(stage_hashes))==len(roster)
report=dict(passed=True,rom_sha256=hashlib.sha256(u).hexdigest(),fighters=len(roster),distinct_stages=len(set(stage_hashes)),resident_bytes=m['asset_bytes'],archive_bytes=len(a),resident_limit=4194304)
(O/'archive-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
