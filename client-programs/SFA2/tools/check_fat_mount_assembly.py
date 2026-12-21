"""Compare actual linked FAT mount/root lookup with independent Petit FAT C."""
import argparse,hashlib,json,random,struct,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/fat');O=p.parse_args().build.resolve()
g={'__file__':str(R/'tools/check_fat_file_assembly.py')};saved=sys.argv;sys.argv=['check_fat_file_assembly.py','--build',str(O)];exec((R/'tools/check_fat_file_assembly.py').read_text().split('rng=random.Random(182017)')[0],g);sys.argv=saved
# pf_open_root_sfn is deliberately unreferenced by the game. Link its same
# source in a standalone fixture to validate that retained optional entry.
d=O/'fat-mount-fixture';d.mkdir(exist_ok=True);(d/'fixture.S').write_text('.section .text\n.global disk_readp,disk_initialize\ndisk_readp: ret\ndisk_initialize: ret\n')
cc=R/'build/toolchains/avr/bin/avr-gcc';cmd=[str(cc),'-mmcu=atmega644','-Os','-nostartfiles','-Wl,--gc-sections,-e,pf_mount,-u,pf_open,-u,pf_open_root_sfn,-u,pf_read,-u,pf_lseek',str(R/'fifo_display/fat_file.S'),str(R/'fifo_display/fat_mount.S'),str(d/'fixture.S'),'-o',str(d/'SFA2-walk.elf')];subprocess.run(cmd,check=True)
for cmd,name in [(['avr-objdump','-d','-z'],'SFA2-walk.lss'),(['avr-nm','-n','-S'],'SFA2-walk.sym')]: (d/name).write_text(subprocess.check_output(cmd+[str(d/'SFA2-walk.elf')],text=True))
subprocess.run(['avr-objcopy','-O','binary',str(d/'SFA2-walk.elf'),str(d/'SFA2-walk.bin')],check=True)
reference=(R/'tools/check_fat_file_assembly.py').read_text();exec(reference[reference.index('def fs_make('):reference.index('def check(name,values')],g)
old,new,optional=g['Device'](g['oracle']()),g['Device'](O),g['Device'](d)
rng=random.Random(18817);cases=0;cycles={};peaks={}
def check(name,fs,sectors,fail=-1,enabled=True,init=0,path=b'OTHER   ROM'):
 global cases
 out=[];t=cycles.setdefault(name,[0,0]);q=peaks.setdefault(name,[0,0])
 for i,c in enumerate((old,optional if name=='pf_open_root_sfn'else new)):
  c.fresh(fs,sectors,fail,enabled);c.init_status=init;c.mem[0x5900:0x590b]=path;out.append(c.api(name,()));t[i]+=c.cycles;q[i]=max(q[i],c.peak)
 if out[0]!=out[1]:raise AssertionError((name,fail,enabled,init,[{'result':x[0],'fs':x[1].hex(),'pointer':x[6].hex(),'trace':(len(x[5]),x[5][:4],x[5][-4:])}for x in out]))
 cases+=1

