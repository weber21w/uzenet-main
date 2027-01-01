"""Linked jump getters versus native scripts, with an optional prior-ROM comparison."""
import argparse,hashlib,json,sys
from pathlib import Path
from avr_spi_address import read_address
from avr_c_stack import CStack
from native_picture import Pictures,asset_dir
from psx_assets import Disc,Fighter
from source_jump import poses,FIELDS
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--reference',type=Path,default=ROOT/'build/raster-clock-candidate');p.add_argument('--candidate',type=Path,default=asset_dir());a=p.parse_args()
paths={'old':a.reference.resolve(),'new':a.candidate.resolve()}
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'));import audio_avr_model as avr
avr.artifact=lambda profile,suffix:paths[profile]/('MK'+suffix)
class CPU(CStack,avr.AVR):
 def io_read(self,p):return self.mem[32+p]
 def io_write(self,p,v):self.mem[32+p]=v

def load(name):
 path=paths[name];c=CPU(name);c.sym={v[-1].split('.lto_priv.')[0]:int(v[0],16)&65535 for l in (path/'MK.sym').read_text().splitlines() if len(v:=l.split()) in (3,4)}
 c.bank=(path/'MK.DAT').read_bytes();rom=(path/'MK.bin').read_bytes();uze=(path/'UMK3.UZE').read_bytes();assert uze[512:512+len(rom)]==rom;c.flash[:len(rom)]=rom
 c.breakpoints={c.sym['Read']};c.reads=c.read_bytes=0;c.mem[256:4352]=bytes(4096)
 from check_model_rules import seed
 seed(c,c.sym,path)
 return c
old=load('old') if (paths['old']/'MK.elf').exists() else None;new=load('new')
assert 'NativeJumpFrame' in new.sym,'The new linked pose-table getter must be present'
meta=json.loads((paths['new']/'jump-poses.json').read_text());assert meta['table']['fields']==FIELDS and meta['table']['record_bytes']==2
pictures=Pictures(paths['new']);expected={};disc=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')));exe=disc.get('MK3.EXE')
for name,f in [('KANO',1),('SUBZERO',2),('SONYA',3),('LKANG',5),('ROBO1',6),('ROBO2',4),('SWAT',7),('ROBO3',8)]:
 fighter=Fighter(disc.get(name+'/'+name+'.BIN'),exe);mapping={}
 for animation in (22,26,27):
  raw=fighter.animation(animation);packed=pictures.animation(f,animation);assert len(raw)==len(packed)
  for r,q in zip(raw,packed):
   if r in mapping:assert mapping[r]==q
   mapping[r]=q
 for kind in range(3):
  for end in (39,40):expected[f,kind,end]=[17 if r is None else mapping[r] for r in poses(fighter,kind,end)]
disc.file.close()
def put(c,n,p,v,size=1):
 address=c.sym[n]+p*size;c.mem[address:address+size]=(v&((1<<(size*8))-1)).to_bytes(size,'little')
def call(c,f,p,face,direction,end,age,current):
 for q in (0,1):put(c,'mk_fighter',q,f)
 put(c,'mk_round_winner',0,255);put(c,'mk_native_jump',p,1);put(c,'mk_stance',p,4);put(c,'mk_movement_step',p,age);put(c,'mk_jump_fields',p,end);put(c,'jump_dx',p,direction);put(c,'attack_facing',p,face);put(c,'native_jump_saved',p,17,2)
 c.r[:]=[0]*32;c.r[24]=p;c.r[22]=current;c.calls=[];c.stack=[];c.c=c.z=c.t=c.s=0;c.mem[0x5d:0x5f]=bytes([255,16]);pc=c.sym['PsxPictureAt']
 for _ in range(16):
  c.run(pc,-1)
  if c.pc!=c.sym['Read']:break
  address=read_address(c,c.sym);dst=c.word(20);n=c.word(18)
  assert 0<n<=32 and address+n<=len(c.bank),(address,n)
  c.mem[dst:dst+n]=c.bank[address:address+n];c.reads+=1;c.read_bytes+=n;c.pop();c.pop();pc=c.calls.pop()
 else:raise AssertionError('getter did not return')
 return c.word(24)
cases=0
for f in (1,2,3,5,6,4,7,8):
 for player in (0,1):
  for face in (0,1):
   for direction in (-24,0,24):
    kind=0 if not direction else 1+int((direction<0)!=bool(face))
    for end in (39,40):
     for current in (0,1):
      for age in (*range(48),255):
       actual_age=age if current or not age else age-1
       wanted=expected[f,kind,end][min(actual_age,FIELDS-1)]|(face<<15)
       reference=call(old,f,player,face,direction,end,age,current) if old else wanted
       before=new.reads;after=call(new,f,player,face,direction,end,age,current)
       assert reference==after==wanted,(f,player,face,direction,end,age,current,reference,after,wanted)
       assert new.reads-before==int(actual_age!=0),'jump getter did not use exactly one pose-table read'
       cases+=1
 print('Native jump pose equivalence:',f,flush=True)
report=dict(passed=True,uze_sha256=hashlib.sha256((paths['new']/'UMK3.UZE').read_bytes()).hexdigest(),reference_uze_sha256=hashlib.sha256((paths['old']/'UMK3.UZE').read_bytes()).hexdigest() if old else None,cases=cases,spi_reads=dict(before=old.reads if old else None,after=new.reads),spi_bytes=dict(before=old.read_bytes if old else None,after=new.read_bytes),scope='Actual linked getters versus source-executed native jump scripts; all supported fighters, both players/facings/current modes, upright and both angled directions,39/40-field flights, ages0..47 and255. Prior-ROM comparison is additional evidence when available. No complete-gameplay or hardware claim.')
(paths['new']/'jump-poses-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
