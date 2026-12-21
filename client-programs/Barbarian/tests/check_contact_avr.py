"""Linked AVR contact tables, ABI and write bounds versus frozen-C fixtures."""
from pathlib import Path
import argparse,hashlib,json,re,subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'));import sfa_avr_model as avr
p=argparse.ArgumentParser();p.add_argument('--extra-fixtures',type=Path,action='append',default=[]);p.add_argument('--both-editions',action='store_true');args=p.parse_args()
O=R/'build/amiga-ground-roll';source=(O/'legacy.c').read_text()
# check_contact_legacy.py --spi generates packed, independent source fixtures.
source=source.replace('assert(memcmp(&actual,&expected,sizeof actual)==0);n++;', 'assert(memcmp(&actual,&expected,sizeof actual)==0);fwrite(&base,1,sizeof base,stdout);fwrite(&expected,1,sizeof expected,stdout);fwrite(&want,1,1,stdout);fwrite(&v,1,1,stdout);n++;')
source=re.sub(r'printf\("PASS: %u frozen contact cases:.*?n\);','',source)
(O/'linked-fixtures.c').write_text(source);subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(O/'linked-fixtures.c'),'-o',str(O/'linked-fixtures')],check=True)
data=subprocess.check_output([str(O/'linked-fixtures')])
ground=(O/'ground.c').read_text().replace('assert(memcmp(&g,&expected,sizeof g)==0);n++;', 'assert(memcmp(&g,&expected,sizeof g)==0);BarbarianState initial=expected;initial.positionSANG=37;fwrite(&initial,1,sizeof initial,stdout);fwrite(&expected,1,sizeof expected,stdout);fwrite(&want,1,1,stdout);fwrite(&victim,1,1,stdout);n++;')
ground=re.sub(r'printf\("PASS: %u standing/idle roll range.*?n\);','',ground)
(O/'linked-ground.c').write_text(ground);subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(O/'linked-ground.c'),'-o',str(O/'linked-ground')],check=True)
data+=subprocess.check_output([str(O/'linked-ground')])
for i,extra in enumerate(args.extra_fixtures):
 binary=O/('linked-extra-'+str(i));subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-DBARB_CONTACT_FIXTURES=1','-I',str(R),str(extra),'-o',str(binary)],check=True)
 data+=subprocess.check_output([str(binary)])
size=133;stride=2*size+2;assert len(data)%stride==0
avr.artifact=lambda profile,suffix:R/'default'/('Barbarian'+suffix)
class Contact(avr.AVR):
 def before_step(self):
  assert self.code[self.pc][1] not in ('cli','sei','in','out'),'Unexpected IRQ or hardware access'
  return False
editions=[('original','BARBARIN.UZE'),('public','BARBCENS.UZE')] if args.both_editions else [('original','BARBARIN.UZE')]
reports=[]
for edition,romname in editions:
 folder=R/'default/editions'/edition if args.both_editions else R/'default'
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 cpu=Contact(edition);cpu.sym=avr.symbols(edition);cpu.flash[:61440]=(folder/romname).read_bytes()[512:61952]
 assert cpu.sym['BarbarianContact']%2==0,'AVR contact entry is not word aligned'
 maximum=0;minimum=100000;cases=0
 for at in range(0,len(data),stride):
  initial=data[at:at+size];expected=data[at+size:at+2*size];result,victim=data[at+2*size:at+stride]
  cpu.mem[:]=bytes([165])*65536;cpu.mem[0x400:0x400+size]=initial;cpu.r[:]=[73]*32;cpu.r[1]=0;cpu.r[24]=0;cpu.r[25]=4;cpu.r[22]=victim;saved=cpu.r[:]
  cpu.calls=[];cpu.stack=[];cpu.cycles=0;cpu.run(cpu.sym['BarbarianContact'],-1)
  assert cpu.r[24]==result and cpu.mem[0x400:0x400+size]==expected,(cases,cpu.r[24],result)
  assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0
  assert not cpu.calls and not cpu.stack
  maximum=max(maximum,cpu.cycles);minimum=min(minimum,cpu.cycles);cases+=1
 reports.append(dict(edition=edition,cases=cases,minimum_cycles=minimum,maximum_cycles=maximum,sha256=hashlib.sha256((folder/romname).read_bytes()).hexdigest()))
report=dict(passed=True,cases=sum(r['cases'] for r in reports),minimum_cycles=min(r['minimum_cycles'] for r in reports),maximum_cycles=max(r['maximum_cycles'] for r in reports),abi_preserved=True,interrupts_unchanged=True,rom_sha256=reports[0]['sha256'],editions=reports)
(O/'linked-contact.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
