"""Verify resident SID table removal and retained standalone ADPCM lookup data."""
from pathlib import Path
import hashlib,json,re,subprocess,tempfile
R=Path(__file__).resolve().parents[1]
source=(R/'platform/sfa2/mixer/generated/three_luts.inc').read_text()
def plane(name):
 body=source.split(name+':',1)[1].split('.section',1)[0]
 return bytes(int(v) for line in body.splitlines() if line.startswith('.byte')
              for v in line.split('.byte')[1].strip().split(',') if v.strip())
names=('audio_music_delta','audio_music_next','audio_aux_delta','audio_aux_next')
tables={name:plane(name) for name in names}
assert [len(tables[n]) for n in names]==[256,256,360,360]
symbols={v[-1]:int(v[0],16) for line in (R/'default/Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
assert not any(n in symbols for n in names[:2]),'Unused music ADPCM tables remain in SID ROM'
rom=(R/'default/BARBARIN.UZE').read_bytes()
for name in names[2:]:
 address=symbols[name]
 assert address%512==0 and rom[512+address:512+address+len(tables[name])]==tables[name],name
with tempfile.TemporaryDirectory(prefix='barb-sid-luts-') as directory:
 obj=Path(directory)/'adpcm.o';raw=Path(directory)/'adpcm.bin'
 subprocess.run(['avr-gcc','-mmcu=atmega644','-DF_CPU=28636360UL',
  '-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=62','-DBARB_SID=0',
  '-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(R/'platform/sfa2'),'-I'+str(R.parents[1]/'kernel'),
  '-x','assembler-with-cpp','-c',str(R/'platform/sfa2/mixer/generated/three_luts.inc'),'-o',str(obj)],check=True)
 exported=subprocess.check_output(['avr-nm',str(obj)],text=True)
 assert all(re.search(r'\b'+name+r'$',exported,re.M) for name in names)
 subprocess.run(['avr-objcopy','-j','.progmem.data','-O','binary',str(obj),str(raw)],check=True)
 # Both 90-state auxiliary planes use 360 bytes, with explicit padding
 # to 512. Production puts menu helpers in those unused tails; this
 # fallback compiles BARB_SFA_VIDEO=0 and must retain zero padding.
 expected=b''.join(tables[name]+bytes((-len(tables[name]))%512)
                   if name in names[2:] else tables[name] for name in names)
 assert raw.read_bytes()==expected,'ADPCM fallback tables changed'
report=dict(passed=True,rom_sha256=hashlib.sha256(rom).hexdigest(),
 sid_table_bytes=1024,adpcm_table_bytes=1536,flash_reclaimed=512,
 active_aux_tables_unchanged=True,standalone_adpcm_tables_compiled=True,
 adpcm_fallback_tables_exact=True)
(R/'build/sid-table-check.json').write_text(json.dumps(report,indent=2)+'\n')
print(report)
