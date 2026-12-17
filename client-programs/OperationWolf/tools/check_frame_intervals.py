"""Check individual picture intervals during physical-pad combat."""
import argparse,collections,hashlib,json
from check import Emulator,OUT
from check_campaign_avr import enter_stage

def main():
 p=argparse.ArgumentParser();p.add_argument('--stage',type=int,default=3);p.add_argument('--players',type=int,default=3);p.add_argument('--fields',type=int,default=600);args=p.parse_args()
 e=Emulator(OUT/'frame-intervals'/f'{args.stage}-{args.players}');a=e.api
 try:
  sample=enter_stage(e,args.stage,args.players)
  a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait();a.command('STEP_OUT');a.wait();e.write('wolf_test_override',0)
  while e.read('wolf_ticks',2)<300:a.frames(min(32,max(1,300-e.read('wolf_ticks',2))))
  def next_display():
   a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["WolfVideo"]//2}');a.wait()
   return e.read('video_bank')
  previous=next_display();events=[];start=e.read('wolf_fields',2);late=e.read('wolf_late_draws',2)
  for at in range(0,args.fields,16):
   n=min(16,args.fields-at);step=at//16
   for player in range(2 if args.players==3 else 1):
    direction=(128 if (step//4+player)%2==0 else 64)|(16 if step%8<4 else 32)
    a.command(f'SET_INPUT {player} {1|direction|(256 if step%8==player*3 else 0)} {n}')
   for _ in range(n):
    now=next_display()
    if now!=previous:
     events.append(e.read('wolf_fields',2));previous=now
  gaps=[(y-x)&65535 for x,y in zip(events,events[1:])]
  report={'uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
   'stage':args.stage,'players':args.players,'fields':(e.read('wolf_fields',2)-start)&65535,
   'pictures':len(events),'first_picture_after_fields':(events[0]-start)&65535,
   'interval_histogram_fields':dict(collections.Counter(gaps)),'scope':'Bank changes latched at actual scanout entry, rather than foreground presentation counters',
   'late_pictures':(e.read('wolf_late_draws',2)-late)&65535,
   'raster_misses':e.read('video_misses'),'lost_input_fields':e.read('wolf_lost_inputs'),
   'status':'passed' if set(gaps)=={2} else 'failed'}
  (e.folder/'intervals.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
  assert report['status']=='passed' and not report['late_pictures'] and not report['raster_misses'] and not report['lost_input_fields'],report
 finally:e.close()
if __name__=='__main__':main()
