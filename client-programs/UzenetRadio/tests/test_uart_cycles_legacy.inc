for head, tail in [(0,0), ((RING_BYTES-1),(RING_BYTES-1)), (0,1), ((RING_BYTES-1),0), (255,100)]:
    for count in range(3):
        for phase, expected, edge in [(1,198,62), (2,201,129), (4,203,None)]:
            for variant in range(4):
                pcm_wrap,tail_slot=bool(variant&1),variant>>1
                cpu = AVR(phase, range(1, count+1), head, tail, pcm_wrap,tail_slot)
                before = cpu.r.copy()
                cpu.run('update_sound')
                assert cpu.cycles == expected, (phase, head, tail, count, cpu.cycles)
                assert cpu.edges == ([] if edge is None else [edge]), cpu.edges
                assert len(cpu.reads) == count
                assert all(cpu.r[i] == before[i] for i in range(2,31)), 'register corruption'
                cursor = head
                for byte in range(1, count+1):
                    successor = (cursor+1) % RING_BYTES
                    if successor != tail: cursor = successor
                assert cpu.word('radio_rx_head') == symbols['radio_rx_buf'] + cursor
                if count and ((head+1) % RING_BYTES == tail):
                    assert cpu.mem[symbols['radio_rx_faults']] & 1
print('PASS: linked mixer fixed timing, sync edges, 0/1/2 RX bytes, wrap/full, register preservation')

# New half-line interrupt must preserve interrupted pixel/foreground state.
for wrap in (False,True):
    cpu=AVR(2,[91],0,0,wrap);cpu.mem[0x28]=0xb6;cpu.mem[0x5f]=0xa7;cpu.mem[0x4b]=177;cpu.C=1;cpu.Z=1
    before=cpu.r.copy();position=cpu.word('mix_pos');cpu.mem[position]=177
    cpu.run('radio_audio_mid_irq')
    assert cpu.cycles==105, cpu.cycles # +7 vector/entry and +4 dispatcher =116
    assert cpu.r==before and cpu.C==1 and cpu.Z==1
    assert cpu.mem[0x28]==0xb6 and cpu.mem[0x5f]==0xa7
    assert cpu.mem[0xb3]==177 and cpu.word('mix_pos')==position
    assert not cpu.edges and cpu.word('radio_rx_head')==symbols['radio_rx_buf']+1
print('PASS: 116-cycle blank-line PCM/RX IRQ preserves pixels, flags, registers and sync')

# Execute the actual assembly SPI writer and verify data, ABI, and minimum
# spacing. Interrupts can only lengthen the fixed waits; there is no CLI.
for repeat in (0,1):
    for count in (0,1,2,16,240):
        cpu=AVR(2,[],0,0);source=6000
        cpu.mem[source:source+count]=bytes((i*13+7)&255 for i in range(count))
        cpu.r[24:26]=[source&255,source>>8];cpu.r[22]=count;cpu.r[20]=repeat
        before=cpu.r.copy();cpu.run('RadioSpiWritePcm')
        expected=[(i*13+7)&255 for i in range(count) for _ in range(repeat+1)]
        assert [v for _,v in cpu.spi_writes]==expected
        assert all(b[0]-a[0]>=21 for a,b in zip(cpu.spi_writes,cpu.spi_writes[1:]))
        if count:assert cpu.cycles-cpu.spi_writes[-1][0]>=21
        assert all(cpu.r[r]==before[r] for r in [1,*range(2,18),28,29])
print('PASS: assembly PCM SPI writer, both rates, zero/full blocks, transfer spacing and ABI')


# Every combination of RAM/ROM kinds at the cached tile's boundaries, plus
# adversarial/random transitions across the unrolled and looping portions.
import random
class ScanlineComplete(Exception):pass
rng=random.Random(31440)
patterns=[[4]*32,[0]*32,[i%8 for i in range(32)]]
for mask in range(16):
    row=[4]*32
    for bit,col in enumerate((0,13,14,15)):row[col]=1 if mask&(1<<bit) else 6
    patterns.append(row)
