from check import Emulator,OUT

def main():
 e=Emulator(OUT/'hud-timing');a=e.api
 try:
  a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
  print('error',e.read('wolf_error'),'ready',e.read('video_ready'),flush=True)
  a.command('SET_INPUT 0 8 4');a.frames(120)
  print('scene',e.read('wolf_scene'),'error',e.read('wolf_error'),'fields',e.read('wolf_fields',2),flush=True)
  a.command('VIDEO_BEAM ENABLE')
  def go(n):a.command('STEP_INTO');a.command(f'RUN_TO {e.sym[n]//2}');a.wait();return a.command('VIDEO_BEAM READ')
  go('WolfVideo');lines=[]
  for _ in range(144):lines.append(go('wolf_line_end'))
  print('bitmap',len(lines),'deltas',sorted({b['line_start_abs']-a['line_start_abs'] for a,b in zip(lines,lines[1:])}),flush=True)
  for i in range(3):
   beam=go('wolf_hud_line_end');print('hud',i,'delta',beam['line_start_abs']-lines[-1]['line_start_abs'],'pixels',[(j,p) for j,p in enumerate(beam['pixels']) if p][:20],flush=True);lines.append(beam)
  a.screenshot(e.folder/'hud.png')
 finally:e.close()
if __name__=='__main__':main()
