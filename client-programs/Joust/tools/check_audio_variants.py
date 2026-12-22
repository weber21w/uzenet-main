"""Check actual foreground playback/scheduling and the new ADPCM pack."""
import hashlib,json,re,subprocess,sys,struct,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from joust_audio_codegen import generate_pack_header
b=ROOT/'default/native/audio-variant-check';inc=b/'avr';inc.mkdir(parents=True,exist_ok=True)
(inc/'pgmspace.h').write_text('#define PROGMEM\n#define pgm_read_byte(p) (*(const unsigned char*)(p))\n')
pack=ROOT/'default/audio-complete/JOUST.SFX';generate_pack_header(b,pack)
source=(ROOT/'joust_audio.c').read_text()
def body(name):
 match=re.search(r'^void '+name+r'\([^)]*\)\s*\{',source,re.M);assert match
 depth=1;end=match.end()
 while depth:depth+=(source[end]=='{')-(source[end]=='}');end+=1
 return source[match.start():end]
(b/'audio_variant_functions.h').write_text('\n'.join(body(n) for n in ['JoustAudio_Play','JoustAudio_EndSkid','JoustAudio_Stop','JoustAudio_Service']))
subprocess.run(['gcc','-std=c99','-O2','-ffunction-sections','-fdata-sections','-DJOUST_SAMPLE_AUDIO=1','-DJOUST_NATIVE_VIDEO=0','-I'+str(b),'-I'+str(ROOT/'include'),str(ROOT/'tests/audio_variant_host.c'),str(ROOT/'src/platform_stub.c'),str(ROOT/'src/ram.c'),'-Wl,--gc-sections','-o',str(b/'check')],check=True)
subprocess.run([str(b/'check')],check=True)
m=json.loads((pack.parent/'manifest.json').read_text());data=pack.read_bytes()
assert data[:8]==b'JOUST4\0\3' and len(data)<=131072 and zlib.crc32(data[32:])==struct.unpack_from('<I',data,16)[0]
assert hashlib.sha256(data).hexdigest()==m['sha256']
for index in range(19):
 offset,size,count,flags,crc=struct.unpack_from('<IIHHI',data,32+index*16)
 assert size*2==count and not flags and zlib.crc32(data[offset:offset+size])==crc
assert len({m['samples'][n]['source_sha256'] for n in [0,6,7,10,12]})==5
assert not any(row['name'].startswith('7800-') for row in m['samples'])
for index,command in ((3,0x14),(8,0x19),(13,0x0c)):
 row=m['samples'][index];assert row['source']=='original arcade sound ROM via MAME 6800 core' and row['command_events'][0]['command']==command
report=dict(arcade_replacement_indices=[3,8,13],no_7800_recordings=True,pack_bytes=len(data),spare_bytes=131072-len(data),pack_sha256=m['sha256'],original_arcade_crc32='f1835bdd',variant_indices=[0,6,7,10,12],foreground_and_platform_checks=True,per_clip_crcs_checked=19)
(b/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
