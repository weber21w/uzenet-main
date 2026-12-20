#!/usr/bin/env python3
from pathlib import Path
import os,sys,unittest
ROOT=Path(__file__).resolve().parent
os.environ['UZENET_AGREEMENT_CODE_DIR']=str(ROOT/'staged/api')
os.environ['UZENET_AGREEMENT_DEPENDENCIES']=str(ROOT.parent/'all-new/staged/api')
if (ROOT.parent/'all-new/test-deps').is_dir():os.environ.setdefault('UZENET_API_SOURCE',str(ROOT.parent/'all-new/test-deps'))
sys.path.insert(0,str(ROOT.parent/'all-new'))
import test_accounts as previous
Factory,terms=previous.Factory,previous.terms
from account_store import ValidationError
from device_pairing import PairingStore

class ConsoleAgreement(previous.NewAccounts):
 def test_versioned_console_request(self):
  line,version=terms.console_request('UZENROLL2 TEST AGREE:'+terms.VERSION)
  self.assertEqual(line,'UZENROLL2 TEST');self.assertEqual(version,terms.VERSION)
  self.assertEqual(terms.console_request('UZPAIR2 GUEST'),('UZPAIR2 GUEST',None))
  for line in ('UZENROLL2 TEST AGREE:old','UZPAIR2 GUEST AGREE:','INVALID AGREE:'+terms.VERSION):
   with self.assertRaises(ValidationError):terms.console_request(line)
 def test_console_acceptance_records_exact_version_and_source(self):
  code=self.invitation();f=Factory()
  terms.accept_enrollment(self.app.store,code,'192.0.2.88',terms.VERSION)
  self.assertEqual(self.count('users'),0)
  self.app.store.redeem_invite(code,f,'192.0.2.88')
  with self.app.store.connect() as db:
   row=db.execute('SELECT * FROM account_agreements').fetchone()
   self.assertEqual((row['source'],row['version'],row['terms_sha256'],row['remote_ip']),('console',terms.VERSION,terms.DIGEST,'192.0.2.88'))
  terms.accept_enrollment(self.app.store,code,'192.0.2.88',terms.VERSION)
  self.app.store.redeem_invite(code,f,'192.0.2.88');self.assertEqual(f.calls,1)
  self.assertEqual(self.count('account_agreements'),1);self.assertEqual(self.count('pending_account_agreements'),0)
 def test_console_guest_needs_no_companion_page(self):
  pairs=PairingStore(self.app.store);token=pairs.start_guest('192.0.2.89');code=pairs.poll(token)
  terms.accept_enrollment(self.app.store,code,'192.0.2.89',terms.VERSION)
  self.app.store.redeem_invite(code,Factory(),'192.0.2.89')
  self.assertEqual(self.count('users'),1);self.assertEqual(self.count('account_agreements'),1)
 def test_console_stale_cannot_authorize(self):
  code=self.invitation()
  with self.assertRaises(ValidationError):terms.accept_enrollment(self.app.store,code,None,'old')
  self.assertEqual(self.count('pending_account_agreements'),0)
  with self.assertRaises(ValidationError):self.app.store.redeem_invite(code,Factory(),None)
 def test_console_email_acceptance_uses_same_prompt(self):
  from console_accounts import ConsoleAccounts
  from enroll_protocol import HEADER
  class Mail:
   available=True
   def send_console_code(inner,email,code):inner.code=code
  mail=Mail();settings={'UZENET_CONSOLE_SIGNUP':'1','UZENET_REGISTRATION_MODE':'open'}
  service=ConsoleAccounts(self.app.store,lambda key,default=None:settings.get(key,default),mail)
  def line(action,*args):return 'UZACCOUNT2 '+action+' '+' '.join(value.encode().hex() for value in args)
  response=service.handle(line('EMAIL','prompt@example.com'),'192.0.2.30')
  token=response[HEADER.size+8:].decode()
  signup=line('SIGNUP',token,mail.code,'PromptConsole','fixture-password-only')
  with self.assertRaises(ValidationError):service.handle(signup,'192.0.2.30',terms_version='old')
  self.assertEqual(self.count('users'),0)
  response=service.handle(signup,'192.0.2.30',terms_version=terms.VERSION)
  self.assertEqual(response[5],6);self.assertEqual(self.count('users'),1)
  with self.app.store.connect() as db:self.assertEqual(db.execute('SELECT source FROM account_agreements').fetchone()[0],'console')

if __name__=='__main__':unittest.main(verbosity=2)
