"""Share exact compiler-emitted straight-line AVR sequences.

C only: assembly objects, inline asm, interrupt callbacks, IO/stack access,
skipped successors and interior labels are barriers. New CALL/JMP instructions
remain fully relocatable; the regular linker chooses short forms when legal.
This experimental pass requires linked fragment and whole-game validation.
"""
from collections import defaultdict
from pathlib import Path
import hashlib,json,re

BARRIERS={'call','rcall','icall','eicall','jmp','rjmp','ijmp','eijmp','ret','reti','cpse','sbrc','sbrs','sbic','sbis','push','pop','in','out','sbi','cbi','break','sleep','wdr','cli','sei'}
SKIPS={'cpse','sbrc','sbrs','sbic','sbis'}
EXCLUDE={'main','CaptureInput','InputStamped','InputStart','AudioBusWait','ClockField','Span','ShapeSpan','ProjectileBlit','Read'}

def canonical(op,arg):
    arg=re.sub(r'\s*,\s*',',',arg).replace('__zero_reg__','r1').replace('__tmp_reg__','r0')
    def integer(m):
        value=int(m[2],16 if m[2].lstrip('+-').lower().startswith('0x') else 10)
        return str((value>>{'lo8':0,'hi8':8,'hh8':16}[m[1]])&255)
    arg=re.sub(r'\b(lo8|hi8|hh8)\(\s*([-+]?(?:0x[0-9a-fA-F]+|\d+))\s*\)',integer,arg)
    if op in ('lsl','rol','clr','tst') and re.fullmatch(r'r\d+',arg):
        op={'lsl':'add','rol':'adc','clr':'eor','tst':'and'}[op];arg=arg+','+arg
    if op in ('ldi','andi','ori','subi','sbci','cpi'):
        bits=arg.split(',')
        if len(bits)==2 and re.fullmatch(r'[-+]?(?:0x[0-9a-fA-F]+|\d+)',bits[1]):
            value=int(bits[1],16 if bits[1].lstrip('+-').lower().startswith('0x') else 10)
            arg=bits[0]+','+str(value&255)
    return op,arg

