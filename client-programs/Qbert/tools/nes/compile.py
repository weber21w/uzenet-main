#!/usr/bin/env python3
"""Translate reachable, supplied 2A03 gameplay instructions to native C.
Instruction semantics and the NES call stack stay explicit. Static branches and
memory operands are resolved at build time; the AVR never fetches an opcode.
"""
from pathlib import Path
import hashlib,json
ROOT=Path(__file__).resolve().parents[2]
source=(ROOT/'reference/nes/Qbert-USA.nes').read_bytes()
assert hashlib.sha256(source).hexdigest()=='4e917d7801d8009b6b0318848f2eee44e0af3008375b726e796f3d2803c3c096'
rom=source[16:32784]
def byte(a):return rom[a-0x8000]
def word(a):return byte(a)|(byte(a+1)<<8)
ops={}
def add(name,modes,codes):
 for mode,op in zip(modes.split(),codes):ops[op]=(name,mode)
for name,base in [('ora',0),('and',32),('eor',64),('adc',96),('sta',128),('lda',160),('cmp',192),('sbc',224)]:
 add(name,'izx zp imm abs izy zpx aby abx',[base+i for i in [1,5,9,13,17,21,25,29]])
ops.pop(0x89)
for name,codes in [('asl',[10,6,22,14,30]),('rol',[42,38,54,46,62]),('lsr',[74,70,86,78,94]),('ror',[106,102,118,110,126])]:add(name,'acc zp zpx abs abx',codes)
add('stx','zp zpy abs',[134,150,142]);add('ldx','imm zp zpy abs aby',[162,166,182,174,190])
add('dec','zp zpx abs abx',[198,214,206,222]);add('inc','zp zpx abs abx',[230,246,238,254])
add('sty','zp zpx abs',[132,148,140]);add('ldy','imm zp zpx abs abx',[160,164,180,172,188])
add('cpx','imm zp abs',[224,228,236]);add('cpy','imm zp abs',[192,196,204]);add('bit','zp abs',[36,44])
for op,name in zip([16,48,80,112,144,176,208,240],['bpl','bmi','bvc','bvs','bcc','bcs','bne','beq']):ops[op]=(name,'rel')
for op,name in {0:'brk',8:'php',40:'plp',72:'pha',104:'pla',24:'clc',56:'sec',88:'cli',120:'sei',184:'clv',216:'cld',248:'sed',32:'jsr',96:'rts',76:'jmp',108:'jmpi',136:'dey',200:'iny',202:'dex',232:'inx',138:'txa',152:'tya',170:'tax',168:'tay',186:'tsx',154:'txs',234:'nop'}.items():ops[op]=(name,'abs' if name in ['jmp','jmpi','jsr'] else 'imp')
length={'imp':1,'acc':1,'imm':2,'zp':2,'zpx':2,'zpy':2,'izx':2,'izy':2,'rel':2,'abs':3,'abx':3,'aby':3}
roots=[0x9c73,0xc145,0xc268,0xc4e3,0xc77a,0xb9c3,0xc1f1]
hooks={0xbc24,0xbe1c,0xcb5d,0xcb89,0xe4c6,0xcbc3,0x84a1,0x83e0,0x83e4,0xbfad,0xbfcb,0x8236,0x8265,0x832d}
code={};tables={};todo=roots.copy();returns={65535};targets=set(roots)|hooks
while todo:
 at=todo.pop()
 if at in code or at in hooks:continue
 if not 0x8000<=at<0xca85:raise ValueError(f'Unmapped code {at:04x}')
 op=byte(at)
 if op not in ops:raise ValueError(f'Unsupported opcode {op:02x} at {at:04x}')
 name,mode=ops[op];n=length[mode];operand=word(at+1) if n==3 else byte(at+1) if n==2 else None
 code[at]=(name,mode,operand,n)
 if name=='jsr':
  if operand==0x8207:
   table=at+3;entries=[];i=0
   if at==0x9c87:entries=[word(table+i*2) for i in range(6,11)]
   else:
    while i<32:
     target=word(table+2*i)
     if not 0x8000<=target<0xca85:break
     if table+2*i>=min([t for t in entries if t>table] or [65535]):break
     entries.append(target);i+=1
   if not entries:raise ValueError(f'empty table {at:04x}')
   tables[at]=entries;targets.update(entries);todo.extend(entries)
  else:
   targets.add(operand);returns.add(at+3);todo.extend([operand,at+3])
 elif name=='jmp':targets.add(operand);todo.append(operand)
 elif mode=='rel':
  target=(at+2+(operand-256 if operand>127 else operand))&65535;targets.add(target);todo.extend([at+2,target])
 elif name not in ['rts','brk','jmpi']:todo.append(at+n)
 elif name=='jmpi':raise ValueError(f'Unexpected indirect jump {at:04x}')
