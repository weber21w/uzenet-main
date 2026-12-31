#!/usr/bin/env python3
"""Compare native C and the shipped VM, check its stack, pause actions and PC32."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def run(args):return subprocess.check_output(list(map(str,args)),text=True)
def main():
 p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);a=p.parse_args();out=a.build.resolve();native=ROOT/'src/native';cp=ROOT/'vendor/coproc'
 wrapper=out/'native_host.c';wrapper.write_text('int __flash_read(unsigned,void*,unsigned);\n#define main nhl_native_main\n#include '+json.dumps(str(native/'game.c'))+'\n')
 probe=out/'coproc_stack_probe.c';source=(cp/'src/uzenet_coproc.c').read_text();mark='        uint32_t pc = (uint32_t)vm->r[15] & pc_mask;';assert source.count(mark)==1
 source=source.replace(mark,'        if((uint32_t)vm->r[13]<native_model_min_sp)native_model_min_sp=(uint32_t)vm->r[13];\n        if((uint32_t)vm->r[13]<GAME_VM_GLOBALS_END){status=COPROC_VM_STATUS_FAULT;*out_fault=5;break;}\n'+mark)
 probe.write_text('#include "game_vm.h"\n#include <stdint.h>\nuint32_t native_model_min_sp=UINT32_MAX;\n'+source)
 flags=['-std=c11','-O1','-fwrapv','-ffunction-sections','-fdata-sections','-I'+str(native),'-I'+str(cp/'include'),'-I'+str(out)]
 objects=[]
 for name,path in [('model',wrapper),('coproc',probe),('cpu',cp/'src/uzenet_coproc_cpu.c')]:
  obj=out/(name+'-host.o');run(['cc',*flags,'-c',path,'-o',obj]);objects.append(obj)
 run(['cc',*flags,ROOT/'tests/check_native_vm.c',*objects,'-Wl,--gc-sections','-lm','-o',out/'check_native_vm'])
 result=json.loads(run([out/'check_native_vm',out/'game_vm.code.bin',out/'game_vm.data.bin',ROOT/'assets/model-ro.bin',21000,1,1]));result['wide_fuel_steps_saturate']=True
 run(['cc',*flags,ROOT/'tests/check_native_pause.c',objects[0],'-Wl,--gc-sections','-lm','-o',out/'check_native_pause'])
 pause=json.loads(run([out/'check_native_pause',ROOT/'assets/model-ro.bin']))
 plain=out/'coproc-plain.o';run(['cc',*flags,'-c',cp/'src/uzenet_coproc.c','-o',plain])
 run(['cc',*flags,ROOT/'tests/check_pc32.c',plain,objects[2],'-Wl,--gc-sections','-lm','-o',out/'check_pc32'])
 pc32=json.loads(run([out/'check_pc32']))
 for name,data in [('vm',result),('pause',pause),('pc32',pc32)]:(out/(name+'-check.json')).write_text(json.dumps(data,indent=2)+'\n')
 print(json.dumps(dict(vm=result,pause=pause,pc32=pc32),indent=2))
if __name__=='__main__':main()