patterns += [[rng.randrange(8) for _ in range(32)] for _ in range(200)]
render_reads=[]
render_polls=[]
for variant in range(6):
 for row in patterns:
    head,tail=((0,0),(RING_BYTES-1,10),(0,1))[variant%3]
    has_data=variant<3
    cpu=AVR(2,[0xa6] if has_data else [],head,tail,tail_slot=variant%2)
    def pair(reg,value):cpu.r[reg:reg+2]=[value&255,value>>8]
    # Execute the real per-frame register initialization for both tail slots.
    def stop_frame(cpu,pc):
        if pc==symbols['radio_render_frame_registers_ready']:raise ScanlineComplete
    cpu.hook=stop_frame
    try:cpu.run('radio_render_frame_registers')
    except ScanlineComplete:pass
    assert cpu.cycles==14
    assert cpu.r[12]|cpu.r[13]<<8==symbols['radio_rx_buf']+tail
    assert cpu.r[14]==64
    pair(2,0x2000);pair(4,0x800);pair(6,0x2100)
    for tile in range(8):
        pixels=bytes((tile*29+i*17)&255 for i in range(8))
        memory=cpu.mem if tile<4 else cpu.flash
        address=(0x800 if tile<4 else 0x2000)+tile*64
        memory[address:address+8]=pixels
    cpu.mem[0x1000:0x1020]=bytes(row);pair(28,0x1001)
    cpu.r[16:18]=[123,234];cpu.r[21]=row[0];cpu.mem[0x4b]=177
    expected=[(tile*29+i*17)&255 for tile in row for i in range(8)]
    cache=symbols['radio_center_pixels'];cpu.cycles=0
    def stop_pixels(cpu,pc):
        if pc==symbols['radio_center_ready']:
            assert cpu.cycles==54
            assert cpu.mem[cache:cache+8]==bytes(expected[112:120])
            assert cpu.r[16:18]==[123,234], 'Cache clobbered timer preload'
        if len(cpu.pixel_writes)==256:raise ScanlineComplete
    cpu.hook=stop_pixels
    try:cpu.run('radio_center_cache')
    except ScanlineComplete:pass
    assert [v for _,v in cpu.pixel_writes]==expected, row
    intervals=[b[0]-a[0] for a,b in zip(cpu.pixel_writes,cpu.pixel_writes[1:])]
    assert intervals==[5 if i%2==0 else 6 for i in range(255)], (row,intervals)
    assert len(cpu.pcm_writes)==1 and cpu.pcm_writes[0][1]==177
    assert cpu.pixel_writes[112][0]<cpu.pcm_writes[0][0]<cpu.pixel_writes[113][0]
    if has_data:
        # update_sound's RET to cache: 9 cycles in hsync_pulse (incl RET).
        render_reads.append(201+9+cpu.reads[0])
        render_polls.append(201+9+cpu.polls[0])
    assert len(cpu.reads)==int(has_data)
    cpu.cycles=0
    def stop_publish(cpu,pc):
        if pc==symbols['radio_render_rx_publish_end']:raise ScanlineComplete
    cpu.hook=stop_publish
    try:cpu.run('radio_render_rx_publish')
    except ScanlineComplete:pass
    assert cpu.cycles==27,(variant,cpu.cycles)
    full=(head+1)%RING_BYTES==tail
    assert cpu.word('radio_rx_head')==symbols['radio_rx_buf']+(head if full or not has_data else (head+1)%RING_BYTES)
    assert bool(cpu.r[25]&1)==(has_data and full)
    assert cpu.r[26]|cpu.r[27]<<8==0x2100
    if has_data:assert cpu.mem[symbols['radio_rx_buf']+head]==0xa6
print('PASS: 1314 linked scanlines, all ROM/RAM boundaries, exact 6/5 cadence, PCM, RX, wrap/full/empty and 27-cycle publication')

# Vertical-sync half-lines keep PCM and the sync edge at their existing
# positions; the added receive work starts after the short pulse rises.
for entry,stop,edge in [('sync_pre_eq_no_sound_update','sync_end',[66]),
                        ('sync_post_eq_no_sound_update','sync_pre_eq_cont',[66]),
                        ('radio_eq_extra','sync_eq_skip',[])]:
 for data in ([],[0xa6],[0xa6,0xb7]):
    cpu=AVR(2,data,0,0);cpu.mem[0x4b]=177
    def finish(cpu,pc):
        if pc==symbols[stop]:raise ScanlineComplete
    cpu.hook=finish
    try:cpu.run(entry)
    except ScanlineComplete:pass
    assert cpu.edges==edge,(entry,cpu.edges)
    assert len(cpu.reads)==len(data) and cpu.mem[0xb3]==177
    assert cpu.cycles<=196
