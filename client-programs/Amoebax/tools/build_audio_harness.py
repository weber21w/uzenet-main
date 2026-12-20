"""Build a local CPU-only CUzeBox trace harness from installed sources."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
source=Path('C:/cuzebox-dev/tests/serial_link/catacombs_pair_headless.c').read_text()
prefix=source[:source.index('static int hexbyte')]
prefix=prefix[:prefix.index('/* SPI is irrelevant')] + prefix[prefix.index('/* Optional input devices'):]
prefix='#include "filesys.h"\n#include "cu_spir.h"\n'+prefix
loader=source[source.index('static int hexbyte'):source.index('static int open_cable')]
main=r'''
int main(int argc,char **argv){
  if(argc<2 || !load_hex(argv[1])) return 2;
  memset(&headless_esp,0,sizeof(headless_esp));
  filesys_setpath(argv[1],NULL,0);
  cu_spir_set_size(16);
  cu_avr_autofuse(FALSE); cu_ctr_reset(); cu_avr_reset();
  if(argc>2){
    unsigned address=strtoul(argv[2],NULL,0);
    for(unsigned entry=0;entry<8;entry++){
      cu_avr_temp_break_set(address,TRUE);
      while(!(cu_avr_run() & CU_BREAK)){}
      cu_state_cpu_t *c=cu_avr_get_state();
      printf("entry=%u phase=%u pc=%04x sp=%04x\n",entry,c->iors[30],c->pc&0x7fff,c->iors[CU_IO_SPL]|(c->iors[CU_IO_SPH]<<8));
      unsigned steps=c->iors[30]==2?200:1;
      for(unsigned i=0;i<steps;i++){
        printf("pc=%04x Z=%04x r16=%02x epoch=%02x SP=%04x\n",c->pc&0x7fff,c->iors[30]|c->iors[31]<<8,c->iors[16],c->iors[CU_IO_GPIOR2],c->iors[CU_IO_SPL]|c->iors[CU_IO_SPH]<<8);
        cu_avr_debug_step_instructions(1); cu_avr_run();
      }
      if(steps>1) return 0;
    }
    return 0;
  }
  unsigned rows; uint32_t cyc;
  for(unsigned f=0;f<3000;f++){
    run_frame(&rows,&cyc);
    cu_state_cpu_t *c=cu_avr_get_state();
    if(f<5 || f%100==0) printf("f=%u pc=%04x sp=%04x rows=%u cycles=%u MCUSR=%02x\n",
      f,c->pc,c->iors[CU_IO_SPL]|(c->iors[CU_IO_SPH]<<8),rows,cyc,c->iors[CU_IO_MCUSR]);
    if(f%100==0) printf("SD=%u audio_ready=%u music=%u SPI=%u\n",c->sram[0xe77],c->sram[0xb66],c->sram[0xeaf+7],c->sram[0xeaf+41]);
  }
  return 0;
}
'''
symbols_path=root/'default/audio-debug/symbols.txt'
if symbols_path.exists():
    symbols={name:int(addr,16)&0xfff for addr,name in
             re.findall(r'^([0-9a-f]+) [bB] (\w+)$',symbols_path.read_text(),re.M)}
    for old,name in [('0xe77','ax_sd_ready'),('0xb66','ready'),('0xeaf','mb_mix')]:
        main=main.replace(old,hex(symbols[name]))
    main=main.replace('cu_spir_set_size(16)','cu_spir_set_size(32)')
    main=main.replace('unsigned rows; uint32_t cyc;', 'unsigned rows, loaded=0; uint32_t cyc;')
    main=main.replace('run_frame(&rows,&cyc);', '''run_frame(&rows,&cyc);
    if(cu_avr_get_state()->sram[%d]) {
      ++loaded;
      unsigned keys=0;
      if(loaded==100 || loaded==550 || loaded==1000) keys=1U<<CU_CTR_SNES_A;
      if(loaded==400 || loaded==850) keys=1U<<CU_CTR_SNES_START;
      if(loaded==450 || loaded==900) keys=1U<<CU_CTR_SNES_B;
      cu_ctr_setsnes(0,keys);
    }''' % symbols['ready'])
    main=main.replace('if(f%100==0) printf(', 'if(f%%100==0) printf("track_first=%%u front=%%u\\n",c->sram[%d],c->sram[%d]);\n    if(f%%100==0) printf(' % (symbols['track_first'], symbols['ax_front']))
    if 'warning_active' in symbols:
        main=main.replace('unsigned rows, loaded=0;', 'unsigned rows, loaded=0, last_warning=0;')
        main=main.replace('if(f<5 || f%100==0)', '''if(loaded==300) c->sram[%d+30]=1;
    if(loaded==330) c->sram[%d+30]=0;
    if(c->sram[%d]!=last_warning) {
      last_warning=c->sram[%d];
      printf("warning=%%u track_first=%%u at frame %%u\\n",last_warning,c->sram[%d],f);
    }
    if(f<5 || f%%100==0)''' % (symbols['ax_match'],symbols['ax_match'],symbols['warning_active'],symbols['warning_active'],symbols['track_first']))
        main=main.replace('if(loaded==330)', '''if(loaded==1800) {
      /* AX_Match member offsets verified from this build's AVR DWARF. */
      c->sram[%d+361]=1; c->sram[%d+362]=0; c->sram[%d+363]=1;
      c->sram[%d]=3; c->sram[%d]=0;
    }
    if(loaded==330)''' % (symbols['ax_match'],symbols['ax_match'],symbols['ax_match'],symbols['ax_front'],symbols['ax_countdown_timer']))
(root/'default/audio-debug/headless.c').write_text(prefix+loader+main)
core=Path('C:/cuzebox-dev/cu_avr.c').read_text()
core='#include <stdio.h>\n#include <stdlib.h>\n'+core
core=core.replace('cu_avr_exec();', '''{
   unsigned trace_old=cpu_state.pc&0x7fff;
   cu_avr_exec();
   unsigned trace_new=cpu_state.pc&0x7fff;
   if(trace_old>=0x203f && trace_new>0x38 && trace_new<0x203f){
     fprintf(stderr,"INVALID CODE JUMP %04x -> %04x SP=%04x Z=%04x\\n",trace_old,trace_new,
       cpu_state.iors[CU_IO_SPL]|cpu_state.iors[CU_IO_SPH]<<8,
       cpu_state.iors[30]|cpu_state.iors[31]<<8);
     exit(9);
   }
  }''')
(root/'default/audio-debug/cu_avr_trace.c').write_text(core)

