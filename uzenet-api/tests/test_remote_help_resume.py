#!/usr/bin/env python3
"""Persistent consent is resumed by certificate, never renewed by reconnect."""
import ctypes
import sqlite3
import subprocess
import tempfile
import time
from pathlib import Path
from test_remote_help import Store, ROOT
from test_admin_invites import UzeNetApplication, request, session

def main():
 with tempfile.TemporaryDirectory() as tmp:
  tmp=Path(tmp);support=tmp/'support.db'
  # Exercise in-place migration from the deployed v1 schema.
  schema=(ROOT/'uzenet-api/support_schema.sql').read_text().replace(',\n resumable INTEGER NOT NULL DEFAULT 0, generation INTEGER NOT NULL DEFAULT 0','')
  with sqlite3.connect(support) as db:db.executescript(schema)
  app=UzeNetApplication({'UZENET_DB_PATH':str(tmp/'accounts.db'),'UZENET_SUPPORT_DB':str(support),'UZENET_ROM_DIR':str(tmp/'roms'),
    'UZENET_CERT_DOWNLOAD_DIR':str(tmp/'downloads'),'UZENET_SCRYPT_N':'1024','UZENET_COOKIE_SECURE':'0',
    'UZENET_DEVICE_PEPPER':'resume-test-only-pepper-32-characters','UZENET_SESSION_SECRET':'resume-test-only-session-32-characters'})
  admin,_=app.store.register('ResumeAdmin','test-password-123',None)
  with app.store.connect() as db:db.execute("INSERT INTO user_permissions VALUES(?,'admin.access',?)",(admin,int(time.time())))
  cookie,csrf=session(app,admin)
  library=tmp/'support.so';subprocess.run(['cc','-shared','-fPIC','-Wall','-Wextra','-Werror',str(ROOT/'uzenet-room/support_store.c'),'-lsqlite3','-lcrypto','-o',str(library)],check=True)
  lib=ctypes.CDLL(str(library));pointer=ctypes.POINTER(Store)
  lib.support_begin_v2.argtypes=[pointer,ctypes.c_char_p,ctypes.c_uint16,ctypes.c_char_p,ctypes.c_char_p]
  lib.support_resume.argtypes=lib.support_begin_v2.argtypes
  lib.support_finish.argtypes=[pointer];lib.support_step.argtypes=[pointer,ctypes.c_uint,ctypes.c_char_p,ctypes.c_uint]
  def resume(code,uid=7,cert=b'a'*32):
   s=Store();st=lib.support_resume(ctypes.byref(s),str(support).encode(),uid,cert,code);return s,st
  s=Store();assert lib.support_begin_v2(ctypes.byref(s),str(support).encode(),7,b'a'*32,b'12345678')==0
  code=s.code;expiry=s.expires
  path='/api/admin/support/'+code.decode()
  assert request(app,'POST',path,{'action':'claim'},cookie,csrf)[0]==200
  assert lib.support_step(ctypes.byref(s),6,b'',0)==1
  lib.support_finish(ctypes.byref(s))
  assert app.remote_help.listing(code.decode())['session']['state']=='disconnected'
  wrong,st=resume(code,cert=b'b'*32);assert st==2;lib.support_finish(ctypes.byref(wrong))
  wrong,st=resume(code,uid=8);assert st==2;lib.support_finish(ctypes.byref(wrong))
  s,st=resume(code);assert st==1 and s.expires==expiry
  # Replacing an in-flight old connection increments its lease. It may neither
  # close nor disconnect the new connection when its delayed cleanup runs.
  new,st=resume(code);assert st==1 and new.expires==expiry and new.generation>s.generation
  assert lib.support_step(ctypes.byref(s),4,b'',0)==7
  lib.support_finish(ctypes.byref(s))
  assert lib.support_step(ctypes.byref(new),3,b'',0)==1
  lib.support_finish(ctypes.byref(new))
  # Closing while offline must be possible, and must permanently reject resume.
  assert request(app,'POST',path,{'action':'close'},cookie,csrf)[0]==200
  ended,st=resume(code);assert st==2;lib.support_finish(ctypes.byref(ended))
  with app.remote_help.connect() as db:
   assert db.execute('SELECT count(*) FROM support_sessions').fetchone()[0]==1
   assert db.execute('SELECT expires_at FROM support_sessions WHERE code=?',(code.decode(),)).fetchone()[0]==expiry
   db.execute("UPDATE support_sessions SET state='disconnected',expires_at=? WHERE code=?",(int(time.time())-1,code.decode()))
  ended,st=resume(code);assert st==3;lib.support_finish(ctypes.byref(ended))
  missing,st=resume(b'01234567');assert st==2;lib.support_finish(ctypes.byref(missing))
  with app.remote_help.connect() as db:
   assert db.execute('SELECT count(*) FROM support_sessions').fetchone()[0]==1
   assert db.execute("SELECT count(*) FROM support_audit WHERE event='device.begin'").fetchone()[0]==1
   assert db.execute("SELECT count(*) FROM support_audit WHERE event='device.resume'").fetchone()[0]==2
 print('PASS: v1 schema migration, same expiry/code/claim, certificate binding, no new registration on resume, stale lease exclusion, offline admin end, expired/closed/missing sessions never recreated')
if __name__=='__main__':main()