def boot(kind=2,csize=2,n=5000,partition=False,fatcopies=2,fatsize=20,roots=512,reserved=1,tot32=False,sz32=False,sig=True,tag=True,ptype=6,offset=2048):
 bsect=offset if partition else 0;sectors={};b=bytearray(512);b[510:512]=b'\x55\xaa'if sig else b'\x12\x34';b[54 if kind==2 else 82:56 if kind==2 else 84]=b'FA'if tag else b'XX';b[13]=csize;struct.pack_into('<H',b,14,reserved);b[16]=fatcopies;struct.pack_into('<H',b,17,roots)
 total=(reserved+fatsize*fatcopies+roots//16+(n-2)*csize)&0xffffffff
 if total<=65535 and not tot32:struct.pack_into('<H',b,19,total)
 else:struct.pack_into('<I',b,32,total)
 if fatsize<=65535 and not sz32:struct.pack_into('<H',b,22,fatsize)
 else:struct.pack_into('<I',b,36,fatsize)
 struct.pack_into('<I',b,44,7);sectors[bsect]=b
 if partition:
  m=bytearray(512);m[510:512]=b'\x55\xaa';m[450]=ptype;struct.pack_into('<I',m,454,offset);sectors[0]=m
 return sectors

fs=rng.randbytes(42)
for kind in (2,3):
 for part in (False,True):
  for size in (0,1,2,3,4,8,16,32,64,128,255):
   for n in (2,0xff7,0xff8,0xfff6,0xfff7,70000):
    sectors=boot(kind,size,n,part,roots=512 if kind==2 else 0)
    check('pf_mount',fs,sectors)
    for fail in range(7):check('pf_mount',fs,sectors,fail)
for size in (1,4,128):
 for copies in (0,1,2,255):
  for fsize in (0,1,65535,65536,0xffffff):
   check('pf_mount',fs,boot(3,size,70000,True,fatcopies=copies,fatsize=fsize,roots=0,tot32=True,sz32=True,offset=0xffffffe0))
for init in (1,2,3,128,255):check('pf_mount',fs,boot(),init=init)
for args in (dict(sig=False),dict(tag=False),dict(partition=True,ptype=0),dict(partition=True,sig=False),dict(partition=True,tag=False)):
 for fail in (-1,0,1,2,3,4,5):check('pf_mount',fs,boot(**args),fail)

# Build directory sectors from a valid FS with a fragmented dynamic root.
def directory(kind,size,index,found=True,attr=32,first=83,name=b'SFA2    UZE',root=7,n=1000):
 f=bytearray(g['fs_make'](kind=kind,size=size,n=n));struct.pack_into('<I',f,14,root if kind==3 else 500)
 chain=(7,33,4,21,19,44);sectors=g['media'](kind,chain)
 for k in range(512 if kind==2 else len(chain)*size*16):
  sect=(500+k//16)if kind==2 else 10000+(chain[k//(size*16)]-2)*size+(k//16)%size
  b=sectors.setdefault(sect,bytearray(512));at=(k%16)*32;b[at:at+32]=bytes([0xe5])*32;b[at+11]=32
 if found:
  sect=(500+index//16)if kind==2 else 10000+(chain[index//(size*16)]-2)*size+(index//16)%size
  b=sectors[sect];at=(index%16)*32;b[at:at+11]=name;b[at]=first;b[at+11]=attr;struct.pack_into('<H',b,at+20,0x0123);struct.pack_into('<H',b,at+26,77);struct.pack_into('<I',b,at+28,0x12345678)
 return f,sectors
for kind in (2,3):
 for size in (1,2,4):
  for index in (0,1,15,16,31,32,47,50,80):
   for attr in (0,1,8,15,16,32):
    f,sectors=directory(kind,size,index,attr=attr)
    check('pf_open',f,sectors)
   for fail in (-1,0,1,15,16,17,33,55):
    f,sectors=directory(kind,size,index);check('pf_open',f,sectors,fail)
   f,sectors=directory(kind,size,index,name=b'OTHER   ROM',first=79);check('pf_open_root_sfn',f,sectors)
  f,sectors=directory(kind,size,0,found=False);check('pf_open',f,sectors)
  for n in (0,1):
   f,sectors=directory(kind,size,0,n=n);check('pf_open',f,sectors)
  for enabled in (False,True):
   f,sectors=directory(kind,size,0,first=0);check('pf_open',f,sectors,enabled=enabled)
for root in (0,1,1000,0xffffffff):
 f,sectors=directory(3,1,0,root=root);sectors[0]=bytearray(512);check('pf_open',f,sectors)
report=dict(passed=True,cases=cases,fat16_fat32=True,partitioned_and_superfloppy=True,thresholds_and_bpb_sizes=True,first_partition_only=True,fragmented_root=True,fixed_name_in_flash=True,optional_root_sfn_abi=True,disk_errors_and_partial_fs_state=True,call_trace_exact=True,abi_preserved=True,aggregate_cycles=cycles,peak_local_stack=peaks,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'fat-mount-assembly-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
