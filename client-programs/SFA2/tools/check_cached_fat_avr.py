"""Linked AVR FAT16/32 + real cache dispatch on fragmented sparse media.

The original C FAT reader is the oracle. Only raw sector transport, mount
initialization and bus/audio guards are doubled; FAT traversal and cache
ownership/copying execute their actual linked AVR instructions.
"""
import argparse,ast,hashlib,json,random,struct,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);O=p.parse_args().build.resolve()
g={'__file__':str(R/'tools/check_fat_file_assembly.py')};argv=sys.argv;sys.argv=['check_fat_file_assembly.py','--build',str(O)]
s=(R/'tools/check_fat_file_assembly.py').read_text();exec(s[:s.index('rng=random.Random(182017)')],g);sys.argv=argv
Device=g['Device'];fs_make=g['fs_make'] if 'fs_make'in g else None
# Definitions after the normal test's oracle construction are pure fixtures.
exec(s[s.index('def fs_make('):s.index('\ndef check(',s.index('def fs_make('))]if '\ndef check('in s[s.index('def fs_make('):]else s[s.index('def fs_make('):s.index('\nfor ',s.index('def fs_make('))],g)
fs_make,media=g['fs_make'],g['media']
mount_source=(R/'tools/check_fat_mount_assembly.py').read_text();g['g']=g
for node in ast.parse(mount_source).body:
 if isinstance(node,ast.FunctionDef)and node.name in('boot','directory'):exec(ast.get_source_segment(mount_source,node),g)
class Cached(Device):
 def fresh(self,*a,**kw):
  super().fresh(*a,**kw);self.raw_reads=0;self.fail_sector=None
 def before_step(self):
  name=None
  for n in('SdReadAttempt','AudioBusWait','AudioRefill','WaitUs'):
   if self.pc==self.sym.get(n):name=n;break
  if name:
   if name=='SdReadAttempt':
    lba=int.from_bytes(bytes(self.r[12:16]),'little');off=self.word(10);n=self.word(8);dest=self.word(28)
    assert self.get_cache('walk_busy')==1 and off+n<=512 and n
    data=bytes(self.sectors.get(lba,bytes((lba*13+i*37+11)&255 for i in range(512))))
    failed=lba==self.fail_sector;self.trace.append((bool(dest),lba,off,n,failed,hashlib.sha256(data[off:off+n]).hexdigest()));self.raw_reads+=1
    if not failed:self.mem[dest:dest+n]=data[off:off+n]
    for r in(0,*range(18,28),30,31):self.r[r]=(r*73+len(self.trace)*11)&255
    self.setword(24,int(failed));self.c=self.z=self.s=1
   else:
    for r in(0,*range(18,28),30,31):self.r[r]=(r*79+len(self.trace)*17)&255
    self.c=self.z=self.s=1
   self.pc=self.calls.pop();self.cycles+=4;return False
  # Retain the existing FAT model's local-stack handling, but execute the
  # actual disk_readp cache rather than its old disk_readp mock.
  entry=self.sym['disk_readp'];self.sym['disk_readp']=-1
  try:return super().before_step()
  finally:self.sym['disk_readp']=entry
 def get_cache(self,n):return self.mem[self.sym[n]]
 def control(self,n):
  saved=self.r[:];self.run(self.sym[n],-1)
  assert not self.stack and not self.calls and self.r[1]==0
  assert all(self.r[i]==saved[i]for i in(*range(2,18),28,29))
class Original(Device):
 def before_step(self):
  if self.pc==self.sym.get('disk_readp')and int.from_bytes(bytes(self.r[20:24]),'little')==self.fail_sector:self.fail=len(self.trace)
  return super().before_step()
