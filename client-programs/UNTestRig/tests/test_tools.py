from pathlib import Path
import importlib.util,json,struct,tempfile,zlib
from unittest.mock import patch
ROOT=Path(__file__).resolve().parents[1]
def module(name):
    spec=importlib.util.spec_from_file_location(name,ROOT/'tools'/f'{name}.py');value=importlib.util.module_from_spec(spec);spec.loader.exec_module(value);return value
package=module('package');client=module('rigctl')
program=b'UZROMID1UNTEST00'+bytes(range(256))*20
header=bytearray(512);header[:8]=b'UZEBOX\1\0';struct.pack_into('<I',header,8,len(program));struct.pack_into('<I',header,0x14e,zlib.crc32(program))
image=package.package(bytes(header)+program)
assert len(image)==package.TOTAL==4319232
assert image[package.ACTIVE:]==b'\xff'*(len(image)-package.ACTIVE)
assert struct.unpack_from('<I',image,0x195)[0]==len(image)-61952
with tempfile.TemporaryDirectory() as temp:
    path=Path(temp)/'UN_TEST.UZE';path.write_bytes(image)
    assert client.active_image(path)==image[:61952]
    bad=bytearray(image);bad[600]^=1;path.write_bytes(bad)
    try: client.active_image(path)
    except ValueError: pass
    else: raise AssertionError('corrupt ROM accepted')
result=client.timing(dict(test=1,ticks=1000,min_ticks=10,max_ticks=20,samples=10,divisor=8,cpu_hz=28636363,bytes=20))
assert .27<result['tick_us']<.29 and result['min_us']<result['mean_us']
for url in ['https://host','http://user:password@host','http://host/other']:
    try: client.RigClient(url)
    except ValueError: pass
    else: raise AssertionError('invalid endpoint accepted')
class FakeSocket:
    def __init__(self): self.responses=[]
    def __enter__(self): return self
    def __exit__(self,*args): pass
    def setsockopt(self,*args): pass
    def bind(self,address):
        self.bound=address
        assert address==('',33333), 'ESP discovery replies target the configured port'
    def settimeout(self,*args): pass
    def sendto(self,data,target):
        assert target==('127.0.0.1',33333) and data.startswith(b'UNTESTRIG? ')
        record=dict(rig='UNTestRig',id='02:11:22:33:44:55',nonce='wrong',api=1,port=8080)
        self.responses.append((json.dumps(record).encode(),('127.0.0.1',33333)))
        record['nonce']=data.decode().split()[1]
        self.responses.append((json.dumps(record).encode(),('127.0.0.1',33333)))
    def recvfrom(self,count):
        if self.responses: return self.responses.pop(0)
        raise client.socket.timeout()
with patch.object(client.socket,'socket',lambda *args:FakeSocket()):
    found=client.discover(['127.0.0.1'],timeout=.03)
    assert len(found)==1 and found[0]['url']=='http://127.0.0.1:8080' and 'nonce' not in found[0]
print('PASS: fixed allocation, UZE/client CRC, tick conversion, discovery nonce validation and deduplication')

raw=bytearray(120);struct.pack_into('<6I',raw,0,0x1234,3,2,0x06000100,0x5678,100)
struct.pack_into('<6I',raw,48,1000,100,20,10,5000,115200)
raw[72:76]=bytes([193,6,1,7]);struct.pack_into('<4I',raw,76,2,3,201,20000)
struct.pack_into('<4I2H2B',raw,96,23,100,10,0,10,20,9,1)
d=client.decode_diagnostics(dict(version=1,mask=31,hex=raw.hex()))
assert d['wifi']['rssi_dbm']==-63 and d['timing']['baud']==115200 and d['faults']['mask']==9
for bad in [dict(version=2,mask=15,hex=raw.hex()),dict(version=1,mask=7,hex=raw.hex()),dict(version=1,mask=15,hex='00')]:
    try:client.decode_diagnostics(bad)
    except ValueError:pass
    else:raise AssertionError('bad diagnostics accepted')
r=client.timing(dict(test=7,ticks=10000,sample_ticks=1000,min_ticks=10,max_ticks=200,samples=10,divisor=8,cpu_hz=28636363,bytes=20))
assert 27<r['mean_us']<29
print('PASS: firmware page decoding, signed RSSI, fault counters, incomplete-report rejection and echo-only timing')

for job in (9,10):
    r=client.timing(dict(test=job,ticks=10000,sample_ticks=1000,min_ticks=10,max_ticks=200,samples=10,divisor=8,cpu_hz=28636363,bytes=20))
    assert abs(r['mean_us']-(1000*8/28636363*1_000_000/10))<1e-9
print('PASS: higher-baud echo timings exclude entry/exit overhead')

# Optional stage pages preserve the historical/fault records and reject truncation.
staged=raw+struct.pack('<12I',*range(1,13))
d=client.decode_diagnostics(dict(version=1,mask=127,hex=staged.hex()))
assert d['service_profile']['max_uart_us']==1 and d['service_profile']['active_samples']==12
assert d['service_profile']['min_active_heap8_bytes']==11 and 'faults' in d
assert 'service_profile' not in client.decode_diagnostics(dict(version=1,mask=15,hex=staged.hex()))
empty=raw+bytes(48)
assert client.decode_diagnostics(dict(version=1,mask=111,hex=empty.hex()))['service_profile']['min_active_heap8_bytes'] is None
for partial in [dict(version=1,mask=47,hex=staged.hex()),dict(version=1,mask=111,hex=raw.hex())]:
    try:client.decode_diagnostics(partial)
    except ValueError:pass
    else:raise AssertionError('incomplete stage pages accepted')
print('PASS: optional stage pages, heap validity, legacy/fault compatibility and truncation checks')
