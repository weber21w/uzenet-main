"""Real TLS/UDP Room, portable module, UART-v4 commands and late admission."""
import ctypes as C
import os,socket,struct,subprocess,tempfile,time
from pathlib import Path
import sys
sys.path.insert(0,str(Path(os.environ.get('UFO_FIRMWARE_DIR','/home/datastream/dev/uzenet-main/custom-firmware'))/'tests'))
from test_relay_e2e import cert,read_record
import ssl
R=Path(os.environ.get('UFO_FIRMWARE_DIR','/home/datastream/dev/uzenet-main/custom-firmware')).resolve()

def main():
 with tempfile.TemporaryDirectory(prefix='rcf1-lobby-') as directory:
  d=Path(directory);servercert,serverkey=cert(d,'localhost');devices=[cert(d,'lobby'+str(i)) for i in range(4)]
  with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
  def build(*args):
   subprocess.run(list(map(str,args)),check=True,stdout=subprocess.DEVNULL)
  ssl_compat=['-DSSL_get1_peer_certificate=SSL_get_peer_certificate'] if ssl.OPENSSL_VERSION_INFO<(3,) else []
  build('cc','-O2','-std=gnu11','-Wall','-Wextra','-Werror','-pthread',*ssl_compat,
    f'-DPORT={port}',f'-DUDP_PORT={port}','-DUZENET_TEST_IDENTITY_UID=1','-DUZENET_TEST_IDENTITY_PERMISSIONS=96',
    f'-DCERT_FILE="{servercert}"',f'-DKEY_FILE="{serverkey}"',R.parent/'uzenet-room/uzenet-room-server.c',
    R.parent/'uzenet-identity/uzenet-identity-client.c',R.parent/'uzenet-audit/native.c','-lssl','-lcrypto','-o',d/'room')
  build('cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fPIC','-shared','-I'+str(R/'include'),
    *[R/'src'/('un_'+name+'.c') for name in ('wire','relay','client','direct','pace','oob','game','endpoint','services')],
    R/'tests/relay_crypto.c',R/'tests/endpoint_harness.c','-lcrypto','-o',d/'module.so')
  lib=C.CDLL(str(d/'module.so'));buf=C.create_string_buffer;tls=[];udp=[];tags=[0]*4;now=100
  def connect(i):
   ctx=ssl.create_default_context(cafile=str(servercert));ctx.check_hostname=False;ctx.load_cert_chain(*map(str,devices[i]))
   return ctx.wrap_socket(socket.create_connection(('127.0.0.1',port),timeout=2),server_hostname='localhost')
  with (d/'server.log').open('w') as log:
   proc=subprocess.Popen([str(d/'room')],stdout=log,stderr=log,env={**os.environ,'UZENET_UN_RELAY_IPV4':'127.0.0.1'})
   try:
    for _ in range(100):
     try:s=connect(3);s.close();break
     except OSError:time.sleep(.03)
    def join(i):
     cfg=b'UFORACE2'+struct.pack('<II',123,456)+bytes([1,4,33]);request=buf(25)
     assert lib.probe_begin(i,cfg,struct.pack('<I',i+1),now,request)
     s=connect(i);tls.append(s);s.sendall(request.raw);ticket=read_record(s,b'UNCT',68)
     assert ticket[4:6]==bytes([8,0]) and ticket[23]==1<<i
     assert lib.probe_ticket(i,ticket,now);lib.probe_game_reset(i)
     u=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);u.connect(('127.0.0.1',port));u.setblocking(False);udp.append(u)
     return ticket
    def pump(count=50):
     nonlocal now
     for _ in range(count):
      now+=5
      for i,u in enumerate(udp):
       for _ in range(16):
        try:p=u.recv(100)
        except BlockingIOError:break
        lib.probe_receive(i,p,len(p),now)
       lib.probe_tick(i,now)
       p=buf(72)
       if lib.probe_next(i,now,p):u.send(p.raw[:48+8*(p.raw[23]>>6)])
       dst=buf(6)
       if lib.probe_oob_next(i,now,p,dst):u.send(p.raw[:48+8*(p.raw[23]>>6)])
       assert lib.probe_state(i)!=5,(i,lib.probe_error(i))
      time.sleep(.001)
    def cmd(i,op,args=b'',allow_error=False):
     tags[i]=(tags[i]+1)&255;reply=buf(26);p=bytes([tags[i],op])+args
     n=lib.probe_command(i,48,p,len(p),now,reply);assert n and reply.raw[0]==177
     assert allow_error or not(reply.raw[2]&16),(i,op,list(reply.raw[:n]))
     return reply.raw[:n]
    def roster(i,action=0,epoch=0):
     for _ in range(100):
      v=cmd(i,24,bytes([action,epoch&255,epoch>>8]))
      if v[2]&128:return v[3:]
      pump(10)
     raise AssertionError(('roster timeout',i,action))
    first=join(0);pump(150);assert cmd(0,2)[3:5]==bytes([1,1])
    v=roster(0,1,0);assert v[0]==1 and v[2]==1 and v[4:6]==b'\x01\x00'
    assert roster(0,2,1)[2]==2 # One human starts with three CPU slots.
    late=join(1);assert late[10:18]==first[10:18];pump(150)
    assert not(cmd(1,2)[2]&128)
    v=roster(0);assert v[:3]==bytes([1,2,2]) # No mid-race takeover.
    assert roster(0,3,1)[2]==0;pump(100)
    assert cmd(1,2)[3:5]==bytes([2,3])
    # A human takes over a car only in a new synchronized setup epoch.
    v=roster(0,1,1);assert v[0]==3 and v[2]==1 and v[4:6]==b'\x02\x00';pump(100)
    config=bytes([64,1,64,1,3,1,10,6,4,2])+bytes(4);cmd(0,25,config);pump(150)
    state=bytearray(14);state[0]=193;state[2:8]=bytes([2,1,3,17,90,0]);cmd(0,25,bytes(state));pump(150)
    received=[]
    for _ in range(20):
     v=cmd(1,25)
     if len(v)==21:received.append(v[7:21])
     pump(10)
    assert config in received and bytes(state) in received,received
    assert next(v for v in received if v[0]==193)[5:8]==bytes([17,90,0])
    v=roster(0,2,2);assert v[2]==1;pump(50)
    assert roster(1,2,2)[2]==2;pump(50)
    # Generic car bytes are opaque: preserve signed velocity and 0x7d/0x7e
    # values. Firmware authenticates ownership rather than decoding RCF1 cars.
    motion=bytes([1,0x7e,1,0x7d,0,0xff,0xfe,0x80,0xff,239,0x12,0x34,0x12,0])
    cmd(1,25,motion);received_motion=False
    for _ in range(100):
     pump(5);v=cmd(0,25)
     if len(v)==21 and v[7:]==motion:received_motion=True;break
    assert received_motion
    assert cmd(1,25,bytes([0])+motion[1:],allow_error=True)[2]&16
    assert cmd(0,25,motion,allow_error=True)[2]&16
    assert cmd(1,25,config,allow_error=True)[2]&16
    # Third console waits; one racer finishing does not open admission.
    join(2);pump(100);assert not(cmd(2,2)[2]&128)
    assert roster(1,3,2)[2]==2
    assert roster(0)[0]==3 and roster(0)[1]==4
    assert roster(0,3,2)[2]==0;pump(100);assert cmd(2,2)[3:5]==bytes([4,7])
    assert roster(0,1,2)[0:3]==bytes([7,0,1]);pump(50)
    assert roster(0,2,3)[2]==1
    assert roster(1,2,3)[2]==1
    assert roster(2,2,3)[2]==2
    join(3);pump(100);assert not(cmd(3,2)[2]&128)
    assert roster(0)[:3]==bytes([7,8,2])
    assert roster(2,3,3)[2]==2
    assert roster(0,3,3)[2]==2
    assert roster(1,3,3)[2]==0;pump(100)
    assert cmd(3,2)[3:5]==bytes([8,15])
    print('PASS UFORACE2 generic profile 8, no firmware registration or admission gate; real TLS/UDP: solo start, four-car capacity, pending late joins, all-racer finish gate, setup barrier, new epochs, opaque car bytes, authenticated ownership and inherited configuration/points')
   finally:
    for s in tls+udp:s.close()
    proc.terminate();proc.wait(timeout=5)
if __name__=='__main__':main()
