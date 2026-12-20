from pathlib import Path
import struct,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from at_profile import decode,summary
h=bytearray(512);h[:8]=b'UNATREC1';h[10]=4
struct.pack_into('<H',h,14,6);struct.pack_into('<II',h,24,1000,4000)
struct.pack_into('<I',h,32,28636363);h[48:52]=b'AT\r\n';h[112:118]=b'\r\nOK\r\n'
struct.pack_into('<I',h,20,57600)
t=bytearray(512);struct.pack_into('<4I',t,0,0,100,200,300)
struct.pack_into('<6I',t,256,1200,1500,1800,2100,2400,2700)
r=decode(h,t);assert(r['rx_hex']=='0d0a4f4b0d0a' and 55<r['first_reply_us']<57)
assert r['baud']==57600
assert r['avr_ubrr']==61 and abs(r['avr_actual_baud']-28636363/496)<1e-6
assert abs(r['tx_observed_span_us']-1000*8e6/28636363)<1e-6
assert abs(r['tx_predicted_contiguous_us']-4*10*496*1e6/28636363)<1e-6
assert abs(r['first_rx_from_first_tx_us']-1200*8e6/28636363)<1e-6
assert(summary([r,r])['valid_samples']==2 and summary([r,r])['completion_us']['jitter']==0)
h[7]=ord('2');struct.pack_into('<H',h,16,1)
r=decode(h,t);assert r['capture_backend']=='avr_workspace' and r['tx_observation_count']==1 and r['tx_udr_write_ticks']==[0]
struct.pack_into('<H',h,14,65)
try:decode(h,t)
except ValueError:pass
else:raise AssertionError('workspace reply exceeding 64 bytes accepted')
struct.pack_into('<H',h,14,6)
for bad in (b'\xff'*512,bytes(512)):
    try:decode(h,bad)
    except ValueError:pass
    else:raise AssertionError('corrupt or empty timing trace accepted')
print('PASS AT profile decoder: exact bytes, latency/jitter, invalid timestamp rejection')
