#!/usr/bin/env python3
"""Run the compiled firmware adapter against the VM reference for 21000 passes."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def run(args):return subprocess.check_output(list(map(str,args)),text=True)
def main():
 p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);p.add_argument('--icon-passing',action='store_true');a=p.parse_args();out=a.build.resolve();cp=ROOT/'vendor/coproc';native=ROOT/'src/native'
 flags=['-std=c11','-O1','-fwrapv','-ffunction-sections','-fdata-sections','-I'+str(native),'-I'+str(cp/'include'),'-I'+str(ROOT/'firmware'),'-I'+str(out)]
 profile=out/'native-profile-host.o';run(['cc',*flags,'-DNHL94_NATIVE_TEST','-c',ROOT/'firmware/nhl94_native.c','-o',profile])
 # Share the exhaustive input generator and all state assertions with the VM test.
 s=(ROOT/'tests/check_native_vm.c').read_text().replace('#include "game_vm.h"','#include "game_vm.h"\n#include "nhl94_native.h"\n#include "nhl94_native_config.h"\nextern struct G *nhl94_native_test_state(void);\n#define g (*nhl94_native_test_state())')
 s=s.replace('int __flash_read(unsigned off,void *out,unsigned n){','static int packed_read(unsigned off,void *out,unsigned n){').replace('return __flash_read(off,dst,n);','return packed_read(off,dst,n);')
 mark='static void word(unsigned off,unsigned v)'
 helper='''static coproc_ctx_t native_ctx;
static uint8_t native_arena[8192];
static int profile_ready;
int nhl_native_main(void){
 if(!profile_ready){coproc_platform_t p={0};p.flash_read_fn=flash;p.native_model_fn=nhl94_native_step;coproc_ctx_init(&native_ctx,&p,native_arena,sizeof(native_arena));profile_ready=1;}
 uint8_t packet[40];static unsigned passes;
 uint16_t out=(passes++%3)?120:280;
 coproc_cmd_native_model_t step={NHL94_NATIVE_MODEL_ID,NHL94_NATIVE_COMPAT,28,out};
 memcpy(packet,&step,12);memcpy(packet+12,host_input,28);
 coproc_hdr_t h={COPROC_SYNC_MAGIC,COPROC_CMD_NATIVE_MODEL,1,COPROC_FLAG_NO_CRC,40};
 coproc_handle_packet(&native_ctx,&h,packet,reply);
 if(reply_op!=COPROC_RSP_VM_RESULT||reply_size!=sizeof(coproc_rsp_vm_result_t)+out){fprintf(stderr,"native adapter response %x bytes %u\\n",reply_op,reply_size);exit(3);}
 if((uintptr_t)&g<(uintptr_t)native_arena||(uintptr_t)&g+sizeof(g)>(uintptr_t)native_arena+sizeof(native_arena))exit(3);
 if(out==120){
  if(memcmp(snapshot,response+sizeof(coproc_rsp_vm_result_t),96)||memcmp(snapshot+256,response+sizeof(coproc_rsp_vm_result_t)+96,24))exit(3);
 }else if(memcmp(snapshot,response+sizeof(coproc_rsp_vm_result_t),280))exit(3);
 return 0;
}
'''
 if a.icon_passing:s=s.replace('host_input[18]=11;', 'host_input[25]=1;host_input[18]=11;')
 s=s.replace(mark,helper+mark);test=out/'check_native_profile.c';test.write_text(s)
 # Reuse the VM stack probe produced by check_model.py.
 run(['cc',*flags,test,profile,out/'coproc-host.o',out/'cpu-host.o','-Wl,--gc-sections','-lm','-o',out/'check_native_profile'])
 result=json.loads(run([out/'check_native_profile',out/'game_vm.code.bin',out/'game_vm.data.bin',ROOT/'assets/model-ro.bin',21000,1,1]));result.update(native_arena_bytes=8192,compiled_firmware_adapter=True,compact_and_full_snapshots=True,physical_performance_measured=False)
 run(['cc',*flags,ROOT/'tests/check_native_protocol.c',profile,out/'coproc-plain.o',out/'cpu-host.o','-Wl,--gc-sections','-lm','-o',out/'check_native_protocol'])
 protocol=json.loads(run([out/'check_native_protocol']));(out/'native-protocol-check.json').write_text(json.dumps(protocol,indent=2)+'\n')
 from make_native_core import generate
 lean=out/'coproc-native-profile.c';lean.write_text(generate((cp/'src/uzenet_coproc.c').read_text()));lean_obj=out/'coproc-native-core.o'
 run(['cc',*flags,'-Wno-switch-outside-range','-c',lean,'-o',lean_obj])
 run(['cc',*flags,'-DNHL_LEAN_PROFILE_TEST',ROOT/'tests/check_native_protocol.c',profile,lean_obj,out/'cpu-host.o','-Wl,--gc-sections','-lm','-o',out/'check_lean_protocol'])
 lean_result=json.loads(run([out/'check_lean_protocol']));(out/'lean-protocol-check.json').write_text(json.dumps(lean_result,indent=2)+'\n')
 result['icon_passing_enabled']=a.icon_passing
 (out/('native-icons-profile-check.json' if a.icon_passing else 'native-profile-check.json')).write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
