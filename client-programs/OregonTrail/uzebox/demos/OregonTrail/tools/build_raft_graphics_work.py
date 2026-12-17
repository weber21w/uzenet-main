#!/usr/bin/env python3
"""Compile original DALLES numeric graphics entry points into a work counter.

Original instructions become C operations and source-cycle charges; no guest
fetch/dispatch loop, framebuffer copy, BASIC ROM, or recorded period sequence.
Only mutable source data is retained. Generation needs original disk assets;
normal build does not need a firmware or emulator snapshot.
"""
import hashlib,json,re
from pathlib import Path
from raft_ml_opcodes import OPS
ROOT=Path(__file__).resolve().parents[1]
SIZE=lambda mode:1 if mode in ('imp','acc') else 3 if mode in ('abs','abx','aby','ind') else 2
BRANCH={'BCC':'!(gp&1u)','BCS':'gp&1u','BEQ':'!gz','BNE':'gz','BMI':'gn&128u','BPL':'!(gn&128u)','BVC':'!(gp&64u)','BVS':'gp&64u'}
def main():
 program=(ROOT/'reference/extracted/side2/DALLESUTIL.OBJ').read_bytes();base=0x3000;functions={};todo=[0x37fa,0x36cc];allpc=set()
 def byte(address):return program[address-base]
 def word(address):return byte(address)|(byte(address+1)<<8)
 while todo:
  entry=todo.pop()
  if entry in functions:continue
  seen=set();pending=[entry]
  while pending:
   pc=pending.pop()
   if pc in seen:continue
   assert base<=pc<base+len(program),hex(pc)
   name,mode,cycles,extra=OPS[byte(pc)];seen.add(pc);nextpc=pc+SIZE(mode)
   if name=='JSR':todo.append(word(pc+1));pending.append(nextpc)
   elif name=='JMP':assert mode=='abs';pending.append(word(pc+1))
   elif name=='RTS':pass
   elif name in BRANCH:pending.extend([nextpc,nextpc+(byte(pc+1) if byte(pc+1)<128 else byte(pc+1)-256)])
   else:pending.append(nextpc)
  functions[entry]=seen;allpc|=seen
 mutable=set(range(0x3a85,0x3ab5))|set(range(0x3bc9,0x3bcf))
 for pc in allpc:
  name,mode,*_=OPS[byte(pc)]
  if name in ('STA','STX','STY','INC','DEC','ASL','LSR','ROL','ROR') and mode in ('abs','abx','aby'):
   address=word(pc+1)
   if base<=address<0x3c00:
    count=1 if mode=='abs' else {0x333d:3,0x3ac1:3,0x3ab5:12}[address];mutable.update(range(address,address+count))
 assert not allpc&mutable,'source writes an opcode; cannot statically compile it'
 mutable=sorted(mutable);index={address:i for i,address in enumerate(mutable)}
 initial=bytearray(program)
 for y in range(192):
  addr=(y&7)*1024+((y>>3)&7)*128+(y>>6)*40;initial[0x34fb-base+y]=addr&255;initial[0x35bb-base+y]=addr>>8
 for slot in range(3):
  address=0x3a85-base+slot*16;initial[address:address+16]=bytes(16);initial[address+14:address+16]=(0xd418+slot*200).to_bytes(2,'little')
 lines=['/* Generated native DALLES work counter. Do not edit. */',f'/* Original source SHA256:{hashlib.sha256(program).hexdigest()} */',f'static uint8_t gm[{len(mutable)}];', 'union {{uint8_t audio[OREGON_RAFT_AUDIO_BYTES];struct {{uint8_t zp[256],stack[128];}} graphics;}} oregon_raft_workspace;'.replace('{{','{').replace('}}','}'), '#define gzp (oregon_raft_workspace.graphics.zp)\n#define gst (oregon_raft_workspace.graphics.stack)', 'uint8_t *OregonRaftGraphicsClockAudioBuffer(void){return oregon_raft_workspace.audio;}','static uint8_t ga,gx,gy,gn,gz,gp,gsp,gio;','static uint32_t gc;', '#ifdef OREGON_GRAPHICS_CLOCK_TEST\nuint32_t graphics_work_hist[3072];\n#define GCHARGE(pc,n) do {uint32_t ticks=(n);gc+=ticks;graphics_work_hist[(pc)-0x3000u]+=ticks;} while(0)\n#else\n#define GCHARGE(pc,n) do {gc+=(n);} while(0)\n#endif','volatile uint8_t oregon_raft_graphics_clock_error;volatile uint16_t oregon_raft_graphics_clock_address;']
 lines.append('static const uint8_t gm_initial[] PROGMEM={'+','.join(str(initial[a-base]) for a in mutable)+'};')
 art=(ROOT/'reference/extracted/side2/ORSPRITE.IMA').read_bytes()
 # Two source sprites are identical. Keep virtual addresses, then deduplicate
 # two-byte words; every byte is checked before emitting the resident tables.
 assert art[34:204]==art[204:374]
 packed=art[:34]+art[204:];words=[packed[i:i+2].ljust(2,b'\0') for i in range(0,len(packed),2)]
 unique=list(dict.fromkeys(words));assert len(unique)<256
 indices=bytes(unique.index(w) for w in words);dictionary=b''.join(unique)
 def read_art(off):
  if off>=204:off-=170
  return dictionary[indices[off//2]*2+(off&1)]
 assert bytes(read_art(i) for i in range(len(art)))==art
 for name,data in (('g_art_words',dictionary),('g_art_index',indices)):
  lines.append('static const uint8_t '+name+'[] PROGMEM={'+','.join(str(v)for v in data)+'};')
 lines.append('static uint8_t g_art_read(uint16_t offset){if(offset>=204u)offset-=170u;uint8_t word=pgm_read_byte(g_art_index+(offset>>1));return pgm_read_byte(g_art_words+(uint16_t)word*2u+(offset&1u));}')
 def direct(address):
  if address<256:return f'gzp[0x{address:02x}]'
  if address in index:return f'gm[{index[address]}]'
  if base<=address<base+len(program):return f'0x{initial[address-base]:02x}u'
  if address==0x31e:return '0u'
  if address==0x31f:return '0xc0u'
  if address==0x32a:return '0x70u'
  if address==0x32b:return '0xd6u'
  if address==0x3c0:return 'gio'
  return None
 def store(address,value):
  if address<256:return f'gzp[0x{address:02x}]={value};'
  if address in index:return f'gm[{index[address]}]={value};'
  if address==0x3c0:return f'gio={value};'
  return None
 # Most dynamic source accesses are three compact metadata arrays.
 ranges=[(0x3a85,0x3ab5),(0x3ab5,0x3ac4),(0x333d,0x3340),(0x3bc9,0x3bcf)]
 lines+=['static uint8_t gr(uint16_t a){','if(a<256u)return gzp[a];']
 for lo,hi in ranges:lines.append(f'if(a>=0x{lo:04x}u && a<0x{hi:04x}u)return gm[{index[lo]}u+a-0x{lo:04x}u];')
 lines+=[f'if(a>=0xd000u && a<0xd000u+{len(art)}u)return g_art_read(a-0xd000u);',
 'if(a>=0xd670u && a<0xdd70u){uint16_t off=a-0xd670u;uint8_t shift=off>>8,value=off&127u;return (off&128u)?value>>(7u-shift):(uint8_t)(value<<shift)&127u;}',
 'if(a>=0x34fbu && a<0x367bu){uint16_t y=a-(a<0x35bbu?0x34fbu:0x35bbu);if(y<192u){uint16_t row=(y&7u)*1024u+((y>>3)&7u)*128u+(y>>6)*40u;return a<0x35bbu?(uint8_t)row:(uint8_t)(row>>8);}}',
 '/* Original overlapping BIT instructions skip bytes; only carry survives. */\nif(a==0x2c0au || a==0x2438u)return 0;',
 'if(a>=0x33f3u && a<0x33f9u)return (uint8_t)(7u<<(a-0x33f3u));',
 'if(a>=0x377cu && a<0x3783u){uint8_t shift=a-0x377cu;return shift?(uint8_t)((1u<<shift)-1u):0;}',
 'if((a>=0x4000u && a<0x6000u)||(a>=0xd418u && a<0xd670u)||(a>=0xc080u && a<0xc090u))return 0;',
 'switch(a){']
 for address in mutable:
  if any(lo<=address<hi for lo,hi in ranges):continue
  lines.append(f'case 0x{address:04x}:return gm[{index[address]}];')
 for address in (0x31e,0x31f,0x32a,0x32b,0x3c0):lines.append(f'case 0x{address:04x}:return {direct(address)};')
 lines+=['default:oregon_raft_graphics_clock_error=1;oregon_raft_graphics_clock_address=a;return 0;}}','static void gw(uint16_t a,uint8_t v){','if(a<256u){gzp[a]=v;return;}']
 for lo,hi in ranges:lines.append(f'if(a>=0x{lo:04x}u && a<0x{hi:04x}u){{gm[{index[lo]}u+a-0x{lo:04x}u]=v;return;}}')
 lines+=['if((a>=0x4000u && a<0x6000u)||(a>=0xd418u && a<0xd670u))return;','switch(a){']
 for address in mutable:
  if any(lo<=address<hi for lo,hi in ranges):continue
  lines.append(f'case 0x{address:04x}:gm[{index[address]}]=v;return;')
 lines+=['case 0x03c0:gio=v;return;default:oregon_raft_graphics_clock_error=2;oregon_raft_graphics_clock_address=a;}}',
 'static void gpush(uint8_t v){if(gsp<128u){oregon_raft_graphics_clock_error=3;return;}gst[gsp--&127u]=v;}',
 'static uint8_t gpop(void){if(gsp==255u){oregon_raft_graphics_clock_error=4;return 0;}return gst[++gsp&127u];}',
 'static void gadc(uint8_t value,uint8_t subtract){uint8_t old=ga,operand=subtract?(uint8_t)~value:value;uint16_t sum=(uint16_t)old+operand+(gp&1u);ga=(uint8_t)sum;gn=gz=ga;gp=(gp&0xbeu)|(sum>>8)|((~(old^operand)&(old^ga)&128u)>>1);}',
 ]
 ftype=lambda entry:'uint32_t' if entry in (0x37fa,0x3932) else 'uint16_t'
 for entry in functions:lines.append(f'static {ftype(entry)} gf_{entry:04x}(void);')
 for entry,pcs in functions.items():
  label=lambda pc:f'g_{entry:04x}_{pc:04x}'
  target=lambda pc:f'goto {label(pc)};'
  lines.append(f'static {ftype(entry)} gf_{entry:04x}(void){{{ftype(entry)} gc=0;{target(entry)}')
  for pc in sorted(pcs):
   name,mode,cycles,extra=OPS[byte(pc)];n=SIZE(mode);following=pc+n;code=[]
   if name in BRANCH:
    off=byte(pc+1);dest=following+(off if off<128 else off-256);code=[f'gc+=2u;if({BRANCH[name]}){{gc+={1+int(following>>8!=dest>>8)}u;{target(dest)}}}',target(following)]
   else:
    if name=='DEC' and mode=='abs':cycles=6 # Correct the old py65 descriptor typo.
    if name in ('ROR','ROL') and mode=='abx':cycles=6;extra=1
    code.append(f'gc+={cycles}u;')
    def literal(off):return direct(pc+off) if pc+off in index else f'0x{byte(pc+off):02x}u'
    address=None;value=None;fixed=None
    if mode=='imm':value=literal(1)
    elif mode=='acc':value='ga'
    elif mode in ('zpg','zpx','zpy'):
     address=literal(1) if mode=='zpg' else f'(uint8_t)({literal(1)}+g'+('x' if mode=='zpx' else 'y')+')';value=f'gzp[{address}]';fixed=byte(pc+1) if mode=='zpg' else None
    elif mode in ('abs','abx','aby') and name not in ('JSR','JMP'):
     fixed=word(pc+1) if pc+1 not in index and pc+2 not in index else None
     if fixed is None:code.append(f'uint16_t base=(uint16_t){literal(1)}|((uint16_t){literal(2)}<<8);')
     else:code.append(f'uint16_t base=0x{fixed:04x}u;')
     if mode!='abs':
      reg='gx' if mode=='abx' else 'gy';code.append(f'uint16_t address=(uint16_t)(base+{reg});');address='address'
      if extra:code.append(f'gc+=((base&255u)+{reg}>255u);')
      fixed=None
     else:address='base'
     value=direct(fixed) if fixed is not None else None
     if value is None:value=f'gr({address})'
    elif mode in ('inx','iny'):
     pointer=literal(1) if mode=='iny' else f'(uint8_t)({literal(1)}+gx)';code.append(f'uint8_t pointer={pointer};uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);')
     address='base'
     if mode=='iny':
      code.append('uint16_t address=(uint16_t)(base+gy);');address='address'
      if extra:code.append('gc+=((base&255u)+gy>255u);')
     value=f'gr({address})'
    def write(v):
     if mode=='acc':return f'ga={v};'
     if fixed is not None:
      result=store(fixed,v)
      if result:return result
     if mode in ('zpg','zpx','zpy'):return f'gzp[{address}]={v};'
     return f'gw({address},{v});'
    if name in ('LDA','LDX','LDY'):
     reg={'LDA':'ga','LDX':'gx','LDY':'gy'}[name];code.append(f'{reg}={value};gn=gz={reg};')
    elif name in ('STA','STX','STY'):code.append(write({'STA':'ga','STX':'gx','STY':'gy'}[name]))
    elif name in ('TAX','TAY','TXA','TYA'):
     dest,src={'TAX':('gx','ga'),'TAY':('gy','ga'),'TXA':('ga','gx'),'TYA':('ga','gy')}[name];code.append(f'{dest}={src};gn=gz={dest};')
    elif name in ('INX','DEX','INY','DEY'):
     reg='gx' if name[-1]=='X' else 'gy';code.append(reg+('++;' if name.startswith('IN') else '--;')+f'gn=gz={reg};')
    elif name in ('INC','DEC'):
     code.append(f'uint8_t v=(uint8_t)({value}'+('+' if name=='INC' else '-')+'1u);gn=gz=v;');code.append(write('v'))
    elif name in ('AND','ORA','EOR'):code.append('ga'+{'AND':'&=','ORA':'|=','EOR':'^='}[name]+value+';gn=gz=ga;')
    elif name in ('CMP','CPX','CPY'):
     reg={'CMP':'ga','CPX':'gx','CPY':'gy'}[name];code.append(f'uint8_t v={value};gn=gz=(uint8_t)({reg}-v);gp=(gp&0xfeu)|({reg}>=v);')
    elif name in ('ADC','SBC'):code.append(f'gadc({value},{int(name=="SBC")});')
    elif name=='BIT':code.append(f'uint8_t v={value};gn=v;gz=ga&v;gp=(gp&0xbfu)|(v&64u);')
    elif name in ('ASL','LSR','ROL','ROR'):
     code.append(f'uint8_t v={value};'+('uint8_t carry=gp&1u;' if name in ('ROL','ROR') else ''))
     if name in ('ASL','ROL'):code.append('gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1)'+('|carry;' if name=='ROL' else ';'))
     else:code.append('gp=(gp&0xfeu)|(v&1u);v=(v>>1)'+('|(carry?128u:0u);' if name=='ROR' else ';'))
     code.append('gn=gz=v;');code.append(write('v'))
    elif name in ('CLC','SEC','CLV'):code.append({'CLC':'gp&=0xfeu;','SEC':'gp|=1u;','CLV':'gp&=0xbfu;'}[name])
    elif name=='PHA':code.append('gpush(ga);')
    elif name=='PLA':code.append('ga=gpop();gn=gz=ga;')
    elif name=='PHP':code.append('gp=(gp&0x7fu)|(gn&128u);gp=gz?(gp&0xfdu):(gp|2u);gpush(gp|0x30u);')
    elif name=='PLP':code.append('gn=gp=gpop()&0xcfu;gz=!(gp&2u);')
    elif name=='JSR':code.append(f'gpush(0x{(pc+2)>>8:02x}u);gpush(0x{(pc+2)&255:02x}u);gc+=gf_{word(pc+1):04x}();')
    elif name=='RTS':code.append('if(gsp!=255u){(void)gpop();(void)gpop();}return gc;')
    elif name=='JMP':code.append(target(word(pc+1)))
    elif name!='NOP':raise ValueError((hex(pc),name,mode))
    if name not in ('RTS','JMP'):code.append(target(following))
   code=[line if 'gc+=gf_' in line else re.sub(r'gc\+=([^;]+);',lambda m:f'GCHARGE(0x{pc:04x}u,'+m[1]+');',line) for line in code]
   lines.append(label(pc)+':{ /* '+name+' '+mode+' */\n'+'\n'.join(code)+'\n}')
  lines.append('}')
 lines.append('void OregonRaftGraphicsClockScratchReset(void){memset(gzp,0,sizeof(gzp));memset(gst,0,sizeof(gst));gzp[0xe6]=0x40;}')
 lines.append('void OregonRaftGraphicsClockReset(void){\n#ifdef OREGON_GRAPHICS_CLOCK_TEST\nmemset(graphics_work_hist,0,sizeof(graphics_work_hist));\n#endif\nmemcpy_P(gm,gm_initial,sizeof(gm));memset(gzp,0,sizeof(gzp));gzp[0xe6]=0x40;gio=0;oregon_raft_graphics_clock_error=0;}')
 args=index[0x3bc9]
 lines.append(f'''uint32_t OregonRaftGraphicsClockPut(uint8_t slot,int16_t x,int16_t y){{
 gm[{args}]=slot;gm[{args+1}]=slot?3:1;gm[{args+2}]=(uint8_t)x;gm[{args+3}]=(uint16_t)x>>8;gm[{args+4}]=(uint8_t)y;gm[{args+5}]=(uint16_t)y>>8;
 gc=0;gsp=255;ga=0xc9;gy=0x3b;gx=gn=gz=gp=0;gc=gf_37fa();return gc;
}}''')
 from mecc_ima_preview import parse_ima
 recs=parse_ima(ROOT/'reference/extracted/side2/ORSPRITE.IMA');offsets=[o+2 for _,_,o,_ in recs]
 lines.append('static const uint16_t g_image_offset[6] PROGMEM={'+','.join(str(o) for o in offsets)+'};')
 lines.append('''uint32_t OregonRaftGraphicsClockImage(uint8_t image,int16_t x,int16_t y){
 if(image>=6u){oregon_raft_graphics_clock_error=5;return 0;}
 uint16_t offset=pgm_read_word(g_image_offset+image);uint16_t source=0xd000u+offset;int16_t column=x/7;int8_t phase=x%7;if(phase<0){phase+=7;column--;}
 gzp[0xfe]=source;gzp[0xff]=source>>8;gzp[0xec]=column;gzp[0xed]=phase;gzp[0xee]=y;
 ga=g_art_read(offset-2u);gy=g_art_read(offset-1u);gx=phase;gn=gz=gp=0;gc=0;gsp=255;gc=gf_36cc();return gc;
}''')
 lines.append('#if defined(OREGON_GRAPHICS_CLOCK_TEST) || defined(OREGON_GRAPHICS_CLOCK_STATE)\nvoid OregonRaftGraphicsClockDpb(uint8_t out[48]){memcpy(out,gm+'+str(index[0x3a85])+',48);}\nvoid OregonRaftGraphicsClockLoadDpb(const uint8_t in[48]){memcpy(gm+'+str(index[0x3a85])+',in,48);}\n#endif')
 out=ROOT/'data/generated/raft/graphics_work.inc';out.write_text('\n'.join(lines)+'\n')
 manifest=dict(source_sha256=hashlib.sha256(program).hexdigest(),opcodes_sha256=hashlib.sha256((ROOT/'tools/raft_ml_opcodes.py').read_bytes()).hexdigest(),art_bytes=len(art),art_packed_bytes=len(dictionary)+len(indices),art_lossless_verified=True,functions=len(functions),unique_instruction_pcs=len(allpc),mutable_bytes=len(mutable),opcode_writes=0,generated_sha256=hashlib.sha256(out.read_bytes()).hexdigest(),scope='Exact original DALLES numeric graphics calls; source-clock accounting only, no framebuffer pixels and no BASIC interpreter cost.')
 (ROOT/'data/generated/raft/graphics_work_manifest.json').write_text(json.dumps(manifest,indent=2)+'\n');print(json.dumps(manifest))
if __name__=='__main__':main()
