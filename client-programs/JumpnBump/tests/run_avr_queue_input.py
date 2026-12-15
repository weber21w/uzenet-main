"""Independent input-frame oracle, full AVR ABI, FIFO guards and atomic publish."""
from pathlib import Path
import argparse,json,os,subprocess,tempfile,shutil
parser=argparse.ArgumentParser()
parser.add_argument('--size',type=int,choices=[32,64,128,256],default=64)
parser.add_argument('--consume',action='store_true',help='Also model a concurrent ISR consumer between instructions on successful reservations')
args=parser.parse_args()
root=Path(__file__).resolve().parents[1];out=root/f'tests/build/queue52-unit-{args.size}{"-consume" if args.consume else ""}';out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
transport=out/'transport.S';elf=out/'test.elf';blob=out/'test.bin'
run(['python3',root/'tools/build_transport.py',root.parents[1]/'custom-firmware/client/un_minimal_avr.S',transport])
flags=['-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections',f'-DUART_TX_BUFFER_SIZE={args.size}','-I'+str(root.parents[1]/'custom-firmware/client'),'-I'+str(root.parents[1]/'custom-firmware/include')]
run(['avr-gcc',*flags,'-Wl,--gc-sections',root/'tests/avr_queue_input_test.c',root/'tests/avr_queue_input_abi.S',root/'tests/avr_core_abi.S',root/'network/jnb_queue_input.S',root/'network/jnb_sample.S',transport,'-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
syms={a[2]:int(a[0],16) for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
native=(root/'tests/avr_core_runner.c').read_text()
at=native.index('static unsigned read32')
audit=''.join(f'#define S_{n.upper()} {syms[n]&4095}\n' for n in ('audit_live','uart_tx_head','uart_tx_tail','queue_storage','expected','expected_head','expected_result'))
audit+=f'#define QUEUE_BYTES {args.size+18}\n'
audit+=f'#define QUEUE_MASK {args.size-1}\n#define CONSUME {int(args.consume)}\n'
audit+=r'''
static unsigned active,old_head,publishes,audited,saved_tail,ticks,consumed;
void queue_trace(void){
 cu_state_cpu_t *c=cu_avr_get_state();
 if(c->sram[S_AUDIT_LIVE]){
  if(!active){active=1;old_head=c->sram[S_UART_TX_HEAD];publishes=0;saved_tail=c->sram[S_UART_TX_TAIL];ticks=0;}
  unsigned head=c->sram[S_UART_TX_HEAD];
  if(head!=old_head){
   if(++publishes!=1 || head!=c->sram[S_EXPECTED_HEAD] || memcmp(c->sram+S_QUEUE_STORAGE,c->sram+S_EXPECTED,QUEUE_BYTES)){
    fprintf(stderr,"partial or duplicate input publication at audit %u pc=%04x\n",audited,(c->pc&32767)*2);exit(2);
   }
   old_head=head;
  }
  /* Consumer only sees the published head, including during CRC and stores.
   * Run on reservations already known to fit, leaving reject cases exact.
   * This models ring ownership, without injecting AVR work or register changes. */
  if(CONSUME && c->sram[S_EXPECTED_RESULT] && (++ticks&7)==0){
   unsigned tail=c->sram[S_UART_TX_TAIL];
   if(tail!=head){
    if(c->sram[S_QUEUE_STORAGE+7+tail]!=c->sram[S_EXPECTED+7+tail]){fprintf(stderr,"consumer read partial input %u\n",audited);exit(2);}
    c->sram[S_UART_TX_TAIL]=(tail+1)&QUEUE_MASK;consumed++;
   }
  }
 }else if(active){
  if(publishes!=c->sram[S_EXPECTED_RESULT]){fprintf(stderr,"missing input publication %u\n",audited);exit(2);}
  /* Restore the fixture's tail before its ordinary no-consumer comparison. */
  if(CONSUME)c->sram[S_UART_TX_TAIL]=saved_tail;
  active=0;audited++;
 }
}
'''
native=native[:at]+audit+native[at:]
native=native.replace('printf("{\\"result\\":%u,\\"cases\\":%u,\\"clocks\\":[",status,read32(cpu,cases));',
 'printf("{\\"consumed_bytes\\":%u,\\"audited_cases\\":%u,\\"result\\":%u,\\"cases\\":%u,\\"clocks\\":[",consumed,audited,status,read32(cpu,cases));')
assert '"consumed_bytes' in native
(out/'runner.c').write_text(native)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-queue-core-') as temp:
 local=Path(temp)
 for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
 for n in names:shutil.copyfile(src/n,local/n)
 p=local/'cu_avr_n.h';s=p.read_text();needle=' /* GDB stuff should be added here later */';assert s.count(needle)==1
 p.write_text(s.replace(needle,' extern void queue_trace(void); queue_trace();\n'+needle))
 run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),out/'runner.c',*[local/n for n in names],'-o',runner])
env={**os.environ,'JNB_AVR_STEPS':'30000000'}
with tempfile.TemporaryDirectory(prefix='jnb-queue-sd-') as sd:
 report=json.loads(run([runner,blob,*[hex(syms[n]) for n in ('core_result','core_cases','core_clocks')]],cwd=sd,env=env))
assert report['result']==165 and report['cases']==262144+args.size**2*8+65536+4096,report
assert report['clocks'][0]<report['clocks'][1] and report['clocks'][2]<report['clocks'][3],report
assert report['audited_cases']==262144+args.size**2*8
assert bool(report['consumed_bytes'])==args.consume
report.update(buffer_size=args.size,queue_cases=262144+args.size**2*8,expand_cases=65536,timed_cases=4096,atomic_head_publication_audited=True,modeled_concurrent_consumer=args.consume)
report['mean_cycles_with_wrapper']={k:report['clocks'][i]/4096 for i,k in enumerate(['assembly_queue','reference_queue','assembly_expand','reference_expand'])}
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
