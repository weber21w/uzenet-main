# Native three-slot linked-instruction checks. Executed with the shared AVR
# interpreter from test_uart_cycles.py; also reused by publication/stack tests.
import random
class ScanlineComplete(Exception):pass
for phase,cycles,edge,reads in [(1,216,62,2),(2,156,129,1),(4,221,None,2)]:
 for wrap in (False,True):
  for head,tail in ((0,0),(RING_BYTES-1,10),(0,1)):
   for slot in (0,1):
    for count in range(reads+1):
     c=AVR(phase,list(range(1,count+1)),head,tail,False,slot)
     start=symbols['mix_buf']+(789 if wrap else 0);c.word('mix_pos',start)
     c.mem[symbols['mix_block']]=1 if wrap else 88
     c.mem[start:start+3]=bytes([17,93,221]);before=c.r.copy()
     c.run('update_sound')
     assert c.cycles==cycles,(phase,wrap,c.cycles)
     assert c.edges==([] if edge is None else [edge]),(phase,c.edges)
     assert len(c.reads)==count
     assert all(c.r[i]==before[i] for i in range(2,31))
     assert c.mem[0xb3]==17 and c.mem[0x4b]==93 and c.mem[0x4a]==221
     assert c.word('mix_pos')==symbols['mix_buf']+(0 if wrap else 3)
     assert c.mem[symbols['mix_bank']]==int(wrap)
