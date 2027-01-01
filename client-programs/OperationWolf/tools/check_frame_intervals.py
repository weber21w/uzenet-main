"""Check individual picture intervals during physical-pad combat."""
import argparse,collections,hashlib,json
from check import Emulator,OUT
from check_campaign_avr import enter_stage,enter_ambush

def main():
 p=argparse.ArgumentParser();p.add_argument('--stage',type=int,default=3);p.add_argument('--players',type=int,default=3);p.add_argument('--mouse-ports',type=int,default=0);p.add_argument('--fields',type=int,default=600);p.add_argument('--ambush',type=int,choices=(0,1));p.add_argument('--enhanced',action='store_true');p.add_argument('--scenery',action='store_true',help='Queue authored damage during live combat as an explicit composition stress fixture');args=p.parse_args()
 config=('SerialRoute="1"\nEspEmulationModel="1"\nEspAtFirmwareProfile="2"\nBaud="9600"\nUartProfile="1"\n'if args.enhanced else '')
 for port in range(2):
  if args.mouse_ports&(1<<port):config+=f'TapSlotVdev{port}_0={port}\nVDevUsed{port}=1\nVDevType{port}=2\nVDevLow16{port}=33280\nVDevHigh16{port}=32768\n'
 suffix=(f'-mouse{args.mouse_ports}'if args.mouse_ports else '')+('-enhanced'if args.enhanced else '')+('-scenery'if args.scenery else '')
 scene=str(args.stage)if args.ambush is None else f'ambush-{args.ambush}'
 e=Emulator(OUT/'frame-intervals'/f'{scene}-{args.players}{suffix}',config);a=e.api
 try:
  if args.ambush is not None:sample=enter_ambush(e,args.ambush,args.players)
  else:
   sample=enter_stage(e,args.stage,args.players)
   a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait()
  a.command('STEP_OUT');a.wait();e.write('wolf_test_override',0)
  while e.read('wolf_ticks',2)<300:a.frames(min(32,max(1,300-e.read('wolf_ticks',2))))
  if args.mouse_ports:assert e.read('wolf_mouse_ports')==args.mouse_ports
  def next_display():
   a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["WolfVideo"]//2}');a.wait()
   return e.read('video_bank')
  previous=next_display();events=[];start=e.read('wolf_fields',2);late=e.read('wolf_late_draws',2)
  audio_start=e.read('wolf_audio_frames',2);under=e.read('wolf_audio_underruns')
  if args.enhanced:assert e.read('wolf_coproc_mode')==1
  if args.scenery:
   from scenery_regions import REGIONS
   mask=sum(1<<i for i,r in enumerate(REGIONS)if r[0]==args.stage)
   assert mask and args.ambush is None
   e.write('wolf_scenery_pending',mask.to_bytes(4,'little'))
  for at in range(0,args.fields,16):
   n=min(16,args.fields-at);step=at//16
   if args.mouse_ports or args.enhanced:
    # Explicit timing fixture, keeping both players alive while exercising
    # the real controller packet workload. Quotas/scripts stay unchanged.
    from check_campaign_avr import put
    from check_game import Game
    put(e,0x105,[0]);put(e,Game.damage.offset,[0,0])
   for player in range(2 if args.players==3 else 1):
    direction=(128 if (step//4+player)%2==0 else 64)|(16 if step%8<4 else 32)
    a.command(f'SET_INPUT {player} {1|direction|(256 if step%8==player*3 else 0)} {n}')
   for _ in range(n):
    now=next_display()
    if now!=previous:
     events.append(e.read('wolf_fields',2));previous=now
  gaps=[(y-x)&65535 for x,y in zip(events,events[1:])]
  report={'uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
   'scenery_queue_stress_fixture':args.scenery,'stage':args.stage,'players':args.players,'physical_mouse_ports':args.mouse_ports,'fields':(e.read('wolf_fields',2)-start)&65535,
   'pictures':len(events),'first_picture_after_fields':(events[0]-start)&65535,
   'interval_histogram_fields':dict(collections.Counter(gaps)),'scope':'Bank changes latched at actual scanout entry, rather than foreground presentation counters',
   'late_pictures':(e.read('wolf_late_draws',2)-late)&65535,
   'raster_misses':e.read('video_misses'),'lost_input_fields':e.read('wolf_lost_inputs'),
   'status':'passed' if set(gaps)=={2} and len(events)>=args.fields//2-1 else 'failed'}
  if args.scenery:
   assert not e.read('wolf_scenery_pending',4),'Stress queue did not finish'
   report['scenery_queue_drained']=True
  if args.enhanced:
   assert e.read('wolf_coproc_mode')==1 and not e.read('uart_rx_faults')
   assert e.read('wolf_audio_underruns')==under
   assert (e.read('wolf_audio_frames',2)-audio_start)&65535==report['fields']
   report.update(enhanced_audio=True,audio_underruns=0,audio_frames=report['fields'],resource_refill_fixture=True)
  if args.ambush is not None:report['ambush_variant']=args.ambush
  (e.folder/'intervals.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
  assert report['status']=='passed' and not report['late_pictures'] and not report['raster_misses'] and not report['lost_input_fields'],report
 finally:e.close()
if __name__=='__main__':main()
