"""Instruction-cycle accounting from CUzeBox; no firmware instrumentation."""
import collections,json,re,subprocess,hashlib
from pathlib import Path
def bucket(name):
 if name in ('WaitVsync','GetVsyncFlag','ClearVsyncFlag'):return 'field wait'
 if name.startswith(('walk_','VideoMode')):return 'video scanout'
 if name.startswith(('spiram','SpiRam','WalkSpi')):return 'SPI transfers'
 if name.startswith(('adpcm','update_sound')):return 'audio ISR'
 if name.startswith(('sync','hsync','__vector')):return 'sync/kernel ISR'
 if name in ('Row','Rows','RowCore','Span','SpanCore','SpanReadPrepared','Poses','Present','ScanRows','GameSnapshot','main','RowCamera','HudRow','TimeForRow','DamageRows','BannerX','TakingHit','ActorPriority'):return 'compositor / scheduler'
 if name in ('AudioBusWait','GraphicsBusWait'):return 'SPI boundary checks / wait'
 if name in ('GraphicsRead','GraphicsWrite','GraphicsBlit'):return 'foreground audio/bus'
 if name.startswith(('Audio','MbAdpcm','ReadSegment','MusicSegment','prearm','NextSegment')):return 'foreground audio/bus'
 if name.startswith(('__','mem','div','mul','str')):return 'shared helpers'
 return 'gameplay / other'
def collect(api,out,elapsed,frames,tag):
 api.command('PROFILE OFF');samples=[]
 for start in range(0,32768,48):
  part=api.command(f'READ_PROFILE {start} {min(48,32768-start)}')['samples']
  assert len(part)==min(48,32768-start)
  samples.extend(x for x in part if x['hits'])
 total=sum(x['cycles'] for x in samples)
 assert abs(total-elapsed)<20,(total,elapsed)
 exe=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin/avr-addr2line.exe')
 result=subprocess.run([str(exe),'-f','-e',str(out/'SFA2-walk.elf')],input=''.join(f"{x['pc']*2:x}\n" for x in samples),text=True,capture_output=True,check=True).stdout.splitlines()
 symbols=sorted((int(m[1],16),m[2]) for line in (out/'SFA2-walk.sym').read_text().splitlines() if (m:=re.match(r'^([0-9a-f]+)(?: [0-9a-f]+)? [tT] (\S+)$',line)))
 import bisect
 starts=[a for a,n in symbols];func=collections.Counter();lines=collections.Counter();buckets=collections.Counter()
 for i,s in enumerate(samples):
  name,location=result[i*2:i*2+2];pc=s['pc']*2
  if name=='??':name=symbols[bisect.bisect_right(starts,pc)-1][1]
  func[name]+=s['cycles'];lines[location]+=s['cycles']
  buckets[bucket(name)]+=s['cycles']
 def table(c):return [dict(name=n,cycles=v,percent=round(v*100/total,3),ms_per_presentation=round(v/28636.36/frames,4)) for n,v in c.most_common()]
 report=dict(total_cycles=total,presentations=frames,rom_sha256=hashlib.sha256((out/'SFA2.uze').read_bytes()).hexdigest(),buckets=table(buckets),functions=table(func),source_lines=table(lines),samples=samples)
 (out/f'combat-profile-{tag}.json').write_text(json.dumps(report,indent=2))
 print(json.dumps(dict(tag=tag,buckets=report['buckets'],top_functions=report['functions'][:18]),indent=2),flush=True)
 return {k:v for k,v in report.items() if k not in ('samples','source_lines')}
