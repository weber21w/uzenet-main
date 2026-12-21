"""Find repeated straight-line foreground assembly blocks, without editing.

Only game/combat modules are considered; video/audio/SPI/SD/UART kernels are
excluded. Never cross labels, branches, skips, stack changes, macro bodies or
preprocessor boundaries. A block immediately after a skip is ineligible.
"""
from pathlib import Path
import collections,json,re,subprocess
R=Path(__file__).resolve().parents[1]
NAMES=('game_core','game_presentation','game_commands','motion_parser','sequence_readers','sequence_support','sequence_control','sequence_advance','combat','combat_readers','combat_damage','combat_predicates','combat_shapes','combat_overlap','hit_physics','strike','melee','projectiles','recovery','throws','game_pose','game_scheduler','step_prepare','step_fighter','step_finish')
ALLOWED=set('ldi mov movw clr ser add adc sub sbc subi sbci and andi or ori eor com neg inc dec lsl lsr asr rol ror swap tst cp cpc cpi mul muls mulsu ld ldd lds st std sts lpm adiw sbiw bst bld call'.split())
SKIP=set('sbrc sbrs cpse sbic sbis'.split())

def sequences():
 for name in NAMES:
  p=R/'fifo_display'/(name+'.S');lines=p.read_text().splitlines();group=[];macro=False;comment=False;previous=''
  for no,line in enumerate(lines):
   clean=re.sub(r'/\*.*?\*/','',line).split(';')[0].strip()
   if '/*' in clean:comment=True
   if comment:
    if '*/' in clean:comment=False
    clean=''
   if clean.startswith('.macro'):macro=True
   if macro:
    if clean.startswith('.endm'):macro=False
    clean=''
   parts=clean.split(None,1);op=parts[0] if parts else ''
   valid=op in ALLOWED and len(parts)==2 or op in ('clr','ser','tst','inc','dec','neg','com','swap') and len(parts)==2
   if valid and not re.search(r'\.L|__SP_|__SREG|\.\+|\.\-|\b[0-9][fb]\b',parts[1]) and previous not in SKIP:
    token=op+' '+re.sub(r'\s+','',parts[1]);size=4 if op in ('call','lds','sts') else 2
    group.append((no,token,size))
   elif clean or macro or comment:
    if group:yield p,group
    group=[]
   # Labels/directives do not consume a hardware skip. Keep the skip live
   # until the next instruction, even across a local label or alignment.
   if op and not op.startswith(('.', '#')) and not op.endswith(':'):
    previous=op
  if group:yield p,group

def candidates():
 groups=collections.defaultdict(list)
 for p,g in sequences():
  for size in range(4,min(20,len(g))+1):
   for at in range(len(g)-size+1):
    part=g[at:at+size];groups[tuple(v[1] for v in part)].append((p,part))
 result=[]
 for key,occ in groups.items():
  occupied={};chosen=[]
  for p,g in occ:
   if g[0][0]>occupied.get(p,-1):chosen.append((p,g));occupied[p]=g[-1][0]
  length=sum(v[2] for v in chosen[0][1]);saving=(len(chosen)-1)*length-4*len(chosen)-2
  if saving>0:result.append((saving,length,key,chosen))
 return sorted(result,key=lambda row:row[0],reverse=True)

if __name__=='__main__':
 rows=candidates()
 for saving,length,key,occ in rows[:35]:print(saving,length,len(occ),' | '.join(key),[(p.name,g[0][0]+1)for p,g in occ][:6])
