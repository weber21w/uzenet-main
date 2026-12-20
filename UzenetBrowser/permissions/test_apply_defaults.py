#!/usr/bin/env python3
"""Exercise the real maintenance helper without services, HTTP or live data."""
from contextlib import ExitStack,redirect_stdout,redirect_stderr
from pathlib import Path
import importlib.util
import io
import json
import shutil
import sqlite3
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

HERE=Path(__file__).resolve().parent
API=HERE.parents[1]/'uzenet-api'
sys.path.insert(0,str(API))
PEPPER='apply-defaults-disposable-fixture-pepper-only'

def load(name,path):
    spec=importlib.util.spec_from_file_location(name,path)
    module=importlib.util.module_from_spec(spec);sys.modules[name]=module;spec.loader.exec_module(module)
    return module

HELPER=load('browser_defaults_apply_tested',HERE/'apply_defaults.py')
BASELINE=load('browser_defaults_apply_baseline',HERE/'remote-baseline/account_store.py')
STAGED=load('browser_defaults_apply_staged',HERE/'staged/account_store.py')

class ApplyDefaultsTests(unittest.TestCase):
    def setUp(self):
        self.temporary=tempfile.TemporaryDirectory(prefix='apply-browser-defaults-')
        self.root=Path(self.temporary.name);self.database=self.root/'accounts.db'
        self.target=self.root/'api/account_store.py';self.target.parent.mkdir()
        shutil.copy2(HERE/'remote-baseline/account_store.py',self.target);self.target.chmod(0o640)
        self.release=self.root/'maintenance-release'
        self.original_path=list(sys.path)
        self.audit_export=patch('audit_client.emit',return_value=None);self.audit_export.start()
        old=BASELINE.AccountStore(str(self.database),PEPPER,schema_path=str(API/'schema.sql'),scrypt_n=1024);old.initialize()
        with old.connect() as db:
            self.actor=self.add_user(db,'FixtureActor');self.regular=self.add_user(db,'FixtureUser')
            db.execute('INSERT INTO account_founders VALUES(?,?)',(self.actor,123))
        self.staged=STAGED.AccountStore(str(self.database),PEPPER,schema_path=str(API/'schema.sql'),scrypt_n=1024)
    def tearDown(self):
        self.audit_export.stop();sys.path[:]=self.original_path;self.temporary.cleanup()
    @staticmethod
    def add_user(db,name):
        cursor=db.execute('INSERT INTO users(email,display_name,display_name_10,display_name_7,display_name_4,password_hash,status,created_at,updated_at) VALUES(?,?,?,?,?,?,\'active\',100,101)',
                          (name+'@fixture.invalid',name,name[:10],name[:7],name[:4],'unused-fixture-hash'))
        uid=int(cursor.lastrowid);db.execute('INSERT INTO user_permissions VALUES(?,?,?)',(uid,'room.use',456));return uid
    def snapshot(self):
        with sqlite3.connect(self.database) as db:
            return {table:list(db.execute('SELECT * FROM '+table+' ORDER BY rowid')) for table in ('users','user_permissions','schema_meta','audit_log','account_founders')}
    def invoke(self,service):
        argv=['apply_defaults.py','--apply','--source',str(HERE/'staged/account_store.py'),
              '--manifest',str(HERE/'staged/manifest.json'),'--actor',str(self.actor),
              '--target',str(self.target),'--database',str(self.database),'--release',str(self.release)]
        with ExitStack() as stack:
            stack.enter_context(patch.object(sys,'argv',argv))
            stack.enter_context(patch.object(HELPER.os,'geteuid',return_value=0))
            stack.enter_context(patch.object(HELPER.subprocess,'check_output',return_value='active\n'))
            commands=stack.enter_context(patch.object(HELPER.subprocess,'run',side_effect=service))
            health=stack.enter_context(patch.object(HELPER.urllib.request,'urlopen'))
            self.commands,self.health=commands,health
            health.return_value.__enter__.return_value.status=200
            stack.enter_context(redirect_stdout(io.StringIO()));stack.enter_context(redirect_stderr(io.StringIO()))
            HELPER.main()
            return commands,health
    def test_failed_stop_restarts_api_without_changing_source_or_database(self):
        before=self.snapshot();source=self.target.read_bytes();calls=[]
        def service(command,**kwargs):
            calls.append(command)
            if command==['systemctl','stop','uzenet-api']:raise subprocess.CalledProcessError(1,command)
            return subprocess.CompletedProcess(command,0)
        with self.assertRaises(subprocess.CalledProcessError):self.invoke(service)
        self.assertEqual(calls,[['systemctl','stop','uzenet-api'],['systemctl','restart','uzenet-api']])
        self.assertEqual(self.snapshot(),before)
        self.assertEqual(self.target.read_bytes(),source);self.assertEqual(self.target.stat().st_mode&0o777,0o640)
        self.health.assert_not_called()
    def test_admin_revocation_after_start_keeps_new_defaults_and_success_receipt(self):
        calls=[]
        expected=json.loads((HERE/'staged/manifest.json').read_text())['after_sha256']
        def service(command,**kwargs):
            calls.append(command)
            if command==['systemctl','start','uzenet-api']:
                self.assertEqual(HELPER.sha(self.target),expected)
                self.staged.set_user_permission(self.actor,self.regular,'browser.use',False,'192.0.2.60')
            return subprocess.CompletedProcess(command,0)
        _,health=self.invoke(service)
        self.assertEqual(calls,[['systemctl','stop','uzenet-api'],['systemctl','start','uzenet-api']])
        health.assert_called_once()
        self.assertEqual(HELPER.sha(self.target),expected)
        self.assertEqual(self.target.stat().st_mode&0o777,0o640)
        receipt=json.loads((self.release/'applied.json').read_text())
        self.assertTrue(receipt['applied']);self.assertEqual(receipt['api_health'],200)
        self.assertEqual(receipt['new_explicit_grants'],2)
        self.assertEqual(receipt['post_restart_missing_permissions'],1)
        self.assertTrue(receipt['future_admin_revocations_preserved'])
        self.assertEqual((self.release/'applied.json').stat().st_mode&0o777,0o600)
        self.staged.initialize()
        with self.staged.connect() as db:
            self.assertIsNone(db.execute("SELECT 1 FROM user_permissions WHERE user_id=? AND permission='browser.use'",(self.regular,)).fetchone())
            self.assertIsNotNone(db.execute("SELECT 1 FROM schema_meta WHERE key='browser_defaults_v1'").fetchone())
            self.assertEqual(db.execute("SELECT COUNT(*) FROM audit_log WHERE event='account.browser_defaults_migrated'").fetchone()[0],1)
            self.assertEqual(db.execute("SELECT COUNT(*) FROM audit_log WHERE event='admin.permission_revoked'").fetchone()[0],1)
    def test_failure_after_install_rolls_back_source_mode_and_uncommitted_grants(self):
        before=self.snapshot();source=self.target.read_bytes();calls=[]
        def service(command,**kwargs):calls.append(command);return subprocess.CompletedProcess(command,0)
        with patch('audit_client.emit',side_effect=RuntimeError('fixture audit failure')):
            with self.assertRaisesRegex(RuntimeError,'fixture audit failure'):self.invoke(service)
        self.assertEqual(calls,[['systemctl','stop','uzenet-api'],['systemctl','restart','uzenet-api']])
        self.assertEqual(self.target.read_bytes(),source)
        self.assertEqual(self.target.stat().st_mode&0o777,0o640)
        self.assertEqual(self.snapshot(),before)
        self.health.assert_not_called()

if __name__=='__main__':unittest.main(verbosity=2)
