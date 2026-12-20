"""Instruction-cycle attribution over a fixed 256-step online workload."""
import bisect,json,subprocess,sys
from avr_test_utils import *
tag=sys.argv[1];D=R/'build/perf'/tag;D.mkdir(parents=True,exist_ok=True)
elf=R/'build/PERF.elf';sym=symbols(elf)
func=[]
for line in subprocess.check_output(['avr-nm','-n','-S',str(elf)],text=True).splitlines():
    v=line.split()
    if len(v)==4 and v[2] in ('t','T') and int(v[0],16)<65536:
        func.append((int(v[0],16)//2,int(v[1],16)//2,v[3]))
starts=[f[0] for f in func];cycles={}
a,p,log=launch(D,R/'build/PERF.UZE')
try:
    a.command(f'RUN_TO {sym["perf_start"]//2}');a.wait()
    a.command('STACK_PROBE CLEAR');a.command('PROFILE CLEAR');a.command('PROFILE ON')
    a.command(f'RUN_TO {sym["perf_done"]//2}');a.wait();a.command('PROFILE OFF')
    for start in range(0,32768,64):
        for s in a.command(f'READ_PROFILE {start} 64')['samples']:
            if not s['cycles']:continue
            i=bisect.bisect_right(starts,s['pc'])-1
            name=func[i][2] if i>=0 and s['pc']<func[i][0]+func[i][1] else 'unmapped'
            cycles[name]=cycles.get(name,0)+s['cycles']
    stack=a.command('STACK_PROBE')
    result=dict(tag=tag,steps=256,logic_hash=int.from_bytes(a.memory('SRAM',sym['perf_logic_hash'],4),'little'),
        error=int.from_bytes(a.memory('SRAM',sym['perf_error'],1),'little'),
        stack_gap=stack['minimum_sp']+1-(sym['__bss_end']&65535),
        cycles=dict(sorted(cycles.items(),key=lambda v:-v[1])))
    assert not result['error'] and result['stack_gap']>0,result
    (D/'results.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result),flush=True)
finally:close(a,p,log)
