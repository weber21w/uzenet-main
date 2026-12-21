"""Execute the linked AVR blitter against independently decoded source pixels."""
from pathlib import Path
import argparse,hashlib,json,random
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1];O=R/'default'
parser=argparse.ArgumentParser();parser.add_argument('--baseline-dir',type=Path);parser.add_argument('--entry',choices=('raw','ready'),default='raw');args=parser.parse_args()
avr.artifact=lambda profile,suffix:O/('Barbarian'+suffix)
sym={p[-1]:int(p[0],16)&65535 for line in (O/'Barbarian.sym').read_text().splitlines() if len(p:=line.split())==3}
class Blend(avr.AVR):
 def io_read(self,p):raise AssertionError('Blitter touched IO')
 def io_write(self,p,v):raise AssertionError('Blitter touched IO')
cpu=Blend('three');rng=random.Random(0x2b44);pairs=maximum=0
baseline=None;phase_cycles={str(p):dict(cases=0,before=0,after=0) for p in range(4)}
if args.baseline_dir:
 old=args.baseline_dir.resolve();avr.artifact=lambda profile,suffix:old/('Barbarian'+suffix)
 baseline=Blend('three');avr.artifact=lambda profile,suffix:O/('Barbarian'+suffix)
 oldsym={p[-1]:int(p[0],16)&65535 for line in (old/'Barbarian.sym').read_text().splitlines() if len(p:=line.split())==3}
for case in range(2000):
 cpu.mem[:]=bytes(len(cpu.mem));cpu.r[:]=[rng.randrange(256) for _ in range(32)];cpu.r[1]=0
 cpu.stack=[];cpu.calls=[];cpu.cycles=0
 n=1+case%24;reverse=case&1;first=rng.randrange(256-2*n)
 if reverse:first+=2*(n-1)
 source=bytes(rng.randrange(256) for _ in range(64))
 palette=[0]+[rng.randrange(16) for _ in range(3)]
 dest=0x2f0+rng.randrange(16);src=0x4f0+rng.randrange(16)
 table=(sym['barbAsmComposePairs']&65280)+(rng.randrange(16)%8)*32
 original=bytes(rng.randrange(256) for _ in range(n));expected=bytearray(original)
 cpu.mem[dest:dest+n]=original;cpu.mem[src:src+64]=source
 for code in range(16):
  a,b=code>>2,code&3
  if reverse:a,b=b,a
  blend=(((0 if a else 240)|(0 if b else 15))<<8)|(palette[a]<<4)|palette[b]
  cpu.mem[table+code*2:table+code*2+2]=blend.to_bytes(2,'little')
 cursor=first
 for i in range(n):
  for pixel in range(2):
   at=cursor+(1-pixel if reverse else pixel)
   code=(source[at//4]>>(6-2*(at%4)))&3
   if code:
    if pixel:expected[i]=(expected[i]&240)|palette[code]
    else:expected[i]=(expected[i]&15)|(palette[code]<<4)
  cursor+=-2 if reverse else 2
 for reg,value in ((24,dest),(22,src),(20,table),(18,first|((n|(128 if reverse else 0))<<8))):
  cpu.r[reg]=value&255;cpu.r[reg+1]=value>>8
 # The specialized private entry takes only the low table byte.
 cpu.r[21]=rng.randrange(256)
 saved=cpu.r[:]
 if args.entry=='ready':cpu.t=reverse;cpu.r[19]&=127
 cpu.run(sym['BarbBlendPairsReady' if args.entry=='ready' else 'BarbBlendPairsRaw'],-1)
 assert cpu.mem[dest:dest+n]==expected,(case,first,n,reverse)
 assert cpu.r[2:18]==saved[2:18] and cpu.r[1]==0
 assert cpu.word(28)==src+((first+(-2 if reverse else 2)*(n-1))//4),'Private source cursor'
 assert not cpu.stack and not cpu.calls
 pairs+=n;maximum=max(maximum,cpu.cycles)
 if baseline:
  baseline.mem[:]=cpu.mem;baseline.mem[dest:dest+n]=original;baseline.r[:]=saved
  baseline.r[21]=table>>8
  baseline.stack=[];baseline.calls=[];baseline.cycles=0
  baseline.run(oldsym.get('BarbBlendPairsRaw') or oldsym['BarbBlendPairs'],-1)
  assert baseline.mem[dest:dest+n]==expected
  if args.entry=='ready':assert cpu.cycles<=baseline.cycles,('Ready slowdown',case,n,cpu.cycles,baseline.cycles)
  group=phase_cycles[str(first&3)];group['cases']+=1;group['before']+=baseline.cycles;group['after']+=cpu.cycles
report=dict(passed=True,entry=args.entry,cases=2000,pixel_pairs=pairs,max_batch_cycles=maximum,spi_accesses=0,
            palette_alignment=32,fixed_palette_page=sym['barbAsmComposePairs']>>8,
            ignored_table_high_argument=True,private_y_cursor=True,saved_register_bytes=0,
            rom_sha256=hashlib.sha256((O/'BARBARIN.UZE').read_bytes()).hexdigest())
if baseline:
 report.update(baseline_sha256=hashlib.sha256(avr.rom_path(old).read_bytes()).hexdigest(),phase_cycles=phase_cycles)
(R/('build/blit-pairs-ready-check.json' if args.entry=='ready' else 'build/blit-pairs-check.json')).write_text(json.dumps(report,indent=2)+'\n');print(report)