print('PASS: three-sample prefetch, constant wrap/epoch, exact sync edges and UART paths')
# Compare linked assembly output/state with the wire codec for every slope,
# both signs, odd/even counts and state that spans several decoded blocks.
rng=random.Random(47203)
for slope in range(2,128):
 for count in (1,2,15,16,31,32):
  c=AVR(2,[],0,0);c.r[1]=0
  source=6000;destination=6100;state=6200
  packed=bytes(rng.randrange(256) for _ in range((count+1)//2))
  initial=[rng.randrange(256),slope,rng.choice([0,8]),rng.randrange(2),rng.randrange(4)]
  c.mem[source:source+len(packed)]=packed;c.mem[state:state+8]=bytes(initial+[4,0,0])
  c.r[24:26]=[source&255,source>>8];c.r[22]=count
  c.r[20:22]=[state&255,state>>8];c.r[18:20]=[destination&255,destination>>8];before=c.r.copy()
  accum,step,last,run,quiet=initial;expected=[]
  for i in range(count):
   nibble=(packed[i//2]>>(4*(i%2)))&15
   magnitude=2*nibble-15 if nibble>=8 else 15-2*nibble
   delta=max(1,(magnitude*step+8)>>4)
   accum=max(0,min(255,accum+(delta if nibble>=8 else -delta)));expected.append(accum)
   sign=nibble&8
   if run and sign==last:run+=1
   else:last=sign;run=1
   quiet+=1
   if quiet>=4:
    quiet=0;run=0
    if step>2:step-=1
   if run>=2:
    run=quiet=0
    if step<127:step+=1
  c.run('RadioDecode4Ram')
  assert list(c.mem[destination:destination+count])==expected,(slope,count)
  unused=(8-count*4%8)%8;cache=packed[-1]>>(8-unused) if unused else 0
  assert list(c.mem[state:state+8])==[accum,step,last,run,quiet,4,cache,unused],(slope,count)
  assert (c.r[24]|c.r[25]<<8)==source+len(packed)
  assert not c.spi_writes
  assert c.r[1]==0 and all(c.r[i]==before[i] for i in [*range(2,18),28,29])
  assert c.cycles<90*count+110,(slope,count,c.cycles)
print('PASS: RAM-output nibble decoder across every slope, clipping, state continuation, odd/even blocks and C ABI')
# Native fallback decoder: every depth/slope, byte boundaries and C ABI.
for bits in (1,2,3):
 for slope in range(2,128):
  for count in (1,2,15,16,31,32):
   c=AVR(2,[],0,0);c.r[1]=0;source=6000;destination=6100;state=6200
   packed=bytes(rng.randrange(256) for _ in range((count*bits+7)//8))
   initial=[rng.randrange(256),slope,rng.choice([0,1<<(bits-1)]),rng.randrange(2),rng.randrange(4)]
   c.mem[source:source+len(packed)]=packed;c.mem[state:state+8]=bytes(initial+[bits,0,0])
   c.r[24:26]=[source&255,source>>8];c.r[22]=count
   c.r[20:22]=[state&255,state>>8];c.r[18:20]=[destination&255,destination>>8];before=c.r.copy()
   accum,step,last,run,quiet=initial;expected=[];word=int.from_bytes(packed,'little')
   for i in range(count):
    sample_code=(word>>(i*bits))&((1<<bits)-1);half=1<<(bits-1);levels=1<<bits
    magnitude=2*sample_code+1-levels if sample_code&half else levels-1-2*sample_code
    delta=max(1,(magnitude*step+half)>>bits)
    accum=max(0,min(255,accum+(delta if sample_code&half else -delta)));expected.append(accum)
    sign=sample_code&half
    if run and sign==last:run+=1
    else:last=sign;run=1
    quiet+=1
    if quiet>=4:
     quiet=0;run=0
     if step>2:step-=1
    if run>=2:
     run=quiet=0
     if step<127:step+=1
   c.run('RadioDecodeLowRam')
   assert list(c.mem[destination:destination+count])==expected,(bits,slope,count)
   unused=(8-count*bits%8)%8;cache=packed[-1]>>(8-unused) if unused else 0
   assert list(c.mem[state:state+8])==[accum,step,last,run,quiet,bits,cache,unused],(bits,slope,count)
   assert (c.r[24]|c.r[25]<<8)==source+len(packed)
   assert not c.spi_writes
   assert c.r[1]==0 and all(c.r[i]==before[i] for i in [*range(2,18),28,29])
   assert c.cycles<150*count+150,(bits,slope,count,c.cycles)
print('PASS: RAM-output1/2/3bit fallback decoder, every slope, clipping, byte boundaries and C ABI')
# Arbitrary bank/ring splits must preserve packed-bit carry, including odd
# nibble splits and3-bit codes spanning a byte. Compare every prefix/state.
for bits in (1,2,3,4):
 for slope in (2,16,127):
  chunks=(1,2,3,5,7,11,16,31,32,31,32,32,32);count=sum(chunks)
  packed=bytes(rng.randrange(256) for _ in range((count*bits+7)//8))
  c=AVR(2,[],0,0);c.r[1]=0;source=6000;destination=6300;state=6200;pointer=source
  c.mem[source:source+len(packed)]=packed;c.mem[state:state+8]=bytes([128,slope,0,0,0,bits,0,0])
  accum=128;step=slope;last=run=quiet=prefix=0;expected=[];word=int.from_bytes(packed,'little')
  for chunk in chunks:
   for i in range(prefix,prefix+chunk):
    value=(word>>(i*bits))&((1<<bits)-1);half=1<<(bits-1);levels=1<<bits
    magnitude=2*value+1-levels if value&half else levels-1-2*value
    delta=max(1,(magnitude*step+half)>>bits);accum=max(0,min(255,accum+(delta if value&half else -delta)));expected.append(accum)
    sign=value&half
    if run and sign==last:run+=1
    else:last=sign;run=1
    quiet+=1
    if quiet>=4:
     quiet=0;run=0
     if step>2:step-=1
    if run>=2:
     run=quiet=0
     if step<127:step+=1
   c.r[24:26]=[pointer&255,pointer>>8];c.r[22]=chunk;c.r[20:22]=[state&255,state>>8]
   dest=destination+prefix;c.r[18:20]=[dest&255,dest>>8]
   c.run('RadioDecode4Ram' if bits==4 else 'RadioDecodeLowRam');pointer=c.r[24]|c.r[25]<<8;prefix+=chunk
   used=(prefix*bits+7)//8;available=used*8-prefix*bits;cache=packed[used-1]>>(8-available) if available else 0
   assert pointer==source+used and list(c.mem[state:state+8])==[accum,step,last,run,quiet,bits,cache,available],(bits,slope,prefix)
   assert list(c.mem[destination:destination+prefix])==expected
   assert not c.spi_writes
print('PASS: RAM-output arbitrary block continuation, all depths, packed-bit carry and no SPI access')
# Preserve IRQ ABI for both normal slots and the two kinds of VSYNC half-line.
for stage in (0xc0,0x80,0x90,0xb0):
 c=AVR(2,[91],0,0);c.mem[0x28]=0xb6;c.mem[0x5f]=0xa7;c.mem[0x4b]=177;c.mem[0x4a]=188;c.mem[0x3e]=stage;c.C=c.Z=1
 before=c.r.copy();position=c.word('mix_pos');c.run('radio_audio_mid_irq')
 assert c.r==before and c.C==c.Z==1
 assert c.mem[0x28]==0xb6 and c.mem[0xb3]==177 and c.word('mix_pos')==position
 assert not c.edges
 assert len(c.reads)==int(not stage&0x10)
 assert c.cycles<180
print('PASS: normal and VSYNC audio IRQs preserve foreground/video state')
rng=random.Random(47203)
patterns=[[4]*32,[0]*32,[i%8 for i in range(32)]]
for mask in range(128):
 row=[4]*32
 for bit,col in enumerate((0,6,7,8,19,20,21)):row[col]=1 if mask&(1<<bit) else 6
 patterns.append(row)
patterns += [[rng.randrange(8) for _ in range(32)] for _ in range(50)]
render_polls=[]
for variant in range(20):
 for row in patterns:
  head,tail=((0,0),(RING_BYTES-1,10),(0,1),(0,2),(RING_BYTES-2,10))[variant%5]
  count=variant//5
  data=[0xa6,0x5b][:min(count,2)] if count!=3 else []
  c=AVR(2,data,head,tail,tail_slot=variant%2)
  def pair(reg,value):c.r[reg:reg+2]=[value&255,value>>8]
  def finish_frame(c,pc):
   if pc==symbols['radio_render_frame_registers_ready']:raise ScanlineComplete
  c.hook=finish_frame
  try:c.run('radio_render_frame_registers')
  except ScanlineComplete:pass
  assert c.cycles==14
  pair(2,0x2000);pair(4,0x800);pair(6,0x2100)
  for tile in range(8):
   pix=bytes((tile*29+i*17)&255 for i in range(8));mem=c.mem if tile<4 else c.flash;addr=(0x800 if tile<4 else 0x2000)+tile*64;mem[addr:addr+8]=pix
  c.mem[0x1000:0x1020]=bytes(row);pair(28,0x1001);c.r[21]=row[0]
  c.mem[0x4b]=177;c.mem[0x4a]=188
  base=symbols['radio_rx_buf']
  before=bytes(c.mem[base:base+RING_BYTES])
  def finish(c,pc):
   if count==3 and pc==symbols['radio_render_rx_capture_second']:c.fifo=[0x5b]
   if len(c.pixel_writes)==256:raise ScanlineComplete
  c.hook=finish
  try:c.run('radio_center_cache')
  except ScanlineComplete:pass
  expected=[(tile*29+i*17)&255 for tile in row for i in range(8)]
  assert [v for _,v in c.pixel_writes]==expected,(row,[v for _,v in c.pixel_writes][:16],expected[:16])
  intervals=[b[0]-a[0] for a,b in zip(c.pixel_writes,c.pixel_writes[1:])]
  assert intervals==[5 if i%2==0 else 6 for i in range(255)],(row,intervals)
  assert [v for _,v in c.pcm_writes]==[177,188],c.pcm_writes
  if count==2:render_polls.append(tuple(156+10+p-14 for p in c.polls))
  c.cycles=0
  def finish_publish(c,pc):
   if pc==symbols['radio_render_rx_publish_end']:raise ScanlineComplete
  c.hook=finish_publish
  try:c.run('radio_render_rx_publish')
  except ScanlineComplete:pass
  assert c.cycles==47,(variant,c.cycles)
  received=data if count!=3 else [0x5b]
  cursor=head;dropped=False
  for value in received:
   next_head=(cursor+1)%RING_BYTES
   if next_head==tail:dropped=True;continue
   assert c.mem[base+cursor]==value,(variant,cursor)
   cursor=next_head
  assert c.word('radio_rx_head')==base+cursor,(variant,c.word('radio_rx_head'),cursor)
  assert bool(c.r[25]&1)==dropped,(variant,c.r[25])
  # Tail and all later unread bytes must survive both full cases unchanged.
  if head!=tail:
   unread=tail
   while unread!=head:
    assert c.mem[base+unread]==before[unread],(variant,unread)
    unread=(unread+1)%RING_BYTES
print('PASS: linked scanlines; two independent captures, ring wrap/full/empty, unread canaries, exact256 pixels and PCM writes')
# The frame guard handles either foreground tail slot without waiting for it.
# Every backlog and boundary case has the same32-cycle timing budget.
for tail in (0,1,255,256,RING_BYTES-1):
 for pending in range(RING_BYTES):
  for ready in (0,1):
   slot=pending%2;c=AVR(2,[],(tail+pending)%RING_BYTES,tail,tail_slot=slot)
   c.mem[symbols['radio_frame_height']]=112;c.mem[symbols['radio_frame_ready']]=ready
   c.mem[symbols['render_lines_count']]=1
   def finish_guard(c,pc):
    if pc==symbols['radio_frame_rx_guard_end']:raise ScanlineComplete
   c.hook=finish_guard
   try:c.run('radio_frame_rx_guard')
   except ScanlineComplete:pass
   assert c.cycles==32,(tail,pending,ready,c.cycles)
   assert c.mem[symbols['render_lines_count']]==(112 if ready and pending<512 else 1),(tail,pending,ready)
print('PASS: RX high-water frame guard, every backlog, selector/wrap/readiness paths, constant32 cycles')
# Continuous 447443-baud wire: nominal 640 CPU cycles per 8N1 byte. Use
# 637 cycles conservatively to cover a slightly faster ESP divider, every
# arrival phase, rendered/ordinary/VSYNC lines, and a two-byte hardware FIFO.
probe=AVR(2,[1],0,0);probe.run('update_sound')
assert len(set(render_polls))==1,set(render_polls)
normal=[]
for stage,compare in ((0xc0,654),(0x80,1260)):
 c=AVR(2,[1],0,0);c.mem[0x3e]=stage;c.run('radio_audio_mid_irq')
 normal += [compare+15+p-67 for p in c.polls]
# Relative to first sample, whose timer count is 67.
render=[p-14 for p in probe.polls]+list(render_polls[0])
blank=[p-14 for p in probe.polls]+normal
vertical=[]
for phase in (1,4):
 c=AVR(phase,[1,2],0,0);c.run('update_sound');vertical.append([p-14 for p in c.polls])
extra=[]
for entry,stop in [('sync_pre_eq_no_sound_update','sync_end'),('radio_eq_extra','sync_eq_skip')]:
 c=AVR(2,[1,2],0,0)
 def finish(c,pc):
  if pc==symbols[stop]:raise ScanlineComplete
 c.hook=finish
 try:c.run(entry)
 except ScanlineComplete:pass
 extra.append([p+2 for p in c.polls])
for rendered_lines in (1,112,120,128):
 for offset in range(637):
  events=[];t=0
  for _ in range(2):
   for line in range(253):
    polls=render if 56<=line<56+rendered_lines else blank
    events += [(t+p,1) for p in polls];t+=1820
   for half in range(18):
    long=6<=half<12;polls=vertical[int(long)] if not half%2 else extra[int(long)]
    events += [(t+p,1) for p in polls];t+=910
  fifo=0
  for _,kind in sorted(events+[(v,0) for v in range(offset,t,637)]):
   if not kind:
    fifo+=1;assert fifo<=2,(offset,fifo,_,render,blank,vertical,extra)
   elif fifo:fifo-=1
print('PASS: 637 faster-ESP-wire phases at1/112/120/128 rendered heights across blanking/VSYNC schedules, two-byte UART FIFO')
