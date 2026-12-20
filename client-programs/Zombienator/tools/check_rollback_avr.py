import json,subprocess
from avr_test_utils import *
D=R/'build/rollback-test';D.mkdir(exist_ok=True)
sym=symbols(R/'build/ROLLBACK.elf')
a,p,log=launch(D,R/'build/ROLLBACK.UZE')
try:
    a.command(f'RUN_TO {sym["main"]//2}');a.wait();a.command('STACK_PROBE CLEAR')
    a.command(f'RUN_TO {sym["test_done"]//2}')
    end=time.monotonic()+180
    while time.monotonic()<end:
        state=a.command('GET_STATE')
        if state['paused']:break
        time.sleep(.1)
    else:
        a.command('PAUSE')
        print('timeout state',a.command('GET_STATE'),'phase',a.memory('SRAM',sym['test_phase'],1).hex(),flush=True)
    value=lambda name,n:int.from_bytes(a.memory('SRAM',sym[name],n),'little')
    result={name:value(name,n) for name,n in [('test_phase',1),('test_error',1),('test_tiles',2),('test_cache_checks',1),('test_camera_checks',1),('test_population_checks',1),('test_stack_gap',2)]}
    stack=a.command('STACK_PROBE');result['stack']=stack
    result['stack_gap']=stack['minimum_sp']+1-(sym['__bss_end']&65535)
    result['hardware_tested']=False
    if result['test_error']:result['remote0']=a.memory('SPIRAM',0,13).hex()
    (D/'results.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True)
    assert result['test_phase']==6 and result['test_error']==0,result
    assert result['stack_gap']>0,result
finally:close(a,p,log)