old,new=Original(g['oracle']()),Cached(O);rng=random.Random(20261220);cases=0;old_reads=new_reads=0;scenarios=[]
def check(name,args):
 global cases
 before=int.from_bytes(new.mem[0x5500+22:0x5500+26],'little');length=int.from_bytes(new.mem[0x5500+26:0x5500+30],'little')
 a,b=old.api(name,args),new.api(name,args)
 assert a[:5]==b[:5],(name,args,[(v[0],v[1].hex(),v[3].hex())for v in(a,b)])
 if name=='pf_read'and not b[0]and args[0]:
  got=int.from_bytes(b[3][1:3],'little');assert got==min(args[1],length-before)
  expected=bytearray()
  for offset in range(before,before+got):
   cluster=chain[offset//(csize*512)];sector=10000+(cluster-2)*csize+offset//512%csize
   expected.append((sector*13+(offset%512)*37+11)&255)
  assert new.mem[args[0]:args[0]+got]==expected,('independent file bytes',name,args,before)
 cases+=1
 return b[0]
for kind in(2,3):
 for csize in(1,8,128):
  # Physically separated clusters; order is deliberately not ascending.
  chain=list(range(7,207,3));rng.shuffle(chain);chain=tuple(chain);length=len(chain)*csize*512-17
  fs=fs_make(kind=kind,size=csize,n=5000,length=length,origin=chain[0],cluster=chain[0]);sectors=media(kind,chain)
  for c in(old,new):c.fresh(fs,sectors);c.fail_sector=None
  new.control('SdCacheBegin')
  for _ in range(72):check('pf_read',(0x3003,512))
  for _ in range(90):
   at=rng.randrange(length+2048);check('pf_lseek',(at,));check('pf_read',(0x3003,rng.choice((1,7,511,512,513,1024))))
  o=len(old.trace);n=new.raw_reads;old_reads+=o;new_reads+=n;assert n<o,(kind,csize,o,n)
  scenarios.append(dict(fat=16 if kind==2 else 32,cluster_sectors=csize,fragments=len(chain),uncached_commands=o,cached_commands=n))
  new.control('SdCacheEnd');assert new.get_cache('sd_cache_state')==0
# A larger scattered FAT32 file exercises long seeks and reverse traversal.
kind=3;csize=2;chain=list(range(7,1418));rng.shuffle(chain);chain=tuple(chain);length=len(chain)*1024-17
fs=fs_make(kind=3,size=2,n=5000,length=length,origin=chain[0],cluster=chain[0]);sectors=media(3,chain)
for c in(old,new):c.fresh(fs,sectors);c.fail_sector=None
new.control('SdCacheBegin')
for at in(0,length-512,length//2,3,length-1,65535,1048576,127,length+100):
 check('pf_lseek',(at,));check('pf_read',(0x3003,1024))
old_reads+=len(old.trace);new_reads+=new.raw_reads
scenarios.append(dict(fat=32,cluster_sectors=2,fragments=1411,uncached_commands=len(old.trace),cached_commands=new.raw_reads))
# Mount BPBs and walk root directories through the actual cache as well.
# These include partition tables, multiple slices of the same BPB/sector,
# FAT16 roots, and FAT32 roots split across a fragmented chain.
for filesystem in(2,3):
 for cluster_sectors in(1,8,128):
  for partition in(False,True):
   volume=g['boot'](filesystem,cluster_sectors,5000 if filesystem==2 else 70000,partition,roots=512 if filesystem==2 else 0,fatsize=600)
   initial=rng.randbytes(42)
   for c in(old,new):c.fresh(initial,volume);c.fail_sector=None
   new.control('SdCacheBegin');assert check('pf_mount',())==0
  for index in(0,15,16,31,47,80):
   directory_fs,directory_sectors=g['directory'](filesystem,cluster_sectors,index)
   for c in(old,new):c.fresh(directory_fs,directory_sectors);c.fail_sector=None
   new.control('SdCacheBegin');assert check('pf_open',())==0
# Disk errors propagate through FAT identically, although a cache fill retries
# its raw read eight times before the FAT layer sees the failure.
for fail in(10000+(chain[0]-2)*2,100+(chain[0]*4)//512):
 for c in(old,new):c.fresh(fs,sectors);c.fail_sector=fail
 new.control('SdCacheBegin');check('pf_read',(0x3003,2048));assert new.get_cache('sd_cache_state')in(1,2)
report=dict(passed=True,cases=cases,scenarios=scenarios,fat16_fat32=True,fragmented_chain_and_long_random_seeks=True,partitioned_and_superfloppy_mounts=True,fragmented_FAT32_root_and_FAT16_directory=True,independent_file_bytes_exact=True,EOF_short_reads_and_FAT_state_exact=True,read_errors_propagate=True,actual_linked_cache_and_FAT_code=True,transport_only_mocked=True,uncached_commands=old_reads,cached_commands=new_reads,callee_ABI=True,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'cached-fat-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
