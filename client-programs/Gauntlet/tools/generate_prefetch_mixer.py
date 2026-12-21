from pathlib import Path
import json,re
m=json.loads(Path('build/scanline-investigation/mixer-cfg.json').read_text());ins={int(k):v for k,v in m['instructions'].items()};paths=m['paths'];times={}
for path,end in paths:
 for pc,t in path:times.setdefault(pc,set()).add(t)
assert all(len(t)==1 for t in times.values())
events={67:['out S240_SPI,r2']}
for t,r in zip((84,101,118,137,154,172),('r1','r15','r10','r21','r22','r23')):events[t]=[f'in {r},S240_SPI','out S240_SPI,r2']
for t in events:assert t in m['safe_cycles']
ram={int(a,16)&65535:n for line in Path('build/before-wrap-renderer/Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3 for a,k,n in [v] if int(a,16)>=0x800100}
# Resolve interior bytes too: a linked address is not a stable ABI.
ram[next(a for a,n in ram.items() if n=='ApuNoiseLfsr')+1]='ApuNoiseLfsr+1'
lines=['/* Generated active-line SPI lookahead mixer. See tools/generate_prefetch_mixer.py. */','#define S240_SPI _SFR_IO_ADDR(SPDR)','.section .text.s240_hsync_prefetch,"ax",@progbits','.global s240_hsync_prefetch','s240_hsync_prefetch:','cbi _SFR_IO_ADDR(PORTA),4','out S240_SPI,r11','cbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN','ldi ZL,2','rjmp .','call .Lpf_'+format(m['symbols']['apu_update_spi'],'x'),'lds ZL,sync_pulse','dec ZL','sts sync_pulse,ZL','ret']
lines.insert(1,'#include "speech_buffer.h"')
for pc in sorted(times):
 i=ins[pc];t=next(iter(times[pc]));lines+=['.Lpf_'+format(pc,'x')+':']
 if t==120:lines+=['sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN /* Edge remains at cycle 127. */']
 if t in events:lines+=events[t]
 if t==127:assert i['op']=='sbi';continue
 op,arg=i['op'],i['arg']
 # The captured control-flow graph predates the shared FIFO capacity constant.
 if op=='cpi' and arg=='r30, 0x24':arg='r30,SPEECH_BUFFER_BYTES'
 if op=='rjmp' or op.startswith('br'):arg='.Lpf_'+format(i['target'],'x')
 if op in ('lds','sts'):
  for a in re.findall(r'0x[0-9A-Fa-f]+',arg):
   address=int(a,16)
   if address in ram:arg=arg.replace(a,ram[address])
   else:assert address<0x100,('unrelocated SRAM address',hex(pc),arg)
 # Convert compiled negated pointer immediates back to relocatable symbols.
 if op=='subi' and arg.startswith('r30,'):
  ni=ins.get(pc+i['size'])
  if ni and ni['op']=='sbci' and ni['arg'].startswith('r31,'):
   lo=int(arg.split(',')[1],0);hi=int(ni['arg'].split(',')[1],0);address=(-((hi<<8)|lo))&65535
   if address in ram:
    arg='r30,lo8(-('+ram[address]+'))';ni['reloc']='r31,hi8(-('+ram[address]+'))'
 arg=i.get('reloc',arg)
 lines.append(op+' '+arg)
# The captured graph predates Uzenet. Replace only the four-cycle RX index
# update; keep labels so the captured branch layout remains reproducible.
source='\n'.join(lines)+'\n'
source=re.sub(r'lds r30, link_rx_head\n(\.Lpf_[0-9a-f]+:\n)inc r30\n(\.Lpf_[0-9a-f]+:\n)nop \n',
              r'GAUNTLET_UART_ADVANCE r30\n\1\2',source)
assert source.count('GAUNTLET_UART_ADVANCE r30')==1
Path('audio/2a03_prefetch.generated.s').write_text(source)
report={'paths':len(paths),'original_cycles':187,'prefetch_cycles':200,'hsync_edge_cycle':127,'data_registers':['r1','r15','r10','r21','r22','r23'],'events':[]}
for path,end in paths:
 added=0;sync=[];spi=[]
 for pc,t in path:
  if t==120:sync.append(t+added);added+=2
  if t in events:
   spi.append([t+added,events[t]]);added+=len(events[t])
  if t==127:added-=2
 assert end+added==200 and sync==[127]
 if not report['events']:report['events']=spi
Path('build/scanline-investigation/prefetch-schedule.json').write_text(json.dumps(report,indent=2)+'\n')
print('Generated prefetch mixer:',report)