# Inline memory references where the complete indexed range fits mapped RAM.
regions=[(0,256,'zp'),(0x1c0,0x200,'stack'),(0x400,0x800,'ram')]
def mem(at,index=None):
 if index=='zp':return f'qbert.zp[(u8)({at})]'
 for lo,hi,name in regions:
  if lo<=at and at+(255 if index else 0)<hi:return f'qbert.{name}[{at-lo}'+(f'+{index}' if index else '')+']'
 return None
def addr(mode,o):
 if mode in ['zp','abs']:return str(o)
 if mode in ['zpx','zpy']:return f'(u8)({o}+{mode[-1]})'
 if mode in ['abx','aby']:return f'(u16)({o}+{mode[-1]})'
 if mode=='izx':return f'(qbert.zp[(u8)({o}+x)]|((u16)qbert.zp[(u8)({(o+1)&255}+x)]<<8))'
 if mode=='izy':return f'((qbert.zp[{o}]|((u16)qbert.zp[{(o+1)&255}]<<8))+y)'
 raise ValueError(mode)
def loc(mode,o):
 if mode=='acc':return 'a'
 if mode in ['zp','abs']:return mem(o)
 if mode in ['zpx','zpy']:return mem(f'{o}+{mode[-1]}','zp')
 if mode in ['abx','aby']:return mem(o,mode[-1])
 return None
def read(mode,o):
 if mode=='imm':return str(o)
 direct=loc(mode,o)
 if direct:return direct
 return f'NesRead({addr(mode,o)})'
def write(mode,o,value):
 direct=loc(mode,o)
 return f'{direct}={value};' if direct else f'NesWrite({addr(mode,o)},{value});'
# Only generate flag writes that can reach a corresponding flag read.
def flags(name):
 read=set();write=set()
 if name in ['lda','ldx','ldy','ora','and','eor','inc','dec','dey','iny','dex','inx','txa','tya','tax','tay','tsx','pla']:write.update('zn')
 if name in ['adc','sbc']:read.add('c');write.update('cznv')
 if name in ['asl','lsr','rol','ror','cmp','cpx','cpy']:write.update('czn')
 if name in ['rol','ror']:read.add('c')
 if name=='bit':write.update('znv')
 if name in ['bpl','bmi']:read.add('n')
 if name in ['bvc','bvs']:read.add('v')
 if name in ['bcc','bcs']:read.add('c')
 if name in ['bne','beq']:read.add('z')
 if name in ['clc','sec']:write.add('c')
 if name=='clv':write.add('v')
 if name=='php':read.update('cznv')
 if name=='plp':write.update('cznv')
 if name=='dispatch':write.update('czn')
 return read,write
successors={};live={at:set() for at in code|dict.fromkeys(hooks)};uses={};kills={}
for at,(name,mode,o,n) in code.items():
 uses[at],kills[at]=flags('dispatch' if name=='jsr' and o==0x8207 else name)
 if name=='jsr':successors[at]=tables[at] if o==0x8207 else [o]
 elif name=='jmp':successors[at]=[o]
 elif name=='rts':successors[at]=list(returns-{65535})
 elif mode=='rel':successors[at]=[at+2,(at+2+(o-256 if o>127 else o))&65535]
 else:successors[at]=[] if name=='brk' else [at+n]
for at in hooks:
 uses[at]=set();kills[at]=set('zn') if at==0xcbc3 else set();successors[at]=list(returns-{65535})
# Resolve each return to its actual call sites, including shared tail routines.
# Connecting every RTS to every caller needlessly kept unrelated flags alive.
callers={root:set() for root in roots}
for at,(name,mode,o,n) in code.items():
 if name=='jsr' and o!=0x8207:callers.setdefault(o,set()).add(at+3)
owners={at:set() for at in list(code)+list(hooks)}
for entry in callers:
 todo=[entry];seen=set()
 while todo:
  at=todo.pop()
  if at in seen:continue
  seen.add(at);owners[at].add(entry)
  if at in hooks or code[at][0]=='rts':continue
  name,mode,o,n=code[at]
  if name=='jsr' and o!=0x8207:todo.append(at+3)
  else:todo.extend(successors[at])
