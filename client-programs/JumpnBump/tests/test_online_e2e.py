"""Native arena + four actual game adapters + endpoint + real loopback TLS/UDP."""
import ctypes as C
import os,socket,struct,subprocess,tempfile,time,sys,shutil
from pathlib import Path
GAME=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(GAME.parents[1]/"custom-firmware/tests"))
from test_relay_e2e import cert,read_record
import ssl
R=GAME.parents[1]/"custom-firmware"

def main():
 with tempfile.TemporaryDirectory(prefix='jnb-lobby-') as directory:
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
    R/'tests/relay_crypto.c',GAME/'tests/jnb_online_endpoint.c','-lcrypto','-o',d/'module.so')
  build('cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fPIC','-shared',
    '-DJNB_NET_LIBRARY','-I'+str(GAME/'tests/stubs'),'-I'+str(GAME),
    '-I'+str(R/'client'),'-I'+str(R/'include'),GAME/'tests/net_harness.c',
    R/'client/un_minimal.c',R/'src/un_wire.c','-o',d/'game.so')
  # The server answers a player with an error if this is missing.
  build('make','-C',R.parent/'uzenet-jnb-arena','all')
  games=[]
  for i in range(4):
   shutil.copy(d/'game.so',d/f'game{i}.so');games.append(C.CDLL(str(d/f'game{i}.so')))
  lib=C.CDLL(str(d/'module.so'));lib.probe_server_tick.restype=C.c_uint32;buf=C.create_string_buffer;tls={};udp={};tags=[0]*4;now=100;controls=[0]*4;tickets={};server_ticks={};nonces=[0]*4
  def connect(i):
   ctx=ssl.create_default_context(cafile=str(servercert));ctx.check_hostname=False;ctx.load_cert_chain(*map(str,devices[i]))
   return ctx.wrap_socket(socket.create_connection(('127.0.0.1',port),timeout=2),server_hostname='localhost')
  with (d/'server.log').open('w') as log:
   proc=subprocess.Popen([str(d/'room')],stdout=log,stderr=log,env={**os.environ,'UZENET_UN_RELAY_IPV4':'127.0.0.1','UZENET_JNB_ENGINE':str(R.parent/'uzenet-jnb-arena/build/jnb-engine.so')})
   try:
    for _ in range(100):
     try:s=connect(3);s.close();break
     except OSError:time.sleep(.03)
    def join(i):
     cfg=b'JNBBOT01'+struct.pack('<I',76)+b'JB\x02\0'+bytes([1,4,33]);request=buf(25);nonces[i]+=1
     assert lib.probe_begin(i,cfg,struct.pack('<I',100*nonces[i]+i),now,request)
     s=connect(i);tls[i]=s;s.sendall(request.raw);ticket=read_record(s,b'UNCT',68)
     assert ticket[4:6]==bytes([8,0]) and ticket[23] in (1,2,4,8)
     assert lib.probe_ticket(i,ticket,now);lib.probe_game_reset(i)
     u=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);u.connect(('127.0.0.1',port));u.setblocking(False);udp[i]=u
     games[i].game_begin()
     tickets[i]=ticket;server_ticks[i]=0
     return ticket
    active=[]
    def pump(count=50):
     nonlocal now
     for _ in range(count):
      now+=5
      for i,u in list(udp.items()):
       for _ in range(16):
        try:p=u.recv(256)
        except BlockingIOError:break
        lib.probe_receive(i,p,len(p),now)
       server_ticks[i]=max(server_ticks[i],lib.probe_server_tick(i))
       lib.probe_tick(i,now)
       p=buf(256);dst=buf(6) # UV3_PACKET_MAX; both return the packet's length
       if n:=lib.probe_next(i,now,p):u.send(p.raw[:n])
       if n:=lib.probe_oob_next(i,now,p,dst):u.send(p.raw[:n])
       assert lib.probe_state(i)!=5,(i,lib.probe_error(i))
      for i in active:
       q=buf(26);game=games[i]
       game.game_service(now,controls[i])
       while n:=game.game_request(q):
        if q.raw[0]==0x31:
         lib.probe_snapshot(i,q.raw[1:n],n-1,now)
        else:
         assert q.raw[0]==0x30
         reply=buf(26);rn=lib.probe_command(i,48,q.raw[1:n],n-1,now,reply)
         assert rn,('missing reply',i,n)
         game.game_reply(reply,rn)
       reply=buf(26);rn=lib.probe_service(i,now,reply)
       if rn:game.game_reply(reply,rn)
       game.game_step()
       assert game.game_stage()!=4,('client failure',i,now,game.game_error())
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
    def until(predicate,label):
     for _ in range(300):
      pump(20)
      if predicate():return
     raise AssertionError(('timeout',label,[(g.game_stage(),g.game_mask(),g.game_epoch()) for g in games]))
    def stats(i,slot):
     out=buf(12);games[i].game_stats(slot,out);return out.raw
    def leave(i,graceful=True):
     active.remove(i)
     if graceful:
      tls[i].sendall(bytes([0x7a]));assert tls[i].recv(4)==b'UNCX'
     tls.pop(i).close();udp.pop(i).close()
    join(0);active.append(0)
    until(lambda:games[0].game_stage()==3 and server_ticks[0]>3,'native solo arena')
    until(lambda:all(stats(0,slot)[4:7]==b'KPH' for slot in range(4)), 'four KPH labels reach game HUD')
    match=tickets[0][10:18]
    for count in (2,3,4):
     slot=count-1;join(slot);active.append(slot)
     until(lambda:all(games[i].game_stage()==3 and games[i].game_mask()==(1<<count)-1
                      for i in active),f'{count} humans')
     assert all(tickets[i][10:18]==match for i in active)
     assert games[slot].game_local()==1<<slot
     assert stats(slot,slot)==b'000 KPH00000', ('fresh human stats',slot,stats(slot,slot))
     print('PASS',count,'humans; server occupies no player seat',flush=True)
    controls[0]=controls[1]=2
    before=[games[i].game_x(i) for i in (0,1)]
    until(lambda:all(games[i].game_x(i)!=before[i] for i in (0,1)), 'first and second seats receive server movement')
    controls[0]=controls[1]=0
    tick=server_ticks[1]
    leave(0)
    until(lambda:all(games[i].game_stage()==3 and games[i].game_mask()==14 for i in active), 'first player leaves; bot takes over')
    until(lambda:server_ticks[1]>tick+10, 'server continues without first player')
    join(0);active.append(0)
    until(lambda:all(games[i].game_stage()==3 and games[i].game_mask()==15 for i in active), 'new human takes bot seat zero')
    assert tickets[0][10:18]==match and games[0].game_local()==1
    assert stats(0,0)==b'000 KPH00000'
    print('PASS fresh score/KPH on bot takeover',flush=True)
    print('PASS first arrival can leave and return without host migration',flush=True)
    leave(2,False)
    until(lambda:all(games[i].game_mask()==11 for i in active), 'abrupt loss expires only its seat')
    print('PASS abrupt disconnect becomes a bot while other humans continue',flush=True)
    tick=max(server_ticks.values())
    for i in list(active):leave(i)
    time.sleep(.3)
    join(3);active.append(3)
    until(lambda:games[3].game_stage()==3 and server_ticks[3]>tick+10, 'empty persistent arena accepts later human')
    assert tickets[3][10:18]==match and games[3].game_local()==1
    print('PASS all humans leave; four bots continue; later arrival inherits same running arena',flush=True)

   finally:
    for s in list(tls.values())+list(udp.values()):s.close()
    proc.terminate();proc.wait(timeout=5)
if __name__=='__main__':main()
