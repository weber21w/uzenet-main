"""Undo four-byte outlines that became four-byte CALLs after placement.

Restore only two original non-control instructions from the independently
linked compiler reference. Code length, all symbols and all other ELF bytes
stay fixed. This removes call overhead where outlining bought no code bytes.
"""
from pathlib import Path
import hashlib,json,struct
from fixed_asm import Elf

def apply(elf_path,reference_path,dest):
 elf_path=Path(elf_path);reference_path=Path(reference_path);dest=Path(dest)
 report_path=dest/'restored-sites.json';before=elf_path.read_bytes();before_sha=hashlib.sha256(before).hexdigest()
 if report_path.exists():
  previous=json.loads(report_path.read_text())
  if previous['elf_after_sha256']==before_sha:return previous
 current=Elf(elf_path);reference=Elf(reference_path);info=json.loads((dest/'outlining.json').read_text())
 ram=lambda e:{n:(v['value'],v['size']) for n,v in e.symbols.items() if v['value']>=0x800000}
 assert ram(current)==ram(reference),'The reference SRAM layout must match before restoring absolute operands'
 fixed=[(v['value'],current.symbols[n[:-5]+'end']['value']) for n,v in current.symbols.items() if n.startswith('__fixed_') and n.endswith('_begin')]
 assert (sum(b-a for a,b in fixed),len(fixed)) in ((2578,17),(2478,16)), 'Unexpected protected assembly configuration'
 text=next(s for s in current.sections if s['name']=='.text');groups={g['name']:g for g in info['groups']};raw=bytearray(before);restored=[];used=set()
 for site in info['sites']:
  if site['tail'] or site['instruction_count']!=2:continue
  label=site['label'];old_start=reference.symbols[label]['value'];old_end=reference.symbols[label+'_end']['value'];at=current.symbols[label]['value'];end=current.symbols[label+'_end']['value']
  if old_end-old_start!=4 or end-at!=4:continue
  image=current.at(at,4)
  # All targets are in the physical64KiB image. A long CALL has this exact
  # opcode prefix; tail-relaxed JMPs are deliberately not restored here.
  if image[:2]!=bytes((14,148)):continue
  helper=current.symbols[site['helper']]['value'];assert int.from_bytes(image[2:4],'little')*2==helper
  assert not any(a<at+4 and at<b for a,b in fixed)
  function=current.symbols[site['function']];assert function['value']<=at and at+4<=function['value']+function['size']
  assert not used.intersection(range(at,at+4));used.update(range(at,at+4))
  group=groups[site['helper']];assert len(group['instructions'])==2
  assert all(instruction.split()[0] not in ('call','rcall','jmp','rjmp','ret','reti','cpse','sbrc','sbrs','in','out','push','pop') and not instruction.split()[0].startswith('br') for instruction in group['instructions'])
  original=reference.at(old_start,4);offset=text['offset']+at-text['address'];assert before[offset:offset+4]==image;raw[offset:offset+4]=original
  restored.append(dict(label=label,function=site['function'],helper=site['helper'],pc=at,reference_pc=old_start,before=image.hex(),after=original.hex()))
 assert len(raw)==len(before)
 changed={n for n,(a,b) in enumerate(zip(before,raw)) if a!=b};allowed={text['offset']+at-text['address']+k for row in restored for at in (row['pc'],) for k in range(4)}
 assert changed<=allowed
 temporary=elf_path.with_suffix('.restored.tmp');temporary.write_bytes(raw);temporary.replace(elf_path)
 result=dict(passed=True,experimental=True,production_ready=False,elf_before_sha256=before_sha,elf_after_sha256=hashlib.sha256(raw).hexdigest(),reference_elf_sha256=hashlib.sha256(reference_path.read_bytes()).hexdigest(),outlining_report_sha256=hashlib.sha256((dest/'outlining.json').read_bytes()).hexdigest(),restored_sites=restored,restored_site_count=len(restored),code_length_unchanged=True,sram_layout_unchanged=True,symbol_addresses_unchanged=True,protected_assembly_bytes=sum(b-a for a,b in fixed),checker_source_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),scope='Only four-byte body CALLs replacing exactly two original instructions/four bytes. Raw original compiler-reference bytes restored at the same-sized sites, identical SRAM addresses, no PC-relative or control instructions and no protected assembly overlap. Live speed, fragment and whole-game checks remain required.')
 report_path.write_text(json.dumps(result,indent=2)+'\n');return result
