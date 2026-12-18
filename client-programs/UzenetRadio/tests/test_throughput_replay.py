#!/usr/bin/env python3
"""Replay identical CRC-checked audio over real emulated UART, without TLS.

Build with RADIO_EXTRA_CFLAGS=-DRADIO_THROUGHPUT_BENCH=1. The explicit local
TCP serial bridge serializes queued input at the AVR baud; pausing between
frame groups makes burst contents deterministic. No private identity or live
hardware is used. Static UI keeps identical video rendering/interrupt timing.
"""
import argparse,binascii,hashlib,json,os,socket,struct,subprocess,sys,time
from pathlib import Path

root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('emulator',type=Path);p.add_argument('emulator_source',type=Path)
p.add_argument('--rom',type=Path,default=root/'default/UN_RADIO.UZE')
p.add_argument('--elf',type=Path,default=root/'default/UzenetRadio.elf')
p.add_argument('--output',type=Path,required=True)
p.add_argument('--depths',default='1,4');p.add_argument('--groups',default='1,30')
p.add_argument('--frames',type=int,default=180);p.add_argument('--ui',default='normal,static')
p.add_argument('--sample-percent',type=int,default=100,help='Input sample rate relative to native playback; tests encoded reserve refill headroom')
p.add_argument('--verify-rejections',action='store_true')
p.add_argument('--verify-frame-guard',action='store_true')
a=p.parse_args();assert 50<=a.sample_percent<=200;a.output.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(a.emulator_source.resolve()/'tools'))
from cuzebox_api import CUzeBoxApi
symbols={}
for line in subprocess.check_output(['avr-nm',str(a.elf)],text=True).splitlines():
 f=line.split()
 if len(f)==3:symbols[f[2]]=int(f[0],16)&65535
assert all(n in symbols for n in ('radio_bench_ready','radio_bench_static_ui','radio_probe'))
def free_port():
 with socket.socket() as s:s.bind(('127.0.0.1',0));return s.getsockname()[1]
