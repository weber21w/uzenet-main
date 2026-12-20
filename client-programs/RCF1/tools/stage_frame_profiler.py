"""Stage an isolated CUzeBox with filtered foreground-stage timestamps."""
from pathlib import Path
import tarfile
R=Path(__file__).resolve().parents[1]
E=R.parents[2]/'uzebox-master/demos/Amoebax/default/network-test/emulator'
changes={}
s=(E/'cu_avr.c').read_text(encoding='utf-8')
s='#include <stdlib.h>\n'+s
at='static void cu_avr_timing_irq_enter(auint vector)\n{'
s=s.replace(at,'''static unsigned rcp_irq_depth;
static uint32 rcp_irq_start,rcp_irq_total;
static long rcp_trace_address=-1;
'''+at+'''
 if(rcp_irq_depth++==0)rcp_irq_start=cpu_state.cycle;''',1)
s=s.replace('static void cu_avr_timing_irq_exit(void)\n{','''static void cu_avr_timing_irq_exit(void)
{
 if(rcp_irq_depth && --rcp_irq_depth==0)rcp_irq_total+=WRAP32(cpu_state.cycle-rcp_irq_start);''',1)
s=s.replace(' if (memory_trace_on){\n  uint32 seq', ''' if (memory_trace_on && (rcp_trace_address<0 ||
     (region==CU_AVR_WATCH_REGION_SRAM && (flags&CU_AVR_WATCH_WRITE) && addr==(auint)rcp_trace_address))){
  uint32 seq''',1)
s=s.replace('  e->abs_cycle = cpu_state.cycle;','  e->abs_cycle = cpu_state.cycle;\n  e->fg_cycle=WRAP32(cpu_state.cycle-rcp_irq_total);',1)
s=s.replace(' memory_trace_on = enable ? TRUE : FALSE;',''' {
  char const* env=getenv("CUZE_TRACE_SRAM");
  rcp_trace_address=env?strtol(env,NULL,0):-1;
 }
 memory_trace_on = enable ? TRUE : FALSE;''',1)
s=s.replace(' memory_trace_on = FALSE;\n memory_trace_seq = 0U;',' rcp_irq_depth=0;rcp_irq_start=0;rcp_irq_total=0;\n memory_trace_on = FALSE;\n memory_trace_seq = 0U;',1)
changes['cu_avr.c']=s
s=(E/'cu_avr.h').read_text(encoding='utf-8');s=s.replace(' uint32 abs_cycle;\n uint16 pc;',' uint32 abs_cycle;\n uint32 fg_cycle;\n uint16 pc;',1);changes['cu_avr.h']=s
s=(E/'api_server.c').read_text(encoding='utf-8');a=s.index('static void api_handle_memory_trace(');b=s.index('\n#endif',a)
body=s[a:b].replace('\\"value\\":%u}', '\\"value\\":%u,\\"fg_cycle\\":%u}').replace('(unsigned)e.addr, (unsigned)e.value);','(unsigned)e.addr, (unsigned)e.value, (unsigned)e.fg_cycle);')
assert 'fg_cycle' in body;s=s[:a]+body+s[b:];changes['api_server.c']=s
out=R/'build/frame-profiler-source.tar.gz'
with tarfile.open(out,'w:gz') as tar:
 for p in E.rglob('*'):
  if not p.is_file() or any(part.startswith(('_obj','.git','build')) for part in p.relative_to(E).parts):continue
  if p.suffix.lower() not in ('.c','.h','.mk','.inc','.py','.png','.txt','.ico','.md','.js','.css','.html','.rc') and p.name!='Makefile':continue
  rel=p.relative_to(E).as_posix()
  if rel in changes:
   import io
   data=changes[rel].encode();info=tarfile.TarInfo(rel);info.size=len(data);tar.addfile(info,io.BytesIO(data))
  else:tar.add(p,arcname=rel,recursive=False)
print(out,out.stat().st_size)
