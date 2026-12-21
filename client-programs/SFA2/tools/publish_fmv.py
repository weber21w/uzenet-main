"""Publish only the checked standalone experiment; keep the game ROM intact."""
from pathlib import Path
import hashlib,json,shutil,struct,zlib
R=Path(__file__).resolve().parents[1];O=R/'build/fmv';D=R/'default'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
u=(O/'FMV.uze').read_bytes();digest=sha(O/'FMV.uze')
checks=[json.loads((O/n).read_text()) for n in ('checks.json','stall-checks.json')]
assert all(c['passed'] and c['rom_sha256']==digest for c in checks)
assert checks[1]['injected_producer_pause_fields']==120
rom=(O/'FMV.bin').read_bytes();data=(O/'FMV.DAT').read_bytes()
assert len(rom)<=61440 and u[:7]==b'UZEBOX\1' and u[512:512+len(rom)]==rom
assert struct.unpack_from('<I',u,8)[0]==len(rom)
assert struct.unpack_from('<I',u,334)[0]==zlib.crc32(rom)&0xffffffff
assert struct.unpack_from('<I',u,405)[0]==len(data) and u[61952:]==data
game_before=sha(D/'SFA2.uze')
temp=D/'FMV.tmp.uze';shutil.copy2(O/'FMV.uze',temp);assert sha(temp)==digest;temp.replace(D/'FMV.uze')
assert sha(D/'SFA2.uze')==game_before
manifest=dict(rom_sha256=digest,game_rom_sha256=game_before,memory=json.loads((O/'memory.json').read_text()),startup_seconds=checks[0]['startup_seconds'],frames=825,fps=15,render_lines=118,queue_slots=64,packet_bytes=10240,stream_bytes_per_second=153600,buffer_pause_test_fields=120,limitations=['Standalone trial: holds the final title image; not yet integrated into the game or its Start-to-skip flow.','SD timing is emulator-tested; real cards still require hardware validation.','Uncompressed 4-bit video with a per-frame palette; original montage resampled to fit the Saturn track.'],source_sha256={p:sha(R/p) for p in ('fifo_display/fmv_main.c','tools/build_fmv.py','tools/export_fmv.py','tools/check_fmv.py')})
(O/'published.json').write_text(json.dumps(manifest,indent=2));print(json.dumps(manifest,indent=2))
