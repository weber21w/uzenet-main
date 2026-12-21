"""Execute all resident pose decodes from linked AVR against raw asset oracles."""
import argparse,hashlib,json,random,re
from pathlib import Path
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--rom-dir',type=Path,default=R/'default');p.add_argument('--output',type=Path,default=R/'build/pose-resident-check.json');a=p.parse_args()
avr.artifact=lambda profile,suffix:a.rom_dir/('Barbarian'+suffix)
sym=avr.symbols('three');layout=json.loads((R/'data/platform-layout.json').read_text());regions={v['name']:v for v in layout['regions']}
meta=json.loads((R/'data/pose-resident.json').read_text());source=(R/'data/BARB-SPC.DAT').read_bytes();raw=(R/'data/BARB-SPR.DAT').read_bytes();spi=bytearray(131072)
n=regions['sprites0']['bytes'];poses=meta['pose_bytes'];runtime=meta['runtime_bytes']
for name,data in [('sprites0',source[:n]),('sprites1',source[n:poses]),('runtime',source[poses:poses+runtime])]:
    v=regions[name];assert len(data)==v['bytes'];spi[v['address']:v['address']+len(data)]=data
# A final prefetch may extend into the former padding, now live audio.
# Every pose must decode exactly regardless of those unrelated queue bytes.
if 'music_ahead' in regions:
 v=regions['music_ahead'];spi[v['address']:v['address']+v['bytes']]=bytes((i*37+91)&255 for i in range(v['bytes']))
class Cpu(avr.AVR):
    def before_step(self):
        assert self.code[self.pc][1] not in ('cli','sei'),'interrupt state changed'
        if self.pc==sym['BarbarianSpiReadBytes']:
            address=self.word(22)|(self.word(24)<<16);dest=self.word(20);count=self.r[18]
            assert 0<=address<=131072-count
            self.mem[dest:dest+count]=spi[address:address+count];self.reads.append((address,count))
            # A hostile ABI-valid read/audio-refill callee, including flags.
            for i in (0,18,19,20,21,22,23,24,25,26,27,30,31):self.r[i]=rng.randrange(256)
            self.c=rng.randrange(2);self.z=rng.randrange(2);self.t=rng.randrange(2)
            self.cycles+=4;self.pc=self.calls.pop()
        return False
rng=random.Random(0x504f5345);cpu=Cpu('three');cpu.flash[:61440]=(a.rom_dir/'BARBARIN.UZE').read_bytes()[512:61952]
# The small goblin/head cache is restricted to poses <= its physical capacity.
capacity=abs(sym['barbAsmPoseLarge']-sym['barbAsmPoseSmall'])
# Obtain exact cache extents from linked symbols, avoiding assumptions about order.
sizes={v[3]:int(v[1],16) for line in __import__('subprocess').check_output(['avr-nm','-S',str(a.rom_dir/'Barbarian.elf')],text=True).splitlines() if len(v:=line.split())==4}
rows=[];offset=0
for entry in meta['entries']:
    f=entry['pose'];count=entry['decoded'];expected=raw[offset:offset+count];offset+=count
    for actor in range(4):
        for swap in range(2):
            name=('workBuf' if actor==0 else 'barbAsmPoseB' if actor==1 else 'barbAsmPoseSmall' if bool(swap)^(actor==3) else 'barbAsmPoseLarge')
            if count>sizes[name]:continue
            dest=sym[name];cpu.mem[:]=bytes([0xa5])*65536;cpu.mem[sym['barbAsmCachedPose']:sym['barbAsmCachedPose']+4]=bytes([255])*4;cpu.mem[sym['barbAsmSmallSwap']]=swap
            cpu.r[:]=[rng.randrange(256) for _ in range(32)];cpu.r[1]=0;cpu.r[24]=actor;cpu.r[22]=f;cpu.calls=[];cpu.stack=[];cpu.cycles=0;cpu.reads=[];saved=cpu.r[:];before=bytes(cpu.mem)
            cpu.run(sym['BarbCachePose'],-1)
            assert cpu.mem[dest:dest+count]==expected,(f,actor,swap,'decode')
            assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0,(f,'ABI')
            assert not cpu.stack and not cpu.calls
            allowed=set(range(dest,dest+count))|set(range(sym['barbAsmLineBuf'],sym['barbAsmLineBuf']+32))|{sym['barbAsmCachedPose']+actor}
            assert all(x==y or i in allowed for i,(x,y) in enumerate(zip(before,cpu.mem))),(f,'overflow')
            rows.append(dict(pose=f,actor=actor,swap=swap,compressed=entry['compressed'],cycles_excluding_bus=cpu.cycles,reads=len(cpu.reads),bytes_read=sum(n for _,n in cpu.reads)))
            cpu.reads=[];cpu.cycles=0;cpu.r[24]=actor;cpu.r[22]=f;cpu.run(sym['BarbCachePose'],-1);assert not cpu.reads and not cpu.stack and not cpu.calls
report=dict(passed=True,cases=len(rows),poses=len(meta['entries']),rom_sha256=hashlib.sha256((a.rom_dir/'BARBARIN.UZE').read_bytes()).hexdigest(),maximum=max(rows,key=lambda v:v['cycles_excluding_bus']),rows=rows)
a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');print({k:v for k,v in report.items() if k!='rows'})