print('PASS: every extra vertical-sync half-line receives UART after its fixed PCM/sync edge')

# Execute the actual first-render entry, with interrupts still off. It must
# receive inline in the long alignment wait; a blank-line IRQ cannot fire here.
entry_cpu=AVR(2,list(range(10)),0,0)
entry_cpu.mem[symbols['first_render_line']]=40
entry_cpu.mem[symbols['render_lines_count']]=168
entry_cpu.mem[symbols['sync_pulse']]=212
starts=[]
def stop_entry(c,pc):
    if pc==symbols['update_sound']:starts.append(c.cycles)
    if pc==symbols['radio_center_ready']:raise ScanlineComplete
entry_cpu.hook=stop_entry
try:entry_cpu.run('sync_hsync')
except ScanlineComplete:pass
assert len(entry_cpu.polls)==5,entry_cpu.polls
assert starts[1]-starts[0]==1820 and entry_cpu.edges[1]-entry_cpu.edges[0]==1820
entry_mid=entry_cpu.polls[2]-starts[0]
assert 900<=entry_mid<=1000,entry_mid
print(f'PASS: real first-render entry receives inline at {entry_mid} cycles, fixed PCM and 1820-cycle sync interval')

# Worst-case continuous 8N1 at the faster ESP 80 MHz integer divider.
# RX completes at UDR read, not at the earlier status snapshot. Sweep every
# wire phase with conservative two-byte FIFO, including all-blank lines.
probe=AVR(2,[1,2],0,0);probe.run('update_sound')
blank=AVR(2,[3],0,0);blank.run('radio_audio_mid_irq')
assert len(set(render_reads))==1,set(render_reads)
# Mid compare 957, + vector/dispatch 11 (ordinary IRQ latency conservatively +4).
for mid in (render_polls[0],957+11+blank.polls[0],957+15+blank.polls[0]):
 for byte_cycles in (959,640,637):
    peak=0
    for offset in range(byte_cycles):
        fifo=backlog=0
        events=[(line*1820+p,1) for line in range(200) for p in [*probe.polls,mid]]
        events += [(t,0) for t in range(offset,200*1820,byte_cycles)]
        for _,kind in sorted(events):
            if kind==0:
                fifo+=1
                assert fifo<=2,(mid,byte_cycles,offset,fifo)
            elif fifo:
                fifo-=1;backlog+=1
                assert backlog<=RING_BYTES-1
        peak=max(peak,backlog)
    print(f'PASS: third RX at {mid}, all {byte_cycles} wire phases, peak backlog {peak}/{RING_BYTES-1}')

# Sweep the transition between ordinary and alternating short/long EQ
# half-lines as well; two consecutive hblank reads alone would be too close
# together to receive a continuous 447443-baud wire over vertical sync.
eq=AVR(1,[1,2],0,0);eq.run('update_sound')
long_eq=AVR(4,[1,2],0,0);long_eq.run('update_sound')
extra=[]
for entry,stop in [('sync_pre_eq_no_sound_update','sync_end'),('radio_eq_extra','sync_eq_skip')]:
    c=AVR(2,[1,2],0,0)
    def finish(c,pc):
        if pc==symbols[stop]:raise ScanlineComplete
    c.hook=finish
    try:c.run(entry)
    except ScanlineComplete:pass
    extra.append(c.polls)
for start_half in (0,1):
 events=[];t=0
 for repeat in range(4):
    for line in range(253):
        mid=entry_mid if line==39 else render_polls[0] if 40<=line<208 else 957+15+blank.polls[0]
        events += [(t+p,1) for p in [*probe.polls,mid]];t+=1820
    for half in range(18):
        is_long=6<=half<12
        polls=(long_eq.polls if is_long else eq.polls) if half%2==start_half else extra[int(is_long)]
        events += [(t+p,1) for p in polls];t+=910
 for offset in range(637):
    fifo=0
    for _,kind in sorted(events+[(v,0) for v in range(offset,t,637)]):
        if kind==0:
            fifo+=1;assert fifo<=2,(start_half,offset,fifo)
        elif fifo:fifo-=1
print('PASS: all 637 faster-wire phases across four complete video/sync schedules, conservative two-byte hardware FIFO')