for at in owners:
 if at in hooks or code[at][0]=='rts':
  successors[at]=sorted(set().union(*(callers[entry] for entry in owners[at])))
changed=True
while changed:
 changed=False
 for at in live:
  value=uses[at]|(set().union(*(live[t] for t in successors[at]))-kills[at])
  if value!=live[at]:live[at]=value;changed=True
needed={at:set().union(*(live[t] for t in successors[at])) for at in code}
def setnz(expr,at):
 keep=needed[at]&set('zn')
 if keep==set('zn'):return f'NZ({expr})'
 if keep=={'z'}:return f'({{u8 nv=({expr});z=!nv;nv;}})'
 if keep=={'n'}:return f'({{u8 nv=({expr});n=nv>>7;nv;}})'
 return f'(u8)({expr})'
lines=['/* Generated from the supplied ROM by tools/nes/compile.py. */','goto dispatch;']
for at,(name,mode,o,n) in sorted(code.items()):
 # Static targets use native branches; unused 6502 flag writes are omitted.
 if at in targets|returns:lines.append(f'L{at:04x}:; /* {name} {mode} */')
 if at==0x9f25:lines.append('qbert.zp[0x52]=NesTarget();')
 if at==0x9f2b:lines.append('qbert.zp[0x52]=qbert.primary;')
 r=read(mode,o) if mode not in ['imp','rel'] and name not in ['jsr','jmp','jmpi'] else None
 if name in ['lda','ldx','ldy']:s=f'{name[2]}='+setnz(r,at)+';'
 elif name in ['sta','stx','sty']:s=write(mode,o,name[2])
 elif name in ['ora','and','eor']:s='a='+setnz('a'+{'ora':'|','and':'&','eor':'^'}[name]+r,at)+';'
 elif name in ['adc','sbc']:
  s=f'value={r}'+('^255' if name=='sbc' else '')+';tmp=(u16)a+value+c;'
  if 'v' in needed[at]:s+='v=!!((a^tmp)&(value^tmp)&128);'
  if 'c' in needed[at]:s+='c=tmp>255;'
  s+='a='+setnz('tmp',at)+';'
 elif name in ['cmp','cpx','cpy']:s=''
 elif name=='bit':s=f'value={r};z=!(a&value);n=value>>7;v=!!(value&64);'
 elif name in ['inc','dec']:s='value='+setnz(r+('+' if name=='inc' else '-')+'1',at)+';'+write(mode,o,'value')
 elif name in ['asl','lsr','rol','ror']:
  s=f'value={r};'
  if name in ['rol','ror']:s+='tmp=c;'
  if 'c' in needed[at]:s+='c=value'+('>>7' if name in ['asl','rol'] else '&1')+';'
  s+='value='+setnz({'asl':'value<<1','lsr':'value>>1','rol':'(value<<1)|(u8)tmp','ror':'(value>>1)|((u8)tmp<<7)'}[name],at)+';'+write(mode,o,'value')
 elif name in ['bpl','bmi','bvc','bvs','bcc','bcs','bne','beq']:
  target=(at+2+(o-256 if o>127 else o))&65535
  s=f'if('+{'bpl':'!n','bmi':'n','bvc':'!v','bvs':'v','bcc':'!c','bcs':'c','bne':'!z','beq':'z'}[name]+f')goto L{target:04x};'
 elif name=='jsr':
  if o==0x8207:
   # Preserve the dispatcher scratch registers/flags exactly, with its static
   # table resolved once at generation time. No table bytes execute as code.
   s=f'Push({(at+2)>>8});Push({(at+2)&255});c=a>>7;a=NZ(a<<1);qbert.zp[3]=y;y=NZ(a);y=NZ(y+1);a=NZ(Pull());qbert.zp[0]=a;a=NZ(Pull());qbert.zp[1]=a;at=(u16)({at+2}+y);a=NZ(NesRom(at));qbert.zp[2]=a;y=NZ(y+1);a=NZ(NesRom(at+1));y=NZ(qbert.zp[3]);qbert.zp[3]=a;'
   # actual final STA does not change the flags from LDY.
   start=6 if at==0x9c87 else 0
   s+=f'switch((u8)((at-{at+3})/2))'+'{'+''.join(f'case {i+start}:goto L{t:04x};' for i,t in enumerate(tables[at]))+'default:pc='+str(at)+';goto fault;}'
  else:s=f'Push({(at+2)>>8});Push({(at+2)&255});goto L{o:04x};'
 elif name=='jmp':s=f'goto L{o:04x};'
 elif name=='rts':s='Return();goto dispatch;'
 elif name=='brk':s=f'pc={at};goto fault;'
 elif name=='pha':s='Push(a);'
 elif name=='pla':s='a=NZ(Pull());'
 elif name=='php':s='Push(c|(z<<1)|(p&12)|48|(v<<6)|(n<<7));'
 elif name=='plp':s='value=Pull();c=value&1;z=!!(value&2);p=value&12;v=!!(value&64);n=value>>7;'
 elif name in ['clc','sec','cli','sei','clv','cld','sed']:s={'clc':'c=0;','sec':'c=1;','cli':'p&=~4;','sei':'p|=4;','clv':'v=0;','cld':'p&=~8;','sed':'p|=8;'}[name]
 elif name in ['dey','iny','dex','inx']:s=f'{name[2]}='+setnz(name[2]+('-' if name[0]=='d' else '+')+'1',at)+';'
 elif name in ['txa','tya','tax','tay','tsx','txs']:
  source='sp' if name[1]=='s' else name[1];dest='sp' if name[2]=='s' else name[2];s=f'{dest}='+ (source+';' if dest=='sp' else setnz(source,at)+';')
 elif name=='nop':s=';'
 else:raise ValueError((name,mode,o))
 if name in ['cmp','cpx','cpy']:
  s=f'value={r};'
  left={'cmp':'a','cpx':'x','cpy':'y'}[name]
  if 'c' in needed[at]:s+=f'c={left}>=value;'
  if needed[at]&set('zn'):s+=setnz(left+'-value',at)+';'
 lines.append(s)
 if name not in ['jmp','rts','brk'] and not(name=='jsr'):
  # Fall through only if the next translated instruction follows physically.
  following=at+n
  if following not in code:raise ValueError(f'missing fallthrough {following:04x}')
 elif name=='jsr':pass
