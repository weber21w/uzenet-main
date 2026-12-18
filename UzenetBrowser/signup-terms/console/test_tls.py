"""Real enrollment TLS and API recipient consent using disposable fake bundles."""
from pathlib import Path
import importlib.util,os,socket,ssl,subprocess,threading
from unittest.mock import patch
from test_console import terms,Factory,ConsoleAgreement as NewAccounts,ROOT
from enroll_protocol import pack_success,unpack_response

case=NewAccounts();case.setUp()
try:
 root=case.root
 subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-keyout',str(root/'key.pem'),'-out',str(root/'cert.pem'),'-subj','/CN=localhost','-days','1'],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 settings={'UZENET_DB_PATH':str(root/'accounts.db'),'UZENET_DEVICE_PEPPER':'p'*40,'UZENET_SCRYPT_N':'1024','UZENET_ENROLL_BUNDLE_DIR':str(root),'UZENET_ENROLL_HOST':'127.0.0.1'}
 with patch.dict(os.environ,settings):
  spec=importlib.util.spec_from_file_location('fixture_enrollment',ROOT/'staged/api/uzenet-enroll-server.py');module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
 class Bundles(Factory):
  def __call__(self,name,recovery):
   result=super().__call__(name,recovery);(root/result[0]).write_bytes(pack_success(name,recovery,b'fixture-only-not-a-certificate'));return result[0],bytes([self.calls])*32
  def _path(self,name):return root/name
 f=Bundles();module.FACTORY=f;module.STORE=case.app.store
 context=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);context.load_cert_chain(root/'cert.pem',root/'key.pem')
 server=module.TLSServer(('127.0.0.1',0),module.Handler,context);thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
 try:
  code=case.invitation()
  def request(line):
   client=ssl.create_default_context(cafile=str(root/'cert.pem'))
   with socket.create_connection(server.server_address,timeout=3) as raw:
    with client.wrap_socket(raw,server_hostname='localhost') as wire:
     wire.sendall((line+'\n').encode());data=b''
     while chunk:=wire.recv(8192):data+=chunk
     return data
  def enroll(suffix=""):return request('UZENROLL2 '+code+suffix)
  denied=unpack_response(enroll());assert denied['status']!=0 and terms.CONSOLE_URL.upper() in denied['message'];assert f.calls==0
  stale=unpack_response(enroll(' AGREE:old'));assert stale['status']!=0 and f.calls==0
  accepted=enroll(' AGREE:'+terms.VERSION);assert unpack_response(accepted)['status']==0 and f.calls==1
  assert enroll()==accepted and f.calls==1
  assert case.count('account_agreements')==1
  module.GUEST_REGISTRATION=True
  bootstrap=request('UZPAIR2 GUEST AGREE:'+terms.VERSION)
  assert bootstrap[5]==6 and bootstrap[6]==8
  token=bootstrap[18:].decode();assert len(token)==43
  denied=request('UZPAIR2 '+token);assert denied[5]!=0 and f.calls==1
  with case.app.store.connect() as db:db.execute('UPDATE device_pairing SET next_poll=0')
  guest=request('UZPAIR2 '+token+' AGREE:'+terms.VERSION);assert guest[5]==0 and f.calls==2,(guest,f.calls)
  with case.app.store.connect() as db:db.execute('UPDATE device_pairing SET next_poll=0')
  assert request('UZPAIR2 '+token+' AGREE:'+terms.VERSION)==guest and f.calls==2
  assert case.count('account_agreements')==2 and case.count('users')==2
  print('PASS: real TLS refuses absent/stale acceptance; console invitation and guest enrollment succeed without website approval; retries reuse receipts')
 finally:server.shutdown();server.server_close();thread.join()
finally:case.tearDown()
