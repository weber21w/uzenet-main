"""Real TLS/UDP: successive four-seat admission, snapshots and wide lockstep."""
import ctypes as C
import os,socket,struct,subprocess,tempfile,time,sys
from pathlib import Path
from test_relay_e2e import cert,read_record
import ssl
R=Path(__file__).resolve().parents[1]

def main():
 width=3
 assert 1<=width<=4
 with tempfile.TemporaryDirectory(prefix='ready-lockstep-') as directory:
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
  lib=C.CDLL(str(d/'module.so'));buf=C.create_string_buffer;tls=[];udp=[];tags=[0]*4;now=100;input_packets=0;dropped=0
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
     cfg=b'DOOM4NET'+struct.pack('<II',2,456)+bytes([1,4,16|width]);request=buf(25)
     assert lib.probe_begin(i,cfg,struct.pack('<I',i+1),now,request)
     s=connect(i);tls.append(s);s.sendall(request.raw);ticket=read_record(s,b'UNCT',68)
     assert ticket[4:6]==bytes([9,0]) and ticket[23]==1<<i
     assert lib.probe_ticket(i,ticket,now);lib.probe_game_reset(i);lib.probe_fixed_delay(i,2)
     u=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);u.connect(('127.0.0.1',port));u.setblocking(False);udp.append(u)
     return ticket
    def pump(count=50):
     nonlocal now,input_packets,dropped
     for _ in range(count):
      now+=5
      for i,u in enumerate(udp):
       for _ in range(16):
        try:p=u.recv(100)
        except BlockingIOError:break
        lib.probe_receive(i,p,len(p),now)
       lib.probe_tick(i,now)
       p=buf(72)
       if lib.probe_next(i,now,p):
        packet=p.raw[:40+(16 if p.raw[4] in (3,8,0x84,0x42) and width>2 else 8)*(1+(p.raw[23]>>6))]
        if p.raw[4] in (3,8):
         input_packets+=1
         if input_packets%7==0:dropped+=1;continue
        u.send(packet)
        if p.raw[4] in (3,8) and input_packets%11==0:u.send(packet)
       dst=buf(6)
       if lib.probe_pacing_next(i,now,p,dst):u.send(p.raw[:48])
       if lib.probe_oob_next(i,now,p,dst):u.send(p.raw[:40+(16 if p.raw[4] in (3,8,0x84,0x42) and width>2 else 8)*(1+(p.raw[23]>>6))])
       assert lib.probe_state(i)!=5,(i,lib.probe_error(i),[(lib.probe_active_mask(j),lib.probe_pace_mask(j),lib.probe_progress(j)) for j in range(len(udp))])
      time.sleep(.005)
    def cmd(i,op,args=b''):
     tags[i]=(tags[i]+1)&255;reply=buf(26);p=bytes([tags[i],op])+args
     n=lib.probe_command(i,48,p,len(p),now,reply);assert n and reply.raw[0]==177
     assert not(reply.raw[2]&16),(i,op,list(reply.raw[:n]))
     return reply.raw[:n]
    def ready(i):
     for _ in range(300):
      v=cmd(i,2)
      if v[2]&128:return v
      pump(2)
     raise AssertionError(('ready timeout',i))
    def play(count,frames=12):
     delayed=[bytes(count*width)]*2
     for frame in range(frames):
      wanted=bytes([(frame*17+i*43+b*71)&255 for i in range(count) for b in range(width)])
      delayed.append(wanted)
      done={}
      for attempt in range(500):
       for i in range(count):
        if i not in done:
         v=cmd(i,3,wanted[i*width:(i+1)*width])
         if v[2]&128:done[i]=v
       if len(done)==count:break
       pump(2)
      assert len(done)==count,('play timeout',count,frame,done)
      expected=delayed.pop(0)+bytes((4-count)*width)
      for v in done.values():assert v[3:]==expected,(count,frame,v,expected)
    first=join(0);pump(150)
    assert ready(0)[3:6]==bytes([1,1,3])
    play(1)
    for newcomer in range(1,4):
     ticket=join(newcomer);assert ticket[10:18]==first[10:18]
     pump(50);joining={};new_ready=False
     for attempt in range(500):
      for i in range(newcomer+1):
       if i==newcomer and not new_ready:
        v=cmd(i,2);new_ready=bool(v[2]&128)
        if not new_ready:continue
       if i not in joining:
        v=cmd(i,3,bytes(width))
        if v[2]==8:joining[i]=v
      if len(joining)==newcomer+1:break
      pump(2)
     assert len(joining)==newcomer+1,('admission timeout',newcomer,joining)
     mask=(1<<(newcomer+1))-1
     for i,v in joining.items():assert v[3:]==bytes([1 if i==0 else 2,mask]),v
     image=bytes((i*37+newcomer)&255 for i in range(1216))
     for offset in range(0,len(image),6):
      assert cmd(0,26,struct.pack('<H',offset)+image[offset:offset+6])[2]==128
     commit=b'\xff\xff'+struct.pack('<H',len(image))
     assert cmd(0,26,commit)[2]==0
     read=[bytearray() for _ in range(newcomer+1)]
     for attempt in range(3000):
      for i in range(1,newcomer+1):
       if len(read[i])<len(image):
        v=cmd(i,26,struct.pack('<H',len(read[i])))
        if v[2]&128:read[i].extend(v[3:])
      if all(bytes(x)==image for x in read[1:]):break
      pump(2)
     assert all(bytes(x)==image for x in read[1:]),('snapshot',newcomer,list(map(len,read)))
     committed=set()
     for attempt in range(500):
      for i in range(newcomer+1):
       if i not in committed and cmd(i,26,commit)[2]&128:committed.add(i)
      if len(committed)==newcomer+1:break
      pump(2)
     assert len(committed)==newcomer+1,('commit timeout',newcomer,committed)
     print("joined",newcomer, "masks", [(lib.probe_active_mask(j),lib.probe_pace_mask(j),lib.probe_progress(j)) for j in range(len(udp))],flush=True)
     play(newcomer+1)
    assert dropped>0
    print('PASS real TLS/UDP: solo CPU slots, three successive late joins, 1216-byte host snapshots to all peers, joint commit, four-player wide lockstep, packet loss and duplicates')
   finally:
    for s in tls+udp:s.close()
    proc.terminate();proc.wait(timeout=5)
if __name__=='__main__':main()
