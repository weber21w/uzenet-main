"""Local mutual-TLS Room plus real UDP paths for the two AVR game instances."""
import ctypes as C,json,os,socket,ssl,struct,subprocess,sys,tempfile,time
from pathlib import Path
class SocketPeer:
 def __init__(self,directory,firmware,direct=False):
  self.direct=direct;self.root=firmware;self.directory=directory
  sys.path.insert(0,str(firmware/'tests'))
  from test_relay_e2e import run,cert,read_record
  from uv3_wire import PACKET_MAX,address,wire
  self.packet_max,self.address,self.wire=PACKET_MAX,address,wire;self.read_record=read_record;self.temp=tempfile.TemporaryDirectory(prefix='mk-uzenet-');tmp=Path(self.temp.name)
  self.crt,key=cert(tmp,'localhost');self.devices=[cert(tmp,'mk'+str(i)) for i in range(2)]
  with socket.socket() as s:s.bind(('127.0.0.1',0));self.port=s.getsockname()[1]
  # OpenSSL 1.1 uses the older name for the same owned certificate reference.
  compat=tmp/'openssl_compat.h'
  compat.write_text('#include <openssl/ssl.h>\n#if OPENSSL_VERSION_NUMBER < 0x30000000L\n#define SSL_get1_peer_certificate SSL_get_peer_certificate\n#endif\n')
  run('cc','-D_GNU_SOURCE=','-include',compat,'-std=gnu11','-O2','-Wall','-Wextra','-Werror','-pthread',f'-DPORT={self.port}',f'-DUDP_PORT={self.port}',
      '-DUZENET_TEST_IDENTITY_UID=1','-DUZENET_TEST_IDENTITY_PERMISSIONS=96',f'-DCERT_FILE="{self.crt}"',f'-DKEY_FILE="{key}"',
      '-o',tmp/'room',firmware.parent/'uzenet-room/uzenet-room-server.c',firmware.parent/'uzenet-identity/uzenet-identity-client.c','-lssl','-lcrypto')
  run('cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared','-I'+str(firmware/'include'),'-I'+str(firmware/'tests'),
      *[firmware/'src'/('un_'+n+'.c') for n in ('wire','relay','client','direct','pace','oob','game','endpoint','services')],
      firmware/'tests/relay_crypto.c',Path(__file__).with_name('network_socket_fixture.c'),'-lcrypto','-o',tmp/'peer.so')
  self.lib=C.CDLL(str(tmp/'peer.so'));self.log=(directory/'room.log').open('w')
  self.server=subprocess.Popen([str(tmp/'room')],stdout=self.log,stderr=self.log,env={**os.environ,'UZENET_UN_RELAY_IPV4':'127.0.0.1'})
  self.controls=[None,None];self.sockets=[];self.offered=False;self.counts=dict(tls_tickets=0,direct_offers=0,relay_datagrams=0,peer_datagrams=0,received_datagrams=0)
  for _ in range(100):
   try:s=self.control(0);s.close();break
   except OSError:time.sleep(.03)
  else:raise RuntimeError('Room startup failed')
  for _ in range(2):
   s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);s.bind(('127.0.0.1',0));s.setblocking(False);self.sockets.append(s)
  self.epoch=time.monotonic();self.last_poll_ms=None;self.counts['longest_host_poll_gap_ms']=0
 def now(self):return 1000+int((time.monotonic()-self.epoch)*1000)
 def control(self,i):
  ctx=ssl.create_default_context(cafile=str(self.crt));ctx.check_hostname=False;ctx.load_cert_chain(*map(str,self.devices[i]))
  return ctx.wrap_socket(socket.create_connection(('127.0.0.1',self.port),timeout=2),server_hostname='localhost')
 def fixture_reset(self):self.lib.fixture_reset()
 def fixture_byte(self,i,b,now):self.lib.fixture_byte(i,b,self.now())
 def fixture_take(self,i):return self.lib.fixture_take(i)
 def send(self,i,p,n,dst):
  target=self.address(dst)
  self.sockets[i].sendto(self.wire(p,n),target)
  self.counts['relay_datagrams' if target==('127.0.0.1',self.port) else 'peer_datagrams']+=1
 def fixture_poll(self,unused):
  now=self.now();buf=C.create_string_buffer;lib=self.lib
  if self.last_poll_ms is not None:self.counts['longest_host_poll_gap_ms']=max(self.counts['longest_host_poll_gap_ms'],now-self.last_poll_ms)
  self.last_poll_ms=now
  for i in range(2):
   req=buf(25)
   if lib.fixture_request(i,req):
    s=self.control(i);self.controls[i]=s;s.sendall(req.raw);ticket=self.read_record(s,b'UNCT',68)
    assert ticket[4]==7 and ticket[5]==0 and lib.probe_ticket(i,ticket,now),('TLS ticket',i,ticket[4:6].hex())
    self.counts['tls_tickets']+=1
  if self.direct and not self.offered and all(lib.probe_state(i)==4 for i in range(2)):
   for i,s in enumerate(self.controls):
    s.sendall(bytes([0x7b,i^1]));offer=self.read_record(s,b'UNCP',68)
    assert offer[5]==0 and lib.probe_offer(i,offer,now);self.counts['direct_offers']+=1
   self.offered=True
  lib.fixture_poll(now)
  for i in range(2):
   p=buf(self.packet_max);dst=buf(6);length=lib.probe_next(i,now,p)
   if length:
    if self.direct:
     q=buf(self.packet_max);n=lib.probe_direct_input(i,i^1,p,now,q,dst)
     if n:self.send(i,q,n,dst.raw)
    self.send(i,p,length,socket.inet_aton('127.0.0.1')+struct.pack('<H',self.port))
   if self.direct:
    n=lib.probe_direct_next(i,i^1,now,p,dst)
    if n:self.send(i,p,n,dst.raw)
   for fn in (lib.probe_pacing_next,lib.probe_oob_next):
    n=fn(i,now,p,dst)
    if n:self.send(i,p,n,dst.raw)
   for _ in range(64):
    try:data,source=self.sockets[i].recvfrom(self.packet_max)
    except BlockingIOError:break
    self.counts['received_datagrams']+=1
    if source==('127.0.0.1',self.port):lib.probe_receive(i,data,len(data),now)
    else:lib.probe_direct_receive(i,data,len(data),socket.inet_aton(source[0])+struct.pack('<H',source[1]),now)
   assert lib.probe_state(i)!=5,('socket client failed',i,lib.probe_error(i))
  lib.fixture_poll(now)
 def close(self):
  for s in self.controls+self.sockets:
   if s:s.close()
  self.server.terminate();self.server.wait(timeout=5);self.log.close();self.temp.cleanup()
