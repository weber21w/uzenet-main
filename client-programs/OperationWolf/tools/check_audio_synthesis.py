"""Compare the shipped AVR oscillators with independent DDS/LFSR equations."""
import hashlib,json,struct
from check import Emulator,OUT

def main():
 e=Emulator(OUT/'audio-synthesis');a=e.api;cases=0
 try:
  a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(180)
  for mode in (0,128):
   for divider in (1,2,36):
    for duty in (32,64,128,192):
     for tri_gate in (0,255):
      a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["update_sound"]//2}');a.wait();a.command('WRITE_REG R30 2')
      phases=(0x12ff,0x9abc,0xfedc);steps=(0x101,0x2456,0x789a);noise=0x4567;reload=7
      hot=struct.pack('<HBBHBBHBBBBBB',steps[0],30,duty,steps[1],22,192,steps[2],tri_gate,15,reload,mode,112,0)
      assert len(hot)==16
      e.write('wolf_audio_hot',hot);e.write('ApuPulse1PhaseLo',struct.pack('<HHH',*phases));e.write('ApuNoiseLfsr',struct.pack('<HB',noise,divider))
      a.command('STEP_OUT');a.wait()
      next_phases=tuple((x+y)&65535 for x,y in zip(phases,steps))
      sample=112+sum(amp if (phase>>8)<limit else 0 for phase,amp,limit in zip(next_phases,(30,22),(duty,192)))
      tri=next_phases[2]>>8;tri=min(tri,255-tri)//16-8
      sample+=tri if tri_gate else 0
      if divider==1:
       tap=6 if mode else 1;feedback=(noise^(noise>>tap))&1;noise=(noise>>1)|(feedback<<14);divider_after=reload
      else:divider_after=divider-1
      if noise&1==0:sample+=15
      assert e.read('ApuLastSample')==sample,('Mixed sample',mode,divider,duty,tri_gate,e.read('ApuLastSample'),sample)
      assert a.memory('SRAM',e.sym['ApuPulse1PhaseLo'],6)==struct.pack('<HHH',*next_phases)
      assert e.read('ApuNoiseLfsr',2)==noise and e.read('ApuNoiseDivider8')==divider_after
      cases+=1
  report={'status':'passed','uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),'mixed_sample_and_phase_cases':cases,'scope':'AVR synthesis arithmetic fixture, not full NES APU emulation or gameplay'}
  (OUT/'audio-synthesis-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
 finally:e.close()
if __name__=='__main__':main()