def transform(source,allow,sram_symbols):
 lines=source.splitlines(keepends=True);body=[];tails=[];run=[];tail=[];fn=None;app=False;skip=False
 def flush():
  nonlocal run,tail
  if run:body.append(run)
  run=[];tail=[]
 def known_operands(arg):
  # Flash/code-symbol immediates change during linking. Keep them outside
  # these first outlines so fragment proofs can use identical SRAM maps.
  words=re.findall(r'[A-Za-z_.$][\w.$]*',re.sub(r'0x[0-9a-fA-F]+|\b\d+\b','',arg))
  return all(w in sram_symbols or w in {'lo8','hi8','hh8','hlo8','hhi8','__zero_reg__','__tmp_reg__','X','Y','Z'} or re.fullmatch(r'r\d+',w) for w in words)
 for number,line in enumerate(lines):
  text=line.strip()
  m=re.match(r'\.type\s+([^,]+),\s*@function',text)
  if m:flush();fn=m[1];skip=False;continue
  if text.startswith('.size '):flush();fn=None;skip=False;continue
  if re.fullmatch(r'(?:/\*\s*)?#APP(?:\s*\*/)?',text):flush();app=True;continue
  if re.fullmatch(r'(?:/\*\s*)?#NO_?APP(?:\s*\*/)?',text):flush();app=False;continue
  if not text or text.startswith((';','#')):continue
  if text.endswith(':') or text.startswith('.'):
   flush();continue
  m=re.match(r'([a-z][a-z0-9]*)\s*(.*?)(?:\s*;.*)?$',text)
  if not m:flush();continue
  op,arg=canonical(m[1],re.sub(r'\s+',' ',m[2]).strip());entry=(number,op,arg,4 if op in ('lds','sts','call','jmp') else 2,fn)
  eligible=fn and fn.split('.')[0] in allow and fn.split('.')[0] not in EXCLUDE and not app
  was_skip=skip;skip=op in SKIPS
  if not eligible or was_skip:flush();continue
  if op=='jmp' and re.fullmatch(r'[A-Za-z_][\w.]*(?:\s*\+[\d\s()+*\-]+)?',arg):
   if tail:tails.append(tail+[entry])
   flush();continue
  if not known_operands(arg):flush();continue
  if op in ('lds','sts'):
   address=arg.split(',')[1 if op=='lds' else 0]
   if re.fullmatch(r'(?:0x[0-9a-fA-F]+|\d+)',address) and int(address,0)<256:flush();continue
  if op=='ret':
   if tail:tails.append(tail+[entry])
   flush();continue
  if op=='pop':
   if run:body.append(run);run=[]
   tail.append(entry);continue
  if op in BARRIERS or op.startswith('br'):flush();continue
  # Ordinary body outlines cannot include a previously popped epilogue.
  if tail and tail[-1][1]=='pop':tail=[]
  run.append(entry);tail.append(entry)
 flush();patterns=defaultdict(list)
 for block,is_tail in [(b,False) for b in body]+[(b,True) for b in tails]:
  for start in range(len(block)):
   for count in range(2,min(20,len(block)-start)+1):
    seq=block[start:start+count];ends=seq[-1][1] in ('ret','jmp')
    if is_tail!=ends:continue
    key=(ends,tuple((op,arg,size) for _,op,arg,size,_ in seq));patterns[key].append(seq)
 candidates=[]
 for key,sequences in patterns.items():
  sequences=list({tuple(e[0] for e in seq):seq for seq in sequences}.values());size=sum(v[2] for v in key[1]);cost=(size-3)*len(sequences)-size-(0 if key[0] else 2)
  if len(sequences)>1 and cost>0:candidates.append((cost,size,key,sequences))
 used=set();groups=[]
 for _,size,key,sequences in sorted(candidates,key=lambda v:(v[0],v[1],v[2]),reverse=True):
  chosen=[];local=set()
  for seq in sequences:
   indices={v[0] for v in seq}
   if not indices&used and not indices&local:chosen.append(seq);local|=indices
  gain=(size-3)*len(chosen)-size-(0 if key[0] else 2)
  if len(chosen)<2 or gain<=0:continue
  used|=local;groups.append(dict(name='__umk3_outline_'+str(len(groups)),tail=key[0],original_bytes=size,estimated_saving=gain,long_call_saving=(size-4)*len(chosen)-size-(0 if key[0] else 2),instructions=[op+' '+arg for op,arg,_ in key[1]],sequences=chosen))
 begin=defaultdict(list);end=defaultdict(list);replacement={};deleted=set();sites=[]
 for group in groups:
  for seq in group.pop('sequences'):
   label='__umk3_outline_site_'+str(len(sites));first=seq[0][0];last=seq[-1][0]
   begin[first].append(label);end[last+1].append(label+'_end');replacement[first]='\t'+('jmp' if group['tail'] else 'call')+' '+group['name']+'\n'
   deleted.update(e[0] for e in seq[1:]);sites.append(dict(label=label,helper=group['name'],function=seq[0][4],source_line=first+1,tail=group['tail'],instruction_count=len(seq),original_bytes=group['original_bytes']))
 def labels(names):return ''.join('.global '+n+'\n'+n+':\n' for n in names)
 reference=[];outlined=[]
 for n,line in enumerate(lines):
  prefix=labels(end[n])+labels(begin[n]);reference.append(prefix+line)
  outlined.append(prefix+(replacement[n] if n in replacement else '' if n in deleted else line))
 reference.append(labels(end[len(lines)]));outlined.append(labels(end[len(lines)]))
 for g in groups:
  outlined.append('\n.section .text.'+g['name']+',"ax",@progbits\n.type '+g['name']+', @function\n'+g['name']+':\n')
  outlined.extend('\t'+instruction+'\n' for instruction in g['instructions'])
  if not g['tail']:outlined.append('\tret\n')
  outlined.append('.size '+g['name']+', .-'+g['name']+'\n')
 report=dict(experimental=True,adopted=False,input_assembly_sha256=hashlib.sha256(source.encode()).hexdigest(),groups=groups,sites=sites,selection_call_byte_estimate=3,estimated_selection_saving=sum(g['estimated_saving'] for g in groups),estimated_saving_assuming_long_calls=sum(g['long_call_saving'] for g in groups),protected_assembly_changed=False,inline_assembly_changed=False,irq_callbacks_excluded=sorted(EXCLUDE),reference_assembly_sha256=hashlib.sha256(''.join(reference).encode()).hexdigest(),output_assembly_sha256=hashlib.sha256(''.join(outlined).encode()).hexdigest())
 return ''.join(reference),''.join(outlined),report

def run(assembly,actor,layout_symbols,dest):
 asm=Path(assembly);actor=Path(actor);dest=Path(dest)
 allow=set()
 for p in actor.iterdir():
  if p.suffix in ('.c','.inc','.h'):
   text=re.sub(r'/\*.*?\*/|//[^\n]*','',p.read_text(),flags=re.S)
   allow.update(re.findall(r'\b([A-Z]\w+)\s*\([^;{}()]*\)\s*\{',text))
 # Petit FAT metadata/path functions run in the foreground. Do not add
 # diskio's byte-transfer routines or any kernel/IRQ functions here.
 fat=dest/'pff.c'
 if fat.exists():
  text=re.sub(r'/\*.*?\*/|//[^\n]*','',fat.read_text(),flags=re.S)
  allow.update(re.findall(r'\b([a-z]\w+)\s*\([^;{}()]*\)\s*\{',text))
 ram={v[-1] for line in layout_symbols.splitlines() if len(v:=line.split()) in (3,4) and int(v[0],16)>=0x800000}
 reference,outlined,report=transform(asm.read_text(),allow,ram)
 assert report['groups'] and report['sites']
 (dest/'C.reference.s').write_text(reference);(dest/'C.outlined.s').write_text(outlined);(dest/'outlining.json').write_text(json.dumps(report,indent=2)+'\n')
 return report