# Presentation services retain the compact core's native hooks.
for at in sorted(hooks):
 lines.append(f'L{at:04x}:;')
 if at==0xbc24:lines.append('NesBuildBoard();')
 elif at==0xbe1c:lines.append('NesPaintBoard();')
 elif at==0xcbc3:lines.append('NesSoundRequest(a);a=NZ(qbert.zp[0x1c]&127);')
 lines.append('Return();goto dispatch;')
# B9C3 entry hook is inserted at its original label.
s='\n'.join(lines)
s=s.replace('Lb9c3:;', 'Lb9c3:; if(qbert.invulnerable[qbert.zp[0x52]&1]){Return();goto dispatch;}')
s+='\ndispatch: if(qbert.fault)goto done;switch(pc){case 65535:goto done;\n'
for at in sorted(targets|returns-{65535}):
 if at in code or at in hooks:s+=f'case {at}:goto L{at:04x};\n'
s+='default:goto fault;}\nfault:qbert.fault=4;nes_fault_pc=pc;\ndone:;\n'
(ROOT/'mode74/nes/Native.inc').write_text(s)
report=dict(translated_instructions=len(code),tables={hex(k):[hex(x) for x in v] for k,v in sorted(tables.items())},roots=[hex(x) for x in roots])


# Cache the complete supplied gameplay ROM range in SPI RAM. This avoids
# assuming bounds for data-dependent indexed/indirect reads. The bytes remain
# reference data: only Native.inc executes on the AVR, with no opcode fetch.
data=rom[:0x4a85].ljust((0x4a85+3)&~3,b'\0')
def array(name,data):return 'const u8 '+name+'[] PROGMEM={\n'+''.join(' '+','.join(map(str,data[i:i+24]))+',\n' for i in range(0,len(data),24))+'};\n'
(ROOT/'mode74/nes/Data.inc').write_text('/* Complete supplied gameplay reference range; host oracle only in flash. */\n'+array('nes_data',data))
(ROOT/'mode74/game/nes-tables.bin').write_bytes(data)
report.update(native_data_bytes=len(data),native_page_table_bytes=0,complete_cached_rom_range=['0x8000','0xCA84'])
(ROOT/'verification/nes-native-translation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
