"""Prove linker relaxation did not shorten scanout, mixer or SPI timing."""
import re,subprocess,json,hashlib,os
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
BIN=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
def dump(*args):return subprocess.check_output([str(BIN/'avr-objdump.exe') if os.name=='nt' else 'avr-objdump',*map(str,args)],text=True)
mapping=(O/'SFA2-walk.map').read_text().split('Linker script and memory map')[1]
entries=re.findall(r'^ (\.[\w.]+)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+([^\n]+)',mapping,re.M)
checked=[]
for name in ('uzeboxVideoEngineCore','compositor','spiram','three'):
 obj=O/(name+'.o');relocations=dump('-r',obj)
 calls=re.findall(r'^\w+\s+R_AVR_CALL\s+([^\n]+)',relocations,re.M)
 # RowCore's labelled foreground call has no cycle-exact requirement. All
 # pixel/mixer/SPI paths, including SpanCore itself, retain their widths.
 assert calls==(['.text.SpanCore'] if name=='compositor' else []),(name,calls)
 sections={s:int(n,16) for s,n in re.findall(r'^\s*\d+\s+(\S+)\s+([0-9a-f]+)',dump('-h',obj),re.M)}
 for section,address,size,path in entries:
  if path.strip().replace('\\','/').endswith('/'+name+'.o') and (section.startswith('.text') or section=='.vectors'):
   assert int(size,16)==sections[section] or (name=='compositor' and section=='.text.RowCore' and int(size,16)==sections[section]-2),(name,section,size,sections[section])
   checked.append(dict(object=name,section=section,bytes=int(size,16),saved=sections[section]-int(size,16)))
assert len(checked)>20,len(checked)
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),sections=checked)
(O/'fixed-assembly-checks.json').write_text(json.dumps(report,indent=2));print('Assembly sections audited:',len(checked),'foreground bytes saved:',sum(c['saved'] for c in checked))
