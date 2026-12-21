"""Isolated compiler-policy measurements; no ROM publication."""
import concurrent.futures,json,os,subprocess,runpy
from pathlib import Path
R=Path(__file__).resolve().parents[1]
s=(R/'tools/build_rollback.py').read_text()
g={'__file__':str(R/'tools/build_rollback.py')}
exec(s[:s.index("compilation=source[")],g)
O=g['OUT'];D=O/'policies';D.mkdir(exist_ok=True)
variants={'no-ter':['-fno-tree-ter'],'no-pre':['-fno-tree-pre'],
          'no-sra':['-fno-tree-sra'],'no-prob':['-fno-guess-branch-probability'],
          'no-cross':['-fno-crossjumping'],'no-fre':['-fno-tree-fre']}
if os.environ.get('SFA2_FLASH_ROUND')=='2':
    variants={'no-vrp':['-fno-tree-vrp'],'no-iv':['-fno-ivopts'],
              'no-expensive':['-fno-expensive-optimizations'],
              'no-cp':['-fno-ipa-cp'],'no-loop':['-fno-tree-loop-optimize'],
              'no-reorder':['-fno-reorder-blocks']}
if os.environ.get('SFA2_FLASH_ROUND')=='3':
    variants={'forw':['-ftree-forwprop'],'small':['-fno-inline-small-functions'],
              'no-loop':['-fno-tree-loop-optimize'],'no-pre':['-fno-tree-pre'],
              'no-once':['-fno-inline-functions-called-once'],'no-switch':['-fno-tree-switch-conversion']}
if os.environ.get('SFA2_FLASH_ROUND')=='4':
    variants={'no-dominator':['-fno-tree-dominator-opts'],'no-copy':['-fno-tree-copy-prop'],
              'no-split':['-fno-split-wide-types'],'no-coalesce':['-fno-tree-coalesce-vars'],
              'small-limit':['-finline-limit=0'],'no-move':['-fno-move-loop-invariants']}
if os.environ.get('SFA2_FLASH_ROUND')=='5':
    variants={'accumulate':['-maccumulate-args'],'order1':['-morder1'],'order2':['-morder2']}
if os.environ.get('SFA2_FLASH_ROUND')=='6':
    variants={'all-no-forw':['-fno-tree-forwprop'],'no-scev':['-fno-tree-scev-cprop'],
              'no-ipa-ra':['-fno-ipa-ra'],'no-reassoc':['-fno-tree-reassoc'],
              'no-sink':['-fno-tree-sink'],'no-partial':['-fno-partial-inlining']}
    variants={name:['-fno-move-loop-invariants']+flags for name,flags in variants.items()}
if os.environ.get('SFA2_FLASH_ROUND')=='7':
    variants={'inline'+str(n):['-fno-move-loop-invariants','-finline-limit='+str(n)] for n in (4,8,16,32)}
if os.environ.get('SFA2_FLASH_ROUND')=='8':
    variants={'no-jumps':['-fno-jump-tables'],'no-cselim':['-fno-tree-cselim'],
              'no-if':['-fno-if-conversion'],'no-early':['-fno-early-inlining'],
              'lto-one':['-flto-partition=one'],'whole':['-fwhole-program']}
    variants={name:['-fno-move-loop-invariants']+flags for name,flags in variants.items()}
functions=os.environ.get('SFA2_FLASH_FUNCTIONS','').split(',')
if functions!=['']:variants={name:[] for name in functions}
def run(item):
    name,extra=item;directory=D/name;directory.mkdir(exist_ok=True);objects=[]
    for src in g['sources']:
        obj=O/(src.stem+'.o')
        if src.suffix.lower()!='.s':
            obj=directory/(src.stem+'.o')
            if functions!=[''] and src.name!='game.c':
                objects.append(O/(src.stem+'.o'));continue
            if functions!=['']:
                import re
                text=src.read_text()
                text,count=re.subn(r'(static )(uint8_t|SuperFrame|OriginalNormalEntry|void)( '+name+r'\()',r'\1__attribute__((noinline)) \2\3',text)
                assert count==1,(name,count)
                src=directory/'game.c';src.write_text(text)
            g['tool']('avr-gcc',*g['flags'],'-std=gnu99',
                      '-I'+str(R/'fifo_display'),*(['-fno-tree-forwprop'] if src.name=='game.c' else []),*extra,'-c',src,'-o',obj)
        objects.append(obj)
    elf=directory/'trial.elf'
    g['tool']('avr-gcc','-mmcu=atmega644','-Os','-flto','-finline-limit=2','-fno-ipa-sra',
              '-mcall-prologues','-fno-tree-loop-optimize','-fno-move-loop-invariants','-Wl,--gc-sections,--relax',*extra,*objects,'-o',elf)
    text,data,bss=map(int,g['tool']('avr-size',elf).splitlines()[-1].split()[:3])
    result=dict(name=name,flags=extra,flash=text+data,sram=data+bss)
    print(json.dumps(result),flush=True);return result
with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
    results=list(pool.map(run,variants.items()))
(D/'results.json').write_text(json.dumps(results,indent=2)+'\n')
