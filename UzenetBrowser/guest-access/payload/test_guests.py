#!/usr/bin/env python3
"""Guest permissions, rate budget, identity lifetime and revocation."""
from pathlib import Path
import os,sys,tempfile,time,unittest
from unittest.mock import patch
ROOT=Path(__file__).resolve().parent
sys.path[:0]=[str(ROOT/'staged'),os.environ.get('UZENET_API_SOURCE',str(ROOT.parents[1]/'uzenet-api'))]
from account_store import AccountStore
from guests import Guests,GuestError
class GuestTests(unittest.TestCase):
 def setUp(self):
  self.tmp=tempfile.TemporaryDirectory();self.store=AccountStore(str(Path(self.tmp.name)/'accounts.db'),'fixture-pepper-only-'*3,scrypt_n=1024);self.store.initialize()
  self.guests=Guests(self.store)
  self.store.set_browser_guest_settings({'browser_guests':True,'browser_guests_registered':True},None,None)
 def tearDown(self):self.tmp.cleanup()
 def test_web_guests_are_distinct_and_cannot_use_other_services(self):
  first,a=self.guests.create('192.0.2.20',web=True);second,b=self.guests.create('192.0.2.20',web=True)
  self.assertNotEqual(first['uid'],second['uid']);self.assertNotEqual(a['display_name'],b['display_name'])
  for user in (a,b):self.assertEqual(set(user['permissions']),{'room.use','browser.use','browser.guest'})
 def test_game_and_chess_guest_permissions_are_preserved(self):
  _,game=self.guests.create('192.0.2.21');_,chess=self.guests.create('192.0.2.22',lichess=True)
  self.assertEqual(set(game['permissions']),{'room.use','gameplay.use','matchmaking.use','radio.use','browser.guest'})
  self.assertNotIn('browser.use',chess['permissions']);self.assertIn('lichess.use',chess['permissions'])
 def test_disabled_policy_refuses_without_creating_identity(self):
  self.store.set_browser_guest_settings({'browser_guests':False},None,None)
  with self.assertRaises(GuestError):self.guests.create('192.0.2.23',web=True)
  with self.store.connect() as db:self.assertEqual(db.execute('SELECT COUNT(*) FROM browser_guests').fetchone()[0],0)
 def test_closing_does_not_refund_shared_ip_budget(self):
  self.store.set_browser_guest_settings({'browser_guest_hourly_limit':2},None,None)
  first,_=self.guests.create('192.0.2.24',web=True);self.guests.close(first['uid'])
  self.guests.create('192.0.2.24')
  with self.assertRaises(GuestError):self.guests.create('192.0.2.24',web=True)
 def test_close_revokes_permissions_and_reap_removes_expired_identity(self):
  session,_=self.guests.create('192.0.2.25',web=True);uid=session['uid']
  self.assertGreater(session['exp'],int(time.time())+7100)
  self.guests.close(uid);user=self.store.get_user(uid)
  self.assertEqual(user['status'],'suspended');self.assertEqual(user['permissions'],[])
  with self.store.connect() as db:db.execute('UPDATE browser_guests SET expires=0 WHERE user_id=?',(uid,))
  self.guests.reap();self.assertIsNone(self.store.get_user(uid))
if __name__=='__main__':unittest.main(verbosity=2)
