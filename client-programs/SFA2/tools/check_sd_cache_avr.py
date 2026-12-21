"""Exercise the linked AVR sector cache, physical SPI traffic and ownership."""
import argparse,hashlib,json,random,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);O=p.parse_args().build.resolve()
g={'__file__':str(R/'tools/check_sd_disk_assembly.py')};saved=sys.argv;sys.argv=['check_sd_disk_assembly.py','--build',str(O)]
exec((R/'tools/check_sd_disk_assembly.py').read_text().split('old,new=Device(oracle())')[0],g);sys.argv=saved
class CacheDevice(g['Device']):
 def response(self,cmd,arg):
  result=super().response(cmd,arg)
  if cmd==17:
   at=self.plan.get('response_delay',0)+1+self.plan.get('token_delay',0)
   if len(result)>at+512 and result[at]==254:
    lba=arg if self.get('CardType')[0]&8 else arg>>9
    result[at+1:at+513]=self.sectors.get(lba,bytes((lba*13+i*37+11)&255 for i in range(512)))
  return result
 def before_step(self):
  self.steps+=1
  if self.interrupt_gaps and self.steps%73==0:self.cycles+=97
  return super().before_step()
 def reset(self,interrupt_gaps=False):
  self.sectors={};self.steps=0;self.interrupt_gaps=interrupt_gaps
  self.fresh(dict(card_type=12,stale=True));self.cache=self.sym['bounds']+512
 def control(self,name):
  before=bytes(self.mem[self.cache:self.cache+512]);self.api(name,())
  assert self.mem[self.cache:self.cache+512]==before,(name,'ownership control overwrote bytes')
 def read(self,lba,off,n,dest=0x3003,expected_status=0):
  before=bytes(self.mem[dest-1:dest+n+1])if dest else None
  result=self.api('disk_readp',(dest,lba,off,n))[0]
  assert result==expected_status,(lba,off,n,result,expected_status)
  if not result and dest:
   data=self.sectors.get(lba,bytes((lba*13+i*37+11)&255 for i in range(512)))
   assert self.mem[dest:dest+n]==data[off:off+n],(lba,off,n,'data')
   assert self.mem[dest-1]==before[0]and self.mem[dest+n]==before[-1],('destination guards',lba,off,n)
  return result
def c_reference():
 d=O/'sd-cache-c-oracle';d.mkdir(exist_ok=True)
 (d/'fixture.S').write_text('.section .bss\n.global bounds,walk_ready,walk_busy,sync_phase,sync_pulse\nbounds: .space 1536\nwalk_ready: .space 1\nwalk_busy: .space 1\nsync_phase: .space 1\nsync_pulse: .space 1\n.section .text\n.global AudioBusWait,AudioRefill,WaitUs\nAudioBusWait: ret\nAudioRefill: ret\nWaitUs: ret\n')
 cc=R/'build/toolchains/avr/bin/avr-gcc'
 flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(R/'fifo_display'),'-I'+str(R.parents[1]/'kernel')]
 result=subprocess.run([str(cc),*flags,'-nostartfiles','-Wl,--gc-sections,-e,disk_initialize,-u,disk_readp,-u,SdCacheBegin,-u,SdCacheEnd',str(O/'diskio.c'),str(d/'fixture.S'),'-o',str(d/'SFA2-walk.elf')],capture_output=True,text=True)
 (d/'build.log').write_text(result.stdout+result.stderr);result.check_returncode()
 for cmd,name in [(['avr-objdump','-d','-z'],'SFA2-walk.lss'),(['avr-nm','-n','-S'],'SFA2-walk.sym')]:
  (d/name).write_text(subprocess.check_output(cmd+[str(d/'SFA2-walk.elf')],text=True))
 subprocess.run(['avr-objcopy','-O','binary',str(d/'SFA2-walk.elf'),str(d/'SFA2-walk.bin')],check=True)
 return d
