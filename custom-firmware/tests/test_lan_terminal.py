#!/usr/bin/env python3
"""Exercise actual firmware HTTP/UART code against physical-wire queues.
The simulated AT consumer cannot see input until the UART packet is echoed.
No real device, account or public server is used.
"""
import ctypes,gzip,json,os,pathlib,socket,subprocess,sys,tempfile,threading,time,urllib.request,urllib.error
ROOT=pathlib.Path(__file__).resolve().parents[1]
def run(mode):
 with tempfile.TemporaryDirectory() as folder:
  lib=pathlib.Path(folder)/'lan.so'
  subprocess.run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-shared','-fPIC','-pthread','-I'+str(ROOT/'tests/lan_fake'),'-I'+str(ROOT.parent/'uzenet-common'),str(ROOT/'tests/lan_terminal_host.c'),'-o',str(lib)],check=True)
  c=ctypes.CDLL(str(lib));assert c.start_terminal()==0
  enabled=False;approve=False;stopped=False
  def pump():
   while not stopped:
    if enabled:c.pump_echo(int(approve))
    time.sleep(.001)
  thread=threading.Thread(target=pump,daemon=True);thread.start();enabled=True
  time.sleep(.3)
  base='http://127.0.0.1:8077'
  def request(path,body=None,seq=0,headers=None):
   h={} if body is None else {'Content-Type':'application/octet-stream','X-Seq':str(seq)}
   h.update(headers or {})
   try:
    with urllib.request.urlopen(urllib.request.Request(base+path,data=body,headers=h),timeout=6) as r:
     data=r.read()
     return r.status,dict(r.headers),gzip.decompress(data) if r.headers.get('Content-Encoding')=='gzip' else data
   except urllib.error.HTTPError as e:
    # A rejected oversized request may close with unread body bytes, causing a
    # TCP reset after its HTTP status/headers have already arrived.
    try: data=e.read()
    except OSError: data=b''
    return e.code,dict(e.headers),data
   except (urllib.error.URLError,OSError):return 0,{},b'Listener closed'
  try:
   assert request('/')[2].startswith(b'<!doctype html>')
   assert request('/state')[2]==b'pending'
   assert request('/tx',b'AT\r\n',1)[0]==403
   assert c.captured_bytes()==0
   approve=True;time.sleep(.05);assert request('/state')[2]==b'ready'
   if mode=='browser':
    subprocess.run(['node',str(ROOT/'tests/test_lan_terminal_browser.cjs'),base,str(folder)],check=True,timeout=45)
    print('PASS: real browser line/raw input, binary file and received-byte download through UART bridge');return
   if mode=='corrupt':
    c.corrupt_next_input();response=request('/tx',b'AT\r\n',1)
    assert response[0]==504 and c.captured_bytes()==0
    time.sleep(.03);assert not c.terminal_active()
    print('PASS: corrupted literal UART input is rejected before any AT bytes are admitted');return
   if mode=='overflow':
    sent=0
    seq=1;deadline=time.time()+6
    while seq<100 and time.time()<deadline:
     response=request('/tx',b'Z'*32,seq)
     if response[0]==429:time.sleep(.005);continue
     if response[0]!=200:break
     sent+=32;seq+=1
    time.sleep(.1)
    assert not c.terminal_active() and c.output_bytes()<=1024
    print('PASS: slow reader fills only the bounded output ring, then ends explicitly without buffer overflow');return
   if mode=='wrap':
    c.sequence_near_wrap()
    for seq in (65535,0,1):
     response=request('/tx',b'W',seq)
     for _ in range(100):
      if response[0]!=429:break
      time.sleep(.005);response=request('/tx',b'W',seq)
     assert response[0]==200,response
    print('PASS: sequence wrap preserves UART delivery and duplicate protection');return
   if mode=='expiry':
    c.expire_terminal();time.sleep(.03)
    assert not c.terminal_active();assert request('/tx',b'AT\r\n',1)[0]!=200
    print('PASS: fixed LAN session expiry closes listener and refuses commands');return
   enabled=False;time.sleep(.02)
   result=[]
   sender=threading.Thread(target=lambda:result.append(request('/tx',b'AT\r\n',1)),daemon=True);sender.start();time.sleep(.15)
   assert sender.is_alive() and c.captured_bytes()==0,'AT input bypassed physical UART echo'
   if mode=='noecho':
    sender.join(5);assert result[0][0]==504 and c.captured_bytes()==0
    enabled=True;time.sleep(.03);assert not c.terminal_active()
    print('PASS: missing AVR UART echo fails closed without executing input');return
   enabled=True;sender.join(4);assert result[0][0]==200
   deadline=time.time()+2
   while c.captured_bytes()<4 and time.time()<deadline:time.sleep(.01)
   assert c.captured_bytes()==4
   assert request('/tx',b'AT\r\n',1)[0]==200;time.sleep(.03);assert c.captured_bytes()==4
   assert request('/tx',b'CHANGED',1)[0]==409
   assert request('/tx',b'OUT OF ORDER',3)[0]==409
   assert request('/tx',b'x'*33,2)[0]==413
   assert request('/tx',b'x',2,{'Origin':'http://attacker.invalid'})[0]==403
   assert request('/tx',b'x',2,{'Content-Type':'text/plain'})[0]==400
   with socket.create_connection(('127.0.0.1',8077)) as sock:
    sock.sendall(b'GET /state HTTP/1.1\r\nHost: attacker.invalid:8077\r\n\r\n');assert b'403' in sock.recv(512)
   received=bytearray();cursor=0
   def drain():
    nonlocal cursor
    status,h,b=request('/rx?ack='+str(cursor));assert status==200;received.extend(b);cursor=int(h['X-Next'])
   drain();assert received==b'AT\r\n'
   # Repeating the old cursor replays bytes until acknowledged; no silent loss.
   assert request('/rx?ack=0')[2]==b'AT\r\n'
   fragment=b'F\x00~}'
   with socket.create_connection(('127.0.0.1',8077)) as sock:
    wire=b'POST /tx HTTP/1.1\r\nHost: 127.0.0.1:8077\r\nContent-Type: application/octet-stream\r\nX-Seq: 2\r\nContent-Length: 4\r\n\r\n'+fragment
    for byte in wire:sock.sendall(bytes([byte]));time.sleep(.0001)
    assert b'200' in sock.recv(512)
   seq=3;payload=bytes(range(256))*3
   for i in range(0,len(payload),32):
    reply=request('/tx',payload[i:i+32],seq)
    for _ in range(100):
     if reply[0]!=429:break
     drain();time.sleep(.005);reply=request('/tx',payload[i:i+32],seq)
    assert reply[0]==200,(seq,reply);seq+=1;drain()
   deadline=time.time()+3
   while len(received)<len(payload)+4+len(fragment) and time.time()<deadline:drain();time.sleep(.005)
   assert bytes(received)==b'AT\r\n'+fragment+payload
   captured=(ctypes.c_ubyte*65536)();n=c.copy_capture(captured,len(captured));assert bytes(captured[:n])==bytes(received)
   assert request('/rx?ack=999999')[0]==409
   assert request('/end',b'')[0]==200;time.sleep(.03);assert not c.terminal_active() and c.late_input_blocked()
   print('PASS: physical UART input/output, all byte values, HTTP fragmentation, local approval, exact retries, cursor replay, bounded input, origin/Host checks and End')
  finally:stopped=True;c.end_terminal();c.pump_echo(0);thread.join(1)
if __name__=='__main__':
 if len(sys.argv)>1:run(sys.argv[1])
 else:
  for mode in ('normal','noecho','corrupt','expiry','wrap','overflow','browser'):subprocess.run([sys.executable,__file__,mode],check=True)
