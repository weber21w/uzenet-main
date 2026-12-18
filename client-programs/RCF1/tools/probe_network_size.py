import subprocess,re,json,os
from pathlib import Path
root=Path(__file__).resolve().parents[1]
env={**os.environ,'PATH':'/home/datastream/toolchains/avr-gcc-7.3/bin:/usr/bin:/bin'}
base='-fno-tree-forwprop -fno-inline-functions-called-once'
variants=['','-fno-tree-forwprop','-maccumulate-args','-fno-tree-loop-optimize']
report=[]
for i,flags in enumerate(variants):
 p=subprocess.run(['make','-B','RCP_SIZE_FLAGS='+flags],cwd=root/'default',env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
 (root/f'build/size-small-{i}.log').write_text(p.stdout)
 text=(root/'default/RcProAm.map').read_text();size=sum(int(re.search('^'+s+r'\s+0x[0-9a-f]+\s+0x([0-9a-f]+)',text,re.M)[1],16) for s in [r'\.text',r'\.data'])
 report.append(dict(flags=flags,bytes=size,ok=p.returncode==0))
 (root/'build/size-small.json').write_text(json.dumps(report,indent=2));print(i,size,flags,flush=True)