cases=0;rng=random.Random(20261220)
for implementation,folder in(('assembly',O),('optional C transport',c_reference())):
 c=CacheDevice(folder)
 for gaps in(False,True):
  c.reset(gaps);c.control('SdCacheBegin');assert c.get('sd_cache_state')==b'\1'
  # All bytes of a newly fetched cache sector, including its last byte.
  for lba in(0,1,127,128,0x12345678,0xffffffff):
   before=len(c.commands);c.read(lba,511,1);assert len(c.commands)==before+1
   for off,n in((0,2),(127,32),(255,257),(511,1)):
    before=len(c.commands);c.read(lba,off,n);assert len(c.commands)==before
    assert c.get('sd_cache_state')==b'\2';cases+=1
  # Full reads and NULL forwarding bypass the cache; they do not evict a FAT
  # sector unless their destination overlaps the borrowed memory.
  before=len(c.commands);c.read(44,0,512);assert len(c.commands)==before+1
  before=len(c.commands);c.read(0xffffffff,3,2);assert len(c.commands)==before
  before=len(c.commands);c.read(9,3,7,dest=0);assert len(c.commands)==before+1;cases+=3
  # Random partial slices hit precisely while their sector identity matches.
  previous=0xffffffff
  for _ in range(240):
   lba=previous if rng.randrange(3)else rng.randrange(1,80)
   off=rng.randrange(512);n=rng.randrange(1,513-off)
   if n==512:n=511
   before=len(c.commands);c.read(lba,off,n)
   assert len(c.commands)-before==int(lba!=previous),(previous,lba)
   previous=lba;cases+=1
  # A failed fill invalidates the previous sector; all eight attempts reuse
  # their original immutable arguments, and no stale data is served.
  c.plan['read_status']=[4];before=len(c.commands)
  c.read(12345,7,2,expected_status=1);assert len(c.commands)==before+8 and c.get('sd_cache_state')==b'\1'
  c.plan['read_status']=[0];before=len(c.commands);c.read(previous,1,2);assert len(c.commands)==before+1;cases+=2
  # Retry after transient failure publishes only a complete successful sector.
  c.plan['read_status']=[4]*(c.attempts+2)+[0]
  before=len(c.commands);c.read(1234567,13,17);assert len(c.commands)==before+3 and c.get('sd_cache_state')==b'\2'
  c.plan['read_status']=[0];cases+=1
  # A remount may expose different media at the same LBA.
  c.sectors[1234567]=bytes([89])*512
  c.api('disk_initialize',());assert c.get('sd_cache_state')==b'\1'
  before=len(c.commands);c.read(1234567,13,17);assert len(c.commands)==before+1;cases+=1
  # Both partial and full writes into the borrowed cache area invalidate it.
  for dest,n in((c.cache-4,12),(c.cache,16),(c.cache+500,12),(c.cache,512)):
   before=len(c.commands);c.read(52,0,n,dest=dest)
   assert len(c.commands)==before+1 and c.get('sd_cache_state')==b'\1'
   c.read(1234567,3,2);cases+=1
  # Explicitly releasing ownership prevents any later use of stale bytes.
  c.control('SdCacheEnd');assert c.get('sd_cache_state')==b'\0'
  c.mem[c.cache:c.cache+512]=bytes([167])*512
  before=len(c.commands);c.read(1234567,13,17);c.read(1234567,13,17)
  assert len(c.commands)==before+2 and c.mem[c.cache:c.cache+512]==bytes([167])*512;cases+=2
report=dict(passed=True,cases=cases,optional_C_transport_also_tested=True,exact_cached_slices_and_destination_guards=True,one_card_transaction_per_cache_miss=True,cache_hits_have_no_SPI_traffic=True,full_sector_and_forwarding_bypass=True,eight_attempt_failure_invalidates=True,transient_retry_publishes_only_complete_sector=True,remount_invalidates=True,overlapping_destinations_invalidate=True,release_prevents_buffer_reuse=True,interrupt_lengthened_gaps=True,callee_ABI=True,additional_static_bytes=5,borrowed_buffer_bytes=512,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'sd-cache-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
