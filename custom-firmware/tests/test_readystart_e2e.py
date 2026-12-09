"""Real TLS/UDP ready lobby: names, unanimous readiness and variable-human lockstep."""
import ctypes as C
import os,socket,struct,subprocess,tempfile,time,sys
from pathlib import Path
from test_relay_e2e import cert,read_record
import ssl
R=Path(__file__).resolve().parents[1]

def main():
 width=int(sys.argv[2]) if len(sys.argv)>2 else 1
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
     cfg=b'MBREADY0'+struct.pack('<II',3,456)+bytes([1,4,48|width]);request=buf(25)
     assert lib.probe_begin(i,cfg,struct.pack('<I',i+1),now,request)
     s=connect(i);tls.append(s);s.sendall(request.raw);ticket=read_record(s,b'UNCT',68)
     assert ticket[4:6]==bytes([10,0]) and ticket[23]==1<<i
     assert lib.probe_ticket(i,ticket,now);lib.probe_game_reset(i)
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
    count=int(sys.argv[1]) if len(sys.argv)>1 else 2
    tickets=[]
    for i in range(count):
     tickets.append(join(i));pump(150)
     assert tickets[-1][10:18]==tickets[0][10:18]
     v=roster(i);assert v[0]==(1<<(i+1))-1 and v[2]==0 and v[3]==0
     assert v[6]==1<<i
     # Name metadata is usable before game START completes.
     name=cmd(i,17,bytes([i,0,13]));assert name[2]==128 and name[6:]==('PLAYER '+str(i+1)).encode(),name
     assert not(cmd(i,2)[2]&128)
     if i==0 and count>1:
      # A stale ready request after another player arrives must not start play.
      stale_epoch=int.from_bytes(v[4:6],'little')
    mask=(1<<count)-1
    if count>1:
     v=roster(0,2,stale_epoch);assert v[2]==0 and v[3]==0
    for i in range(count):
     v=roster(i);epoch=int.from_bytes(v[4:6],'little')
     v=roster(i,2,epoch)
     assert v[2]==(2 if i==count-1 else 0)
     if i<count-1:assert not(cmd(i,2)[2]&128)
    pump(150)
    for i in range(count):
     v=cmd(i,2);assert v[2]==128 and v[3:6]==bytes([1<<i,mask,width]),v
     for j in range(count):
      for attempt in range(200):
       v=cmd(i,17,bytes([j,0,13]))
       if v[2]==128:break
       pump(10)
      assert v[2]==128 and v[6:]==('PLAYER '+str(j+1)).encode(),v
    # Actual endpoint EXCHANGE uses only human-owned inputs. CPU seats stay neutral.
    for frame in range(80):
     wanted=bytes([(frame*17+i*43+b*71)&255 for i in range(count) for b in range(width)])
     done={}
     for i in range(count):
      v=cmd(i,3,wanted[i*width:(i+1)*width])
      if v[2]&128:done[i]=v
     for attempt in range(200):
      if len(done)==count:break
      pump(2)
      for i in range(count):
       if i not in done:
        v=cmd(i,3,wanted[i*width:(i+1)*width])
        if v[2]&128:done[i]=v
     assert len(done)==count,(frame,done)
     for v in done.values():assert v[3:]==wanted+bytes((4-count)*width),(frame,v,wanted)
    assert dropped>0
    print('PASS real TLS/UDP: %d humans, names before start, unanimous ready, stale-vote rejection, CPU slots, 80 lockstep frames with input loss/duplicates; %d bytes/player'%(count,width))
   finally:
    for s in tls+udp:s.close()
    proc.terminate();proc.wait(timeout=5)
if __name__=='__main__':main()
