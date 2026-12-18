#!/usr/bin/env python3
from pathlib import Path
import os,sys,time,unittest
from unittest.mock import patch
ROOT=Path(__file__).resolve().parent
os.environ.setdefault('UZENET_AGREEMENT_CODE_DIR',str(ROOT/'staged/api'))
if (ROOT/'test-deps').is_dir():os.environ.setdefault('UZENET_AGREEMENT_DEPENDENCIES',str(ROOT/'test-deps'))
sys.path.insert(0,str(ROOT.parent))
import test_agreement as fixture
request,terms=fixture.request,fixture.terms
from account_store import ValidationError,AuthenticationError
from device_pairing import PairingStore

class Factory:
 def __init__(self):self.calls=0;self.cleaned=[]
 def __call__(self,name,recovery):self.calls+=1;return ('fixture-'+str(self.calls)+'.bin',bytes([42])*32)
 def cleanup(self,name):self.cleaned.append(name)

class NewAccounts(fixture.AgreementTests):
 def invitation(self,name='ConsoleNew'):
  _,code=self.app.store.create_invite(name,expires_seconds=3600);return code
 def approve(self,code,**extra):
  return request(self.app,'/api/console-agreement',dict(invitation_code=code,terms_accepted=True,terms_version=terms.VERSION,**extra))
 def test_invitation_cannot_create_user_or_certificate_without_agreement(self):
  code=self.invitation();f=Factory()
  with self.assertRaises(ValidationError):self.app.store.redeem_invite(code,f,'192.0.2.40')
  self.assertEqual(f.calls,0);self.assertEqual(self.count('users'),0)
 def test_invitation_acceptance_transfers_atomically_and_retry_is_safe(self):
  code=self.invitation();status,result=self.approve(code);self.assertEqual(status,200,result)
  self.assertEqual(self.count('users'),0)
  f=Factory();invite=self.app.store.redeem_invite(code,f,'192.0.2.40')
  self.assertEqual(invite['state'],'enrolling')
  self.assertEqual(self.count('account_agreements'),1);self.assertEqual(self.count('pending_account_agreements'),0)
  with self.app.store.connect() as db:
   receipt=db.execute('SELECT * FROM account_agreements').fetchone()
   self.assertEqual(receipt['source'],'console-invitation');self.assertEqual(receipt['remote_ip'],'192.0.2.25')
  self.app.store.redeem_invite(code,f,'192.0.2.40');self.assertEqual(f.calls,1)
 def test_wrong_stale_false_and_expired_invite_consent_cannot_authorize(self):
  code=self.invitation()
  for change in ({'terms_accepted':False},{'terms_accepted':'true'},{'terms_version':'old'}):
   body=dict(invitation_code=code,terms_accepted=True,terms_version=terms.VERSION);body.update(change)
   self.assertEqual(request(self.app,'/api/console-agreement',body)[0],400)
  self.assertEqual(self.count('pending_account_agreements'),0)
  with self.app.store.connect() as db:db.execute('UPDATE account_invites SET expires_at=0')
  self.assertNotEqual(self.approve(code)[0],200)
 def test_consent_is_bound_to_one_invitation(self):
  first=self.invitation('FirstNew');second=self.invitation('OtherNew');self.approve(first);f=Factory()
  with self.assertRaises(ValidationError):self.app.store.redeem_invite(second,f,None)
  self.assertEqual(f.calls,0);self.assertEqual(self.count('users'),0)
 def test_expiry_during_credential_generation_rolls_back_and_cleans_candidate(self):
  code=self.invitation();self.approve(code);f=Factory()
  class Expiring(Factory):
   def __call__(inner,name,recovery):
    with self.app.store.connect() as db:db.execute('UPDATE pending_account_agreements SET expires_at=0')
    return super().__call__(name,recovery)
  f=Expiring()
  with self.assertRaises(ValidationError):self.app.store.redeem_invite(code,f,None)
  self.assertEqual(self.count('users'),0);self.assertEqual(self.count('account_agreements'),0)
  self.assertEqual(f.cleaned,['fixture-1.bin'])
 def test_existing_account_device_invites_do_not_require_new_acceptance(self):
  uid,_=self.app.store.register('ExistingUser','fixture-password-only',None)
  _,code=self.app.store.create_device_invite(uid,expires_seconds=3600)
  self.app.store.redeem_invite(code,Factory(),None)
  self.assertEqual(self.count('users'),1);self.assertEqual(self.count('account_agreements'),0)
 def test_console_guest_tv_code_requires_recipient_and_returns_approved_invitation(self):
  pairs=PairingStore(self.app.store);token=pairs.start_guest('192.0.2.90')
  digest=pairs._digest(token);code=pairs._invite(digest);f=Factory()
  with self.app.store.connect() as db:tv=db.execute('SELECT user_code FROM device_pairing WHERE token_hash=?',(digest,)).fetchone()[0]
  with self.assertRaises(ValidationError) as failure:self.app.store.redeem_invite(code,f,None)
  self.assertIn(tv,str(failure.exception));self.assertEqual(f.calls,0)
  status,result=self.approve(tv);self.assertEqual(status,200,result);self.assertEqual(result['invitation_code'],code)
  self.app.store.redeem_invite(code,f,None)
  with self.app.store.connect() as db:self.assertEqual(db.execute('SELECT source FROM account_agreements').fetchone()[0],'console-guest')

 def test_console_email_cannot_signup_without_web_acceptance(self):
  from console_accounts import ConsoleAccounts
  from enroll_protocol import HEADER
  class Mail:
   available=True
   def send_console_code(inner,email,code):inner.code=code
  mail=Mail();settings={'UZENET_CONSOLE_SIGNUP':'1','UZENET_REGISTRATION_MODE':'open'}
  service=ConsoleAccounts(self.app.store,lambda key,default=None:settings.get(key,default),mail)
  def line(action,*args):return 'UZACCOUNT2 '+action+' '+' '.join(value.encode().hex() for value in args)
  response=service.handle(line('EMAIL','console@example.com'),'192.0.2.30')
  token=response[HEADER.size+8:].decode();signup=line('SIGNUP',token,mail.code,'EmailConsole','fixture-password-only')
  with self.assertRaises(ValidationError):service.handle(signup,'192.0.2.30')
  self.assertEqual(self.count('users'),0)
  status,result=request(self.app,'/api/console-email-agreement',dict(email='console@example.com',email_code=mail.code,terms_accepted=True,terms_version=terms.VERSION))
  self.assertEqual(status,200,result)
  response=service.handle(signup,'192.0.2.30');self.assertEqual(response[5],6)
  self.assertEqual(self.count('users'),1);self.assertEqual(self.count('account_agreements'),1)
  with self.app.store.connect() as db:self.assertEqual(db.execute('SELECT source FROM account_agreements').fetchone()[0],'console-email')

if __name__=='__main__':unittest.main(verbosity=2)
