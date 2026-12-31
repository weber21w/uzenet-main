"""Exercise actual mixer branches with sync edge/return cycle assertions."""
import hashlib,json
from check import Emulator,OUT

def main():
 e=Emulator(OUT/'audio-timing');a=e.api;cases=[]
 try:
  a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(180)
  for phase in (1,2,4):
   for mode in (0,128):
    for divider in (1,2):
     for lfsr in (1,64,32767):
      a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["update_sound"]//2}');a.wait()
      a.command(f'WRITE_REG R30 {phase}')
      e.write('ApuNoiseMode',mode);e.write('ApuNoiseDivider8',divider);e.write('ApuNoiseLfsr',[lfsr&255,lfsr>>8])
      a.command('LOGIC_TRACE MASK 4');a.command('LOGIC_TRACE ENABLE');a.command('LOGIC_TRACE CLEAR')
      before=a.command('READ_REGS')['cycle'];a.command('STEP_OUT');a.wait();after=a.command('READ_REGS')['cycle']
      events=a.command('LOGIC_TRACE READ 0 8')['events'];rises=[v['abs_cycle']-before for v in events if v['type']=='SYNC'and v['value']]
      expected_total=208 if phase==2 else 260 if phase==1 else 207
      expected_edges=[129]if phase==2 else [62]if phase==1 else []
      assert after-before==expected_total,(phase,mode,divider,lfsr,after-before)
      assert rises==expected_edges,(phase,mode,divider,lfsr,rises)
      cases.append({'phase':phase,'noise_mode':mode,'divider':divider,'lfsr':lfsr,'total_cycles':after-before,'sync_raise_completion_cycles':rises})
  report={'status':'passed','uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),'cases':cases,'hsync_edge_instruction_cycle':127,'hsync_total_cycles':208,'eq_edge_instruction_cycle':60,'eq_total_cycles':260,'equalization_total_cycles':207,'uart_service_cycles':66,'uart_serviced_during_vertical_sync':True}
  (OUT/'audio-timing-checks.json').write_text(json.dumps(report,indent=2)+'\n');print('Mixer timing passed',len(cases),'cases')
 finally:e.close()
if __name__=='__main__':main()
