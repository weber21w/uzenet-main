#!/usr/bin/env python3
"""Exercise the real C storage writer against the authenticated Python API."""
import ctypes
import json
import sqlite3
import subprocess
import tempfile
import time
from pathlib import Path
from test_admin_invites import UzeNetApplication, request, session

ROOT=Path(__file__).resolve().parents[2]
class Store(ctypes.Structure):
    _fields_=[('db',ctypes.c_void_p),('code',ctypes.c_char*9),('generation',ctypes.c_uint32),('expires',ctypes.c_uint32),('resumable',ctypes.c_int)]

def main():
 with tempfile.TemporaryDirectory() as tmp:
  tmp=Path(tmp)
  app=UzeNetApplication({'UZENET_DB_PATH':str(tmp/'accounts.db'),
   'UZENET_SUPPORT_DB':str(tmp/'support.db'),'UZENET_ROM_DIR':str(tmp/'roms'),'UZENET_SCRYPT_N':'1024','UZENET_COOKIE_SECURE':'0',
   'UZENET_DEVICE_PEPPER':'support-test-only-pepper-32-characters',
   'UZENET_SESSION_SECRET':'support-test-only-session-32-characters',
   'UZENET_CERT_DOWNLOAD_DIR':str(tmp/'downloads')})
  ids=[app.store.register(name,'test-only-password-123',None)[0] for name in ('HelpAdmin','OtherAdmin','HelpUser')]
  with app.store.connect() as db:
   for uid in ids[:2]:db.execute("INSERT INTO user_permissions VALUES(?,'admin.access',?)",(uid,int(time.time())))
  cookie,csrf=session(app,ids[0]); other,other_csrf=session(app,ids[1]); ordinary,_=session(app,ids[2])
  library=tmp/'support.so'
  subprocess.run(['cc','-shared','-fPIC','-Wall','-Wextra','-Werror',str(ROOT/'uzenet-room/support_store.c'),'-lsqlite3','-lcrypto','-o',str(library)],check=True)
  lib=ctypes.CDLL(str(library))
  lib.support_begin.argtypes=[ctypes.POINTER(Store),ctypes.c_char_p,ctypes.c_uint16,ctypes.c_char_p,ctypes.c_char_p]
  lib.support_step.argtypes=[ctypes.POINTER(Store),ctypes.c_uint,ctypes.c_char_p,ctypes.c_uint]
  lib.support_finish.argtypes=[ctypes.POINTER(Store)]
  def begin(cert=b'x'*32,uid=ids[2]):
   s=Store();status=lib.support_begin(ctypes.byref(s),str(app.remote_help.path).encode(),uid,cert,(2026120402).to_bytes(4,'little')+(0x1c2b813c).to_bytes(4,'little'));return s,status
  s,status=begin();assert status==0,status
  code=s.code.decode();path='/api/admin/support/'+code
  assert request(app,'GET','/api/admin/support')[0]==401
  assert request(app,'GET',path,cookie=ordinary)[0]==403
  assert request(app,'POST',path,{'action':'claim'},cookie,'bad')[0]==401
  assert request(app,'GET','/api/admin/support/nope',cookie=cookie)[0]==400
  assert request(app,'GET',path+'?after=721',cookie=cookie)[0]==400
  assert request(app,'POST',path,{'action':'inject','bytes':'AT+RST'},cookie,csrf)[0]==400
  r=bytearray([255,255,2,7,0,20,0,0]);r[7]=__import__('functools').reduce(int.__xor__,r[:7])
  assert lib.support_step(ctypes.byref(s),2,bytes(r),8)==0
  bad=bytearray(r);bad[7]^=1
  assert lib.support_step(ctypes.byref(s),2,bytes(bad),8)==6
  bad=bytearray(r);bad[2]=99;bad[7]=__import__('functools').reduce(int.__xor__,bad[:7])
  assert lib.support_step(ctypes.byref(s),2,bytes(bad),8)==6
  status,data=request(app,'GET',path,cookie=cookie)
  assert status==200 and len(data['events'])==1 and data['events'][0]['tick']==65535
  assert 'certificate' not in json.dumps(data) and data['read_only']
  assert not request(app,'GET',path+'?after=1',cookie=cookie)[1]['events']
  assert request(app,'POST',path,{'action':'claim'},cookie,csrf)[0]==200
  assert lib.support_step(ctypes.byref(s),3,b'',0)==1
  assert request(app,'POST',path,{'action':'claim'},other,other_csrf)[0]==409
  assert request(app,'POST',path,{'action':'close'},other,other_csrf)[0]==409
  assert request(app,'POST',path,{'action':'close'},cookie,csrf)[0]==200
  assert lib.support_step(ctypes.byref(s),2,bytes(r),8)==2
  lib.support_finish(ctypes.byref(s))
  s,status=begin();assert status==0
  with app.remote_help.connect() as db:db.execute('UPDATE support_sessions SET expires_at=? WHERE code=?',(int(time.time())-1,s.code.decode()))
  assert lib.support_step(ctypes.byref(s),3,b'',0)==3
  lib.support_finish(ctypes.byref(s))
  s,status=begin();assert status==0
  # Explicit event cap, EOF cleanup, rate limit and no parallel session per certificate.
  duplicate,st=begin();assert st==5;lib.support_finish(ctypes.byref(duplicate))
  with app.remote_help.connect() as db:db.execute('UPDATE support_sessions SET event_count=720 WHERE code=?',(s.code.decode(),))
  assert lib.support_step(ctypes.byref(s),2,bytes(r),8)==5
  last=s.code.decode();lib.support_finish(ctypes.byref(s))
  assert app.remote_help.listing(last)['session']['state']=='disconnected'
  s,st=begin();assert st==5;lib.support_finish(ctypes.byref(s))
  s,st=begin(b'y'*32);assert st==0
  last=s.code.decode()
  with app.remote_help.connect() as db:db.execute('UPDATE support_sessions SET last_seen=? WHERE code=?',(int(time.time())-21,last))
  assert app.remote_help.listing(last)['session']['state']=='disconnected'
  assert lib.support_step(ctypes.byref(s),3,b'',0)==2
  lib.support_finish(ctypes.byref(s))
  with app.remote_help.connect() as db:
   assert db.execute("SELECT count(*) FROM support_audit WHERE event='admin.claim'").fetchone()[0]==1
  assert not list(tmp.glob('*password*'))
 print('PASS: C/Python support interoperability, auth/CSRF, exclusive claim, strict schema, cursors, no injection, expiry, disconnect, rate/event bounds and audit')
if __name__=='__main__':main()
