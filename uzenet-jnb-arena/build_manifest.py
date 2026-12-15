"""Record native module, cartridge and shared gameplay provenance for release."""
from pathlib import Path
import hashlib,json,struct
root=Path(__file__).resolve().parent
project=root.parent;game=project/'client-programs/JumpnBump'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
rom=game/'default/JUMPNBMP.UZE';blob=rom.read_bytes()
assert b'UZROMID1JNBBOT01'+struct.pack('<I',76) in blob[512:121*512]
assert len(blob)==121*512+struct.unpack_from('<I',blob,0x195)[0]
inputs=[root/'engine.c',root/'build_tables.py',project/'custom-firmware/include/un_jnb_arena.h',
        game/'JumpnBump.c',game/'JumpnBump.h',game/'gameplay/jnb_bot_routes.h',
        game/'gameplay/jnb_bot_routes.inc',game/'data/gameplay_bg.inc',root/'stubs/avr/pgmspace.h']
inputs+=sorted((game/'gameplay').glob('*ref.inc'))
record={'format':'UZENET-JNB-NATIVE-ARENA','abi':2,'compatibility':76,
        'module_sha256':sha(root/'build/jnb-engine.so'),'rom_sha256':sha(rom),
        'rom_size':len(blob),'configuration_hex':(b'JNBBOT01'+struct.pack('<I',76)+b'JB\x02\0'+bytes([1,4,33])).hex(),
        'sources':{str(p.relative_to(project)):sha(p) for p in inputs},
        'deployment_status':'local candidate; no live deployment'}
(root/'build/manifest.json').write_text(json.dumps(record,indent=2)+'\n')
print('PASS native arena release provenance and single-file ROM packaging')
