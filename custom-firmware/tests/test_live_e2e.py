"""Persistent Room integration: real TLS, UDP and firmware UART commands."""
import ctypes as C
import os,socket,struct,subprocess,tempfile,time
from pathlib import Path
from test_relay_e2e import cert,read_record
from uv3_wire import PACKET_MAX,wire
import ssl
R=Path(__file__).resolve().parents[1]

def main():
 with tempfile.TemporaryDirectory(prefix='live-room-') as directory:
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
     tags[i]=0
     cfg=b'ZOMBLIVE'+struct.pack('<II',123,456)+bytes([1,4,34]);request=buf(25)
     assert lib.probe_begin(i,cfg,struct.pack('<I',i+1),now,request)
     s=connect(i);tls.append(s);s.sendall(request.raw);ticket=read_record(s,b'UNCT',68)
     assert ticket[4:6]==bytes([11,0]) and ticket[23]==1<<i
     assert lib.probe_ticket(i,ticket,now);lib.probe_game_reset(i)
     u=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);u.connect(('127.0.0.1',port));u.setblocking(False);udp.append(u)
     return ticket
    def pump(count=50):
     nonlocal now
     for _ in range(count):
      now+=5
      for i,u in enumerate(udp):
       if u is None:continue
       for _ in range(16):
        try:p=u.recv(PACKET_MAX)
        except BlockingIOError:break
        lib.probe_receive(i,p,len(p),now)
       lib.probe_tick(i,now)
       p=buf(PACKET_MAX);n=lib.probe_next(i,now,p)
       if n:u.send(wire(p,n))
       dst=buf(6);n=lib.probe_oob_next(i,now,p,dst)
       if n:u.send(wire(p,n))
       assert lib.probe_state(i)!=5,(i,lib.probe_error(i))
      time.sleep(.001)
    def cmd(i,op,args=b''):
     tags[i]=(tags[i]+1)&255;reply=buf(26);p=bytes([tags[i],op])+args
     n=lib.probe_command(i,48,p,len(p),now,reply);assert n and reply.raw[0]==177
     assert not(reply.raw[2]&16),(i,op,list(reply.raw[:n]))
     return reply.raw[:n]
    def roster(i,action=0,epoch=0):
     for _ in range(100):
      v=cmd(i,24,bytes([action,epoch&255,epoch>>8]))
      if v[2]&128:return v[3:]
      pump(10)
     raise AssertionError(('roster timeout',i,action))
    def live(i,packet=None):
     v=cmd(i,34,b'' if packet is None else bytes([8])+struct.pack('<I',packet))
     assert len(v) in (9,15),list(v)
     return v
    def send(i,value):
     assert live(i,value)[2]&128
     pump(80)
    first=join(0);pump(150);assert cmd(0,2)[3:5]==bytes([1,1])
    v=live(0);assert v[3:7]==bytes([1,1,0,0]),list(v)
    # An outdated membership epoch must not make a Start press fail.
    cmd(0,24,bytes([1,0,0]));pump(100)
    assert live(0)[6]==1
    send(0,123)
    late=join(1);assert late[10:18]==first[10:18];pump(150)
    assert cmd(1,2)[3:5]==bytes([2,3])
    assert live(1)[4:7]==bytes([3,0,1])
    send(0,456);v=live(1);assert v[9:11]==bytes([0,8]) and v[11:15]==struct.pack('<I',456),list(v)
    for i in (2,3):
     join(i);pump(100);assert cmd(i,2)[2]&128
    assert live(3)[4:7]==bytes([15,0,1])
    # Latest value wins without waiting for any receiver to poll UART.
    for value in (1001,1002,1003):send(2,value)
    v=live(1);assert v[9:11]==bytes([2,8]) and v[11:15]==struct.pack('<I',1003),list(v)
    # Releasing the original player's lease migrates pickup ownership.
    tls[0].sendall(bytes([0x7a]));pump(50);tls[0].close();udp[0].close();udp[0]=None;pump(200)
    assert live(1)[4:7]==bytes([14,1,1])
    send(3,777);v=live(2);assert v[9:11]==bytes([3,8]) and v[11:15]==struct.pack('<I',777),list(v)
    # Slot zero can return, but must not steal ownership from the survivor.
    old_udp=udp;old_tls=tls
    rejoin=join(0);u=udp.pop();s=tls.pop();udp[0]=u;tls[0]=s;pump(150)
    assert rejoin[10:18]==first[10:18] and cmd(0,2)[2]&128
    assert live(0)[4:7]==bytes([15,1,1])
    send(0,888);v=live(3);assert v[9:11]==bytes([0,8]) and v[11:15]==struct.pack('<I',888),list(v)
    print('PASS live Room: solo wait/start, start epoch race, three late joins, latest-state coalescing, host leave/migration, slot reuse, sticky host, continued traffic')
   finally:
    for s in tls+udp:
     if s is not None:s.close()
    proc.terminate();proc.wait(timeout=5)
if __name__=='__main__':main()