def packet(samples,bits,number):
 # Deterministic independent packet-local states; exercise ordinary and
 # inline32band packets while preserving identical PCM sample counts.
 data=bytes([65,samples,0x40|bits,128,16])+bytes([0xa5])*((samples*bits+7)//8)
 data+=binascii.crc_hqx(data,0xffff).to_bytes(2,'little')
 if number%6==0:data=b'Y'+bytes([0x37,0x59,0x7b,0x9d]*4)+data
 return bytes([0xf1,len(data)])+data
results=[]
for bits in map(int,a.depths.split(',')):
 for group in map(int,a.groups.split(',')):
  for ui in a.ui.split(','):
   out=a.output/f'{bits}bit-group{group}-{ui}';out.mkdir(exist_ok=False)
   api=None;proc=None;conn=None;server=socket.socket();server.bind(('127.0.0.1',0));server.listen();server.settimeout(15)
   cfg=out/'config.cfg';cfg.write_text('ResidentBootloader=0\nSpiRamPagesMode=3\nRenderPath=3\n'
       f'SerialRoute="5"\nEspEmulationModel="0"\nUartProfile="1"\nBaud="447443"\nTcpSerialHost="127.0.0.1"\n'
       f'TcpSerialPort="{server.getsockname()[1]}"\nTcpSerialMode="0"\nTcpSerialAutoReconnect="0"\n')
   log=(out/'emulator.log').open('w');samples=packets=wire_bytes=0;observations=[]
   try:
    port=free_port();proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(cfg.resolve()),'--api-port',str(port),str(a.rom.resolve())],cwd=out,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
    api=CUzeBoxApi(port=port);api.wait_ready(20)
    def read(name,n=1):return bytes(api.command(f'READ_MEM SRAM {symbols[name]} {n}')['values'])
    def value(name,n=1):return int.from_bytes(read(name,n),'little')
    def put(name,v,n=1):api.command(f'WRITE_MEM SRAM {symbols[name]} '+' '.join(map(str,v.to_bytes(n,'little'))))
    def run(frames):
     # Service the host endpoint between every video frame. A single large
     # RUN_FRAMES can outpace host socket polling and empty the emulator's
     # 4K endpoint queue, manufacturing an unrelated host-delivery bottleneck.
     for _ in range(frames):
      response=api.command('RUN_FRAMES 1');assert response.get('ok'),response
      api.wait_run_complete(15)
    api.command(f'BREAK SET {symbols["main"]//2}');api.command('RESUME')
    deadline=time.monotonic()+10
    while not api.command('GET_STATE')['paused']:
     assert time.monotonic()<deadline;time.sleep(.01)
    api.command('BREAK CLEAR ALL')
    # Drawing the initial UI itself pumps UART, so use the explicit end of
    # initialization marker rather than the first pump call.
    api.command(f'BREAK SET {symbols["radio_throughput_ready"]//2}');api.command('RESUME')
    deadline=time.monotonic()+15
    while not api.command('GET_STATE')['paused']:
     assert time.monotonic()<deadline;time.sleep(.01)
    assert value('radio_bench_ready')==1
    api.command('BREAK CLEAR ALL');put('radio_bench_static_ui',int(ui=='static'))
    api.command('SERIAL_SET TCP_HOST 127.0.0.1')
    api.command(f'SERIAL_SET TCP_PORT {server.getsockname()[1]}')
    api.command('SERIAL_SET TCP_MODE 0');api.command('SERIAL_SET ROUTE 5')
    run(2)
    conn,_=server.accept();conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
    start=api.command('GET_STATE')['frame']
    short_start=value('radio_bench_short_fields',2) if 'radio_bench_short_fields' in symbols else 0
    for frame in range(0,a.frames,group):
     frames=min(group,a.frames-frame);target=(frame+frames)*786*a.sample_percent//100;chunks=[]
     # Packet boundaries and payloads remain identical at every release
     # cadence. Carry sub-packet sample credit to the following video frame.
     while samples<target:
      count=240
      if samples+count>target:break
      chunks.append(packet(count,bits,packets));packets+=1;samples+=count
     data=b''.join(chunks)
     if data:conn.sendall(data)
     wire_bytes+=len(data)
     run(frames)
     observations.append(dict(frame=api.command('GET_STATE')['frame'],received=value('audio_received_total',4),buffer=value('jitter_count',4),drops=value('packet_drops',2),faults=value('radio_rx_faults')))
    run(3) # Drain the last frame group without supplying more test audio.
    transport=api.command('TCP_DIAG STATUS');(out/'transport.json').write_text(json.dumps(transport,indent=2)+'\n')
    assert transport['tcp_diag']['backend_to_avr']==wire_bytes,('Replay failed to deliver the complete wire stream',transport,wire_bytes)
    assert not transport['tcp_diag']['rx_queue'] and not transport['tcp_diag']['rx_pending']
    raw=read('radio_probe',26);v=struct.unpack('<8HIHHBB',raw)
    result=dict(sample_percent=a.sample_percent,bits=bits,group_frames=group,ui=ui,frames=a.frames,sent_samples=samples,sent_packets=packets,wire_bytes=wire_bytes,
      received_samples=value('audio_received_total',4),accepted_packets=v[6],rx_peak=v[5],processing_max_lines=v[7],processing_lines=v[8],
      first_fault_frame=v[9],first_fault_rx=v[10],first_fault_bits=v[11],first_fault_flags=v[12],
      drop_reasons=dict(zip(('format','capacity','crc','wrapper','credit'),v[:5])),
      drops=value('packet_drops',2),uart_faults=value('radio_rx_faults'),underruns=value('underruns',2),
      malformed=int.from_bytes(api.command(f'READ_MEM SRAM {symbols["radio_workspace"]+160} 2')['values'],'little'),
      missed_banks=value('audio_missed_banks',2),overlapped_refills=value('audio_overlapped_refills',2),
      final_buffer=value('jitter_count',4),wire_delivered=True,rom_sha256=hashlib.sha256(a.rom.read_bytes()).hexdigest(),hardware_tested=False)
    result['short_fields']=((value('radio_bench_short_fields',2)-short_start)&65535) if 'radio_bench_short_fields' in symbols else None
    (out/'result.json').write_text(json.dumps(result,indent=2)+'\n');(out/'observations.json').write_text(json.dumps(observations,indent=2)+'\n')
    results.append(result);(a.output/'results.json').write_text(json.dumps(results,indent=2)+'\n');print(json.dumps(result),flush=True)
    if a.verify_frame_guard:
     from collections import Counter
     baseline=value('radio_bench_short_fields',2)
     api.command('AUDIO_DEBUG ENABLE');api.command('AUDIO_DEBUG CLEAR')
     api.command('LOGIC_TRACE MASK 4');api.command('LOGIC_TRACE CLEAR');api.command('LOGIC_TRACE ENABLE')
     put('radio_bench_stall_frames',3);run(5)
     api.command('LOGIC_TRACE DISABLE');audio_info=api.command('AUDIO_DEBUG STATUS');audio=[]
     for seq in range(audio_info['first_seq'],audio_info['first_seq']+audio_info['count'],128):
      audio+=api.command(f'AUDIO_DEBUG READ {seq} 128')['events']
     gaps=Counter((b['cycle']-x['cycle'])&0xffffffff for x,b in zip(audio,audio[1:]))
     assert audio_info['event_total']==5*786,audio_info
     assert set(gaps)<=set(range(603,611)),gaps
     assert not value('radio_bench_stall_frames')
     short=(value('radio_bench_short_fields',2)-baseline)&65535
     assert 2<=short<=3,short
     info=api.command('LOGIC_TRACE STATUS');edges=[]
     for seq in range(info['first_seq'],info['first_seq']+info['count'],256):
      edges+=api.command(f'LOGIC_TRACE READ {seq} 256')['events']
     widths=Counter();periods=Counter();last=previous=None
     for event in edges:
      if event['type']!='SYNC':continue
      if not event['value']:
       last=event['abs_cycle']
       if previous is not None:periods[(last-previous)&0xffffffff]+=1
       previous=last
      elif last is not None:widths[(event['abs_cycle']-last)&0xffffffff]+=1;last=None
     assert set(widths)=={68,136,774},widths
     assert set(periods)=={910,1820},periods
     before=value('radio_bench_short_fields',2);run(3)
     assert value('radio_bench_short_fields',2)==before,'Full display did not recover'
     guard=dict(passed=True,forced_work_fields=3,short_fields=short,audio_samples=audio_info['event_total'],
                sample_gap_cycles=dict(gaps),sync_widths=dict(widths),sync_periods=dict(periods),full_height_recovered=True)
     (out/'frame-guard-validation.json').write_text(json.dumps(guard,indent=2)+'\n');print(json.dumps(guard),flush=True)
    if a.verify_rejections:
     assert not result['malformed'] and not result['drops'],'Use a clean replay for rejection injection'
     api.command(f'BREAK SET {symbols["pump_uart"]//2}');api.command('RESUME')
     deadline=time.monotonic()+5
     while not api.command('GET_STATE')['paused']:
      assert time.monotonic()<deadline;time.sleep(.01)
     api.command('BREAK CLEAR ALL');put('paused',1);put('jitter_count',0,4)
     run(1)
     def reason_counts():return struct.unpack('<5H',read('radio_probe',10))
     def inject(data,reason):
      before=reason_counts();conn.sendall(data);run(2);after=reason_counts()
      assert [b-a for a,b in zip(before,after)]==[int(i==reason) for i in range(5)],(reason,before,after)
     invalid=bytearray(packet(240,4,1));invalid[4]=0x45
     inject(invalid,0)
     invalid=bytearray(packet(240,4,1));invalid[3]=0;inject(invalid,0)
     invalid=bytearray(packet(240,4,1));invalid[6]=0;inject(invalid,0)
     invalid=bytearray(packet(240,4,1));invalid[1]-=1;invalid.pop();inject(invalid,0)
     inject(b'\xf1\x01A',0)
     put('jitter_head',0,4);put('jitter_tail',127,4);inject(packet(240,4,1),1);put('jitter_tail',0,4)
     invalid=bytearray(packet(240,4,1));invalid[-3]^=1;inject(invalid,2)
     inject(b'\xf1\x01Y',3)
     credit=b'Z'+(123456).to_bytes(4,'little');credit+=binascii.crc_hqx(credit,0xffff).to_bytes(2,'little')
     inject(b'\xf1'+bytes([len(credit)])+credit,4)
     (out/'rejection-validation.json').write_text(json.dumps(dict(passed=True,counters=list(reason_counts()),kinds=list(result['drop_reasons'])),indent=2)+'\n')
   finally:
    if api:api.close()
    if conn:conn.close()
    server.close()
    if proc:
     proc.terminate()
     try:proc.wait(5)
     except subprocess.TimeoutExpired:proc.kill();proc.wait()
    log.close()
