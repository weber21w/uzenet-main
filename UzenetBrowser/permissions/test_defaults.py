#!/usr/bin/env python3
"""Browser defaults migration tests using temporary SQLite and fixture values."""
from pathlib import Path
import importlib.util
import sqlite3
import sys
import tempfile
import unittest
from unittest.mock import patch

HERE=Path(__file__).resolve().parent
API=HERE.parents[1]/'uzenet-api'
sys.path.insert(0,str(API))
PEPPER='browser-defaults-disposable-fixture-pepper-only'
SCHEMA=API/'schema.sql'
MARKER='browser_defaults_v1'
EXPECTED_DEFAULTS={'room.use','radio.use','chat.use','gameplay.use','matchmaking.use',
                   'sideload.use','updater.use','lichess.use','roms.download','scores.submit','browser.use'}

def load(name,path):
    specification=importlib.util.spec_from_file_location(name,path)
    module=importlib.util.module_from_spec(specification)
    sys.modules[name]=module;specification.loader.exec_module(module)
    return module

BASELINE=load('browser_defaults_baseline',HERE/'remote-baseline/account_store.py')
STAGED=load('browser_defaults_staged',HERE/'staged/account_store.py')

class DefaultsTests(unittest.TestCase):
    def setUp(self):
        self.temporary=tempfile.TemporaryDirectory(prefix='browser-defaults-')
        self.database=Path(self.temporary.name)/'accounts.db'
        self.audit_export=patch('audit_client.emit',return_value=None)
        self.audit_export.start()
        old=BASELINE.AccountStore(str(self.database),PEPPER,schema_path=str(SCHEMA),scrypt_n=1024)
        old.initialize()
        self.store=STAGED.AccountStore(str(self.database),PEPPER,schema_path=str(SCHEMA),scrypt_n=1024)
    def tearDown(self):
        self.audit_export.stop();self.temporary.cleanup()
    def add_user(self,name,status='active',permissions=('room.use',),browser_at=None):
        with self.store.connect() as db:
            cursor=db.execute('INSERT INTO users(email,display_name,display_name_10,display_name_7,display_name_4,password_hash,status,created_at,updated_at) VALUES(?,?,?,?,?,?,?,?,?)',
                              (name+'@fixture.invalid',name,name[:10],name[:7],name[:4],'unused-fixture-hash',status,100,101))
            uid=int(cursor.lastrowid)
            for index,permission in enumerate(permissions):db.execute('INSERT INTO user_permissions VALUES(?,?,?)',(uid,permission,200+index))
            if browser_at is not None:db.execute('INSERT INTO user_permissions VALUES(?,?,?)',(uid,'browser.use',browser_at))
        return uid
    def rows(self,table):
        with self.store.connect() as db:return [tuple(row) for row in db.execute('SELECT * FROM '+table+' ORDER BY rowid')]
    def permissions(self,uid):
        with self.store.connect() as db:return {row[0] for row in db.execute('SELECT permission FROM user_permissions WHERE user_id=?',(uid,))}
    def migrate(self,actor=None,ip=None):
        with self.store.connect() as db:
            db.execute('BEGIN IMMEDIATE')
            return self.store._migrate_browser_defaults(db,actor_user_id=actor,remote_ip=ip)
    def marker(self):
        with self.store.connect() as db:return db.execute('SELECT value FROM schema_meta WHERE key=?',(MARKER,)).fetchone()
    def test_new_registration_and_invitation_receive_only_safe_defaults(self):
        self.assertEqual(set(STAGED.DEFAULT_PERMISSIONS),EXPECTED_DEFAULTS)
        self.assertEqual(len(STAGED.DEFAULT_PERMISSIONS),11)
        self.store.initialize()
        uid,_=self.store.register('DefaultWeb','fixture-password-12345',None)
        self.assertEqual(self.permissions(uid),EXPECTED_DEFAULTS)
        _,code=self.store.create_invite('InviteDefault',expires_seconds=3600)
        invited=self.store.redeem_invite(code,lambda *_:('fixture-bundle.uzc',b'F'*32))
        invited_uid=int(invited['user_id'])
        self.assertEqual(self.permissions(invited_uid),EXPECTED_DEFAULTS)
        with self.store.connect() as db:self.assertEqual(db.execute('SELECT status FROM users WHERE id=?',(invited_uid,)).fetchone()[0],'pending')
    def test_physical_guest_invitation_does_not_gain_browser_default(self):
        self.store.initialize()
        _,code=self.store.create_invite('PhysicalGuest',expires_seconds=3600,note='Guest device registration')
        invited=self.store.redeem_invite(code,lambda *_:('fixture-guest.uzc',b'G'*32))
        uid=int(invited['user_id'])
        self.assertEqual(self.permissions(uid),EXPECTED_DEFAULTS-{'browser.use'})
        with self.store.connect() as db:self.assertEqual(db.execute('SELECT status FROM users WHERE id=?',(uid,)).fetchone()[0],'pending')
    def test_backfill_registered_statuses_excludes_all_guest_sources(self):
        registered=[self.add_user('ActiveUser'),self.add_user('PendingUser','pending'),self.add_user('Suspended','suspended')]
        no_room=self.add_user('NoRoom',permissions=('radio.use',));registered.append(no_room)
        existing=self.add_user('HasBrowser',browser_at=12345)
        guests=[self.add_user('GuestMark',permissions=('room.use','browser.guest')),
                self.add_user('GuestIsolated','suspended',permissions=('browser.guest.isolated',)),
                self.add_user('TableGuest','pending'),self.add_user('GuestGranted',browser_at=54321),
                self.add_user('GuestPhysical','pending')]
        with self.store.connect() as db:
            db.execute('CREATE TABLE browser_guests(user_id INTEGER PRIMARY KEY REFERENCES users(id),expires INTEGER NOT NULL)')
            db.executemany('INSERT INTO browser_guests VALUES(?,?)',[(uid,2000000000) for uid in guests[2:4]])
            db.execute("INSERT INTO account_invites(token_hash,display_name,purpose,state,user_id,note,created_at,expires_at) VALUES(?,?,'account','enrolling',?,'Guest device registration',100,2000000000)",('C'*64,'GuestPhysical',guests[4]))
        before_permissions=set(self.rows('user_permissions'));before_users=self.rows('users');before_guests=self.rows('browser_guests')
        self.assertEqual(self.migrate(registered[0],'192.0.2.45'),4)
        after_permissions=set(self.rows('user_permissions'))
        self.assertTrue(before_permissions.issubset(after_permissions),'Existing grants must not be removed or retimestamped')
        self.assertEqual({(row[0],row[1]) for row in after_permissions-before_permissions},{(uid,'browser.use') for uid in registered})
        self.assertEqual(self.rows('users'),before_users,'Backfill must not activate or modify accounts')
        self.assertEqual(self.rows('browser_guests'),before_guests)
        self.assertNotIn('room.use',self.permissions(no_room))
        for uid in (guests[0],guests[1],guests[2],guests[4]):self.assertNotIn('browser.use',self.permissions(uid))
        self.assertIn((existing,'browser.use',12345),after_permissions)
        self.assertIn((guests[3],'browser.use',54321),after_permissions)
        with self.store.connect() as db:
            records=db.execute('SELECT event,user_id,remote_ip,detail FROM audit_log').fetchall()
            self.assertEqual(len(records),1)
            self.assertEqual(tuple(records[0]),('account.browser_defaults_migrated',registered[0],'192.0.2.45','permission=browser.use;granted=4'))
        audit=self.rows('audit_log');self.assertIsNotNone(self.marker())
        self.assertEqual(self.migrate(),0);self.assertEqual(self.rows('audit_log'),audit)
    def test_initialize_without_guest_table_runs_once_and_preserves_later_revocation(self):
        uid=self.add_user('RestartUser')
        self.store.initialize()
        self.assertIn('browser.use',self.permissions(uid));self.assertIsNotNone(self.marker())
        audit=self.rows('audit_log');self.assertEqual(len(audit),1)
        with self.store.connect() as db:db.execute("DELETE FROM user_permissions WHERE user_id=? AND permission='browser.use'",(uid,))
        self.store.initialize();self.store.initialize()
        self.assertNotIn('browser.use',self.permissions(uid))
        self.assertEqual(self.rows('audit_log'),audit)
        with self.store.connect() as db:self.assertEqual(db.execute('SELECT COUNT(*) FROM schema_meta WHERE key=?',(MARKER,)).fetchone()[0],1)
    def test_legacy_defaults_migration_cannot_grant_browser_to_guest(self):
        guest=self.add_user('LegacyGuest',permissions=('browser.guest',))
        registered=self.add_user('LegacyRegular')
        with self.store.connect() as db:db.execute("DELETE FROM schema_meta WHERE key IN ('safe_defaults_v2','safe_defaults_v3')")
        self.store.initialize()
        self.assertNotIn('browser.use',self.permissions(guest))
        self.assertIn('browser.use',self.permissions(registered))
    def test_audit_failure_rolls_back_grants_and_marker_in_both_entrypoints(self):
        uid=self.add_user('AtomicUser')
        permissions=self.rows('user_permissions');markers=self.rows('schema_meta')
        for entrypoint in (self.migrate,self.store.initialize):
            with self.subTest(entrypoint=entrypoint.__name__):
                with patch.object(self.store,'_audit',side_effect=RuntimeError('fixture audit failure')):
                    with self.assertRaisesRegex(RuntimeError,'fixture audit failure'):entrypoint()
                self.assertEqual(self.rows('user_permissions'),permissions)
                self.assertEqual(self.rows('schema_meta'),markers)
                self.assertEqual(self.rows('audit_log'),[]);self.assertIsNone(self.marker())
        self.store.initialize()
        self.assertIn('browser.use',self.permissions(uid))
        self.assertEqual(len(self.rows('audit_log')),1)

if __name__=='__main__':unittest.main(verbosity=2)
