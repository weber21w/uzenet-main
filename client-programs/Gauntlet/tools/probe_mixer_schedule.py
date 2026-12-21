from pathlib import Path
import re,json
s=Path('build/renderer-baseline-disassembly.txt').read_text();ins={};symbols={}
for line in s.splitlines():
 m=re.match(r'^([0-9a-f]+) <([^>]+)>:',line)
 if m:symbols[m[2]]=int(m[1],16)
 m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s+(\w+)\s*(.*)',line)
 if m:
  pc=int(m[1],16);size=len(m[2].split());op=m[3];arg=m[4].split(';')[0].strip();target=re.search(r'; 0x([0-9a-f]+)',m[4]);ins[pc]=dict(pc=pc,size=size,op=op,arg=arg,target=int(target[1],16) if target else None)
paths=[]
def walk(pc,t,path):
 i=ins[pc];op=i['op'];n=pc+i['size'];path=path+[(pc,t)]
 if op=='ret':paths.append((path,t+4));return
 if op in ('sbrs','sbrc'):
  walk(n,t+1,path);walk(n+ins[n]['size'],t+1+ins[n]['size']//2,path);return
 if op.startswith('br'):
  walk(n,t+1,path);walk(i['target'],t+2,path);return
 if op in ('rjmp','jmp'):walk(i['target'],t+(2 if op=='rjmp' else 3),path);return
 cost=2 if op in ('lds','sts','ld','st','push','pop','sbi','cbi','adiw','sbiw') else 1
 walk(n,t+cost,path)
walk(symbols['apu_update_spi'],0,[])
forbidden={pc+i['size'] for pc,i in ins.items() if i['op'] in ('sbrs','sbrc')}
safe=set.intersection(*({t for pc,t in path if pc not in forbidden} for path,end in paths))
print('paths',len(paths),'costs',sorted({end for path,end in paths}),'safe',sorted(t for t in safe if 65<t<184))
print('sync',[(hex(pc),t) for pc,t in paths[0][0] if ins[pc]['op']=='sbi'])
Path('build/scanline-investigation/mixer-cfg.json').write_text(json.dumps(dict(instructions=ins,symbols=symbols,paths=paths,safe_cycles=sorted(safe))))
