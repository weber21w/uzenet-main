"""Native duck/high-block/low-block picture clocks and actual sprite selection.

This checks the sleep streams. Button-vector transitions, rise/unblock and turn
control have separate parity work; these cases never assume those are done.
"""
import json,struct
from pathlib import Path
from native_fixture import Scene


def exercise(api,symbols,reset):
    out=Path(__file__).resolve().parents[1]/'build/actors';meta=json.loads((out/'ground.json').read_text());art=json.loads((out/'psx.json').read_text());data=(out/'MK.DAT').read_bytes()
    scene=Scene(api,symbols);cases=[];desired=[0,0]
    def raw(n,c=1):return scene.raw(n,c)
    def val(n,p=0):return raw(n,2)[p]
    def write(n,v):scene.write(n,v)
    def pair(n,p,v):a=list(raw(n,2));a[p]=v;write(n,a)
    def run(n):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():
        run('mk_input_ready');write('mk_input_raw',struct.pack('<HH',*desired));run('mk_simulated')
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for slot,f in enumerate((1,2,3,5)):
        p=slot&1
        for mode,keys in ((1,32),(2,2048),(3,32|2048)):
            desired[:]=[0,0];reset(f);write('mk_x',[32,80]);write('mk_no_repell',[255])
            r=meta['fighters'][slot]['states'][str(mode)];length=r['length']
            if mode==3:
                scene.duck(field,p,desired)
                assert val('mk_stance',p)==1 and val('mk_movement_step',p)==6
            desired[p]=keys
            for age in range(length+4):
                field();assert val('mk_stance',p)==mode
                assert val('mk_movement_step',p)==min(age+1,length),(f,mode,age,'native ground clock',val('mk_movement_step',p),length)
                assert bool(val('mk_movement_done',p))==(age>=length-1),(f,mode,age,'last ground picture duration')
            cases.append(dict(fighter=f,player=p,state=r['name'],test='every sleep field and stable hold',fields=length))
            for age in range(length):
                # Select the source record after simulation, before the actual
                # compositor. Check every field, including repeated pictures.
                run('mk_world_clock_ready');pair('mk_stance',p,mode);pair('mk_movement_step',p,age+1);pair('mk_movement_done',p,1);pair('mk_action',p,0);run('mk_presented')
                expected=r['poses'][age];assert val('mk_psx_animation',p)==r['animation']
                assert val('mk_psx_frame',p)==expected&255
                offset,width,_,height,_=struct.unpack_from('<IBbBb',data,art['fighters'][slot]['directory']+expected*8)
                face=raw('mk_shown',9)[5+p];actual=int.from_bytes(raw('draw_address',8)[p*4:p*4+4],'little')
                assert actual==offset,(f,mode,age,'native ground picture',actual,expected)
                cases.append(dict(fighter=f,player=p,state=r['name'],test='actual compositor uses source ground picture',field=age,pose=expected))
        print(f'Native duck/block picture clocks passed for fighter {f}',flush=True)
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'native ground stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
