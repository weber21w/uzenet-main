#!/usr/bin/env python3
"""Compare minimap-only AVR elapsed VSync ticks in isolated benchmark ROMs.

Uses a local headless CUzebox with a fresh config. Neither benchmark cartridge
is distributed. No measured state is injected into an online game.
"""
from pathlib import Path
import argparse,json,socket,subprocess,time,sys,shutil
from stage_release import ROOT,source_files

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--before-source',type=Path,required=True);p.add_argument('--emulator',type=Path,required=True);p.add_argument('--kernel',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--scene',choices=['minimap','full-frame','stress'],default='minimap');p.add_argument('--draws',type=int,default=4000);a=p.parse_args();assert 1<=a.draws<=10000;a.output=a.output.resolve();a.output.mkdir(parents=True,exist_ok=True)
 results={}
 for label,source in [('before',a.before_source.read_text()),('after',(ROOT/'UfoRace.c').read_text())]:
  work=a.output/label;work.mkdir(exist_ok=True)
  for item in source_files():
   target=work/item.relative_to(ROOT);target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(item,target)
  if 'g_render_frames,' not in source:
   source=source.replace('#include "UfoRaceMode23/videoMode.h"','#include "UfoRaceMode23/videoMode.h"\nstatic u16 g_render_frames,g_render_misses;\nstatic u8 g_render_max_ticks;')
  start=source.rindex('int main(void)')
  source=source[:start]+'''volatile u16 uf_bench_ticks;
volatile u8 uf_bench_done;
volatile u16 uf_bench_frames,uf_bench_misses;
volatile u8 uf_bench_max_ticks,uf_bench_worst_track,uf_bench_worst_slot;
volatile u16 uf_bench_worst_offset;
int main(void){
    UZENET_ROM_IDENTITY_KEEP(uforace_official_identity);
    SetPalette(255,0);ClearVram();ClearDisplayBuffer();Display();
    g_local_player_id=0;UfSeriesBegin(1,1);UfSeriesPrepare();
    WaitVsync(1);u16 start=GetVsyncCounter();
    for(u16 i=0;i<4000;i++)UfDrawMiniMap();
    uf_bench_ticks=GetVsyncCounter()-start;uf_bench_done=1;
    for(;;)WaitVsync(1);
}
'''
  source=source.replace('i<4000',f'i<{a.draws}')
  if a.scene=='full-frame':source=source.replace('i++)UfDrawMiniMap();','i++){WaitVsync(1);UfDrawPlay();Display();}')
  if a.scene=='stress':
   source=source.replace('for(u16 i=0;i<'+str(a.draws)+';i++)UfDrawMiniMap();', '''
    static const u8 tracks[6]={0,1,2,4,5,6};
    for(u8 track=0;track<6;track++)for(u8 slot=0;slot<4;slot++){
      g_local_player_id=slot;UfSeriesPrepare();g_series.track=tracks[track];
      g_series.phase=UF_PHASE_RACE;g_state=UFORACE_STATE_PLAY;
      for(u16 offset=0;offset<256;offset++){
        WaitVsync(1);u16 stamp=GetVsyncCounter();
        s16 cx=(slot==2?369:slot==1?192:0)+(offset&15);
        s16 cy=(slot==2?177:slot==1?80:0)+(offset>>4);
        for(u8 car=0;car<4;car++){
          g_players[car].x=(s32)(cx+35+car*12)*256;
          g_players[car].y=(s32)(cy+20+(car&1)*12)*256;
          g_players[car].angle_fp=offset*257;
          UfUpdatePlayerPhysics(g_players+car,UfSeriesAi(car));
        }
        g_player.cam_x=(s32)cx*256;g_player.cam_y=(s32)cy*256;
        UfDrawPlay();Display();
        u16 elapsed=GetVsyncCounter()-stamp;uf_bench_frames++;
        if(GetVsyncFlag())uf_bench_misses++;
        if(elapsed>uf_bench_max_ticks){uf_bench_max_ticks=elapsed;uf_bench_worst_track=tracks[track];uf_bench_worst_slot=slot;uf_bench_worst_offset=offset;}
      }
    }
   ''')
  (work/'UfoRace.c').write_text(source)
  with (work/'build.log').open('w') as log:subprocess.run(['make','-C',str(work/'default'),'WITH_UZENET=0','KERNEL_DIR='+str(a.kernel),'-j4'],check=True,stdout=log,stderr=log)
  syms={line.split()[-1]:int(line.split()[0],16)&65535 for line in subprocess.check_output(['avr-nm',str(work/'default/UfoRace.elf')],text=True).splitlines() if len(line.split())==3}
  config=work/'isolated.cfg';config.write_text('ResidentBootloader=0\n')
  with socket.socket() as reserve:reserve.bind(('127.0.0.1',0));port=reserve.getsockname()[1]
  with (work/'emulator.log').open('w') as log:
   proc=subprocess.Popen([str(a.emulator),'--headless','--unthrottled','--config',str(config),'--api-port',str(port),str(work/'default/UfoRace.hex')],cwd=work,stdout=log,stderr=log)
   try:
    for _ in range(200):
     try:s=socket.create_connection(('127.0.0.1',port),timeout=1);break
     except OSError:time.sleep(.05)
    else:raise RuntimeError('No emulator API')
    s.settimeout(10);stream=s.makefile('rwb',buffering=0)
    banner=json.loads(stream.readline());assert banner.get('connected') or banner.get('hello')=='CUzeBox API',banner
    def cmd(value):
     stream.write((value+'\n').encode())
     while True:
      response=json.loads(stream.readline());
      if 'ok' in response:assert response['ok'],response;return response
    def read(address,count=1):return cmd('READ_MEM SRAM '+str(address)+' '+str(count))['values']
    for _ in range(15000):
     if read(syms['uf_bench_done'])[0]:break
     time.sleep(.02)
    else:raise RuntimeError('Benchmark did not complete')
    ticks=read(syms['uf_bench_ticks'],2);ticks=ticks[0]+256*ticks[1];assert ticks>0
    results[label]={'scene':a.scene,'draws':a.draws,'vsync_ticks':ticks,'milliseconds_per_draw':ticks*1000/60/a.draws}
    if a.scene=='stress':
     def word(name):
      v=read(syms[name],2);return v[0]+256*v[1]
     results[label].update(frames=word('uf_bench_frames'),missed_deadlines=word('uf_bench_misses'),max_ticks=read(syms['uf_bench_max_ticks'])[0],worst_track=read(syms['uf_bench_worst_track'])[0],worst_slot=read(syms['uf_bench_worst_slot'])[0],worst_offset=word('uf_bench_worst_offset'))

    cmd('QUIT');s.close()
   finally:
    if proc.poll() is None:proc.terminate()
    proc.wait(timeout=10)
 print(json.dumps(results,indent=2));results['speedup']=results['before']['vsync_ticks']/results['after']['vsync_ticks']
 (a.output/'result.json').write_text(json.dumps(results,indent=2)+'\n')
if __name__=='__main__':main()
