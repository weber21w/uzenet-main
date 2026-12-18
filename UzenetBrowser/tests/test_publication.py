#!/usr/bin/env python3
"""Exercise audited catalog publication using only a temporary fixture database."""
import hashlib
import json
from pathlib import Path
import sqlite3
import sys
import tempfile
import unittest
from unittest.mock import patch
ROOT=Path(__file__).resolve().parents[1]
API=ROOT.parent/'uzenet-api'
sys.path.insert(0,str(ROOT/'tools'))
from publish_release import publish

@unittest.skipUnless((API/'schema.sql').exists(),'shared API source is not present in this standalone archive')
class PublicationTests(unittest.TestCase):
    def setUp(self):
        self.temporary=tempfile.TemporaryDirectory(prefix='uzebrowser-publish-test-');self.addCleanup(self.temporary.cleanup)
        self.work=Path(self.temporary.name);self.stage=self.work/'stage';public=self.stage/'public';public.mkdir(parents=True)
        self.site=self.work/'site';self.site.mkdir();self.roms=self.work/'roms';self.roms.mkdir()
        self.page=self.site/'roms.html';self.original_page='<html><main>\n  <section id="existing">Keep this release</section>\n</main></html>'
        self.page.write_text(self.original_page);self.database=self.work/'accounts.db'
        with sqlite3.connect(self.database) as db:
            db.executescript((API/'schema.sql').read_text())
            db.execute("INSERT INTO users(id,display_name,password_hash,status,created_at,updated_at) VALUES(1,'FixtureFounder','disabled-fixture','active',1,1)")
            db.execute("INSERT INTO users(id,display_name,password_hash,status,created_at,updated_at) VALUES(2,'FixtureUser','disabled-fixture','active',1,1)")
            db.execute('INSERT INTO account_founders(user_id,granted_at) VALUES(1,1)')
            db.execute("INSERT INTO user_permissions VALUES(2,'room.use',1)")
        raw=(ROOT/'default/UZEBROWS.uze').read_bytes();self.raw=raw
        m=json.loads((ROOT/'official-rom.json').read_text());m.update(directory=f"uzenet-browser-build{m['build']}",sha256=hashlib.sha256(raw).hexdigest(),file_size=len(raw))
        (public/m['file_name']).write_bytes(raw);(public/'README.txt').write_text('Fixture release notes')
        (public/'validation.json').write_text(json.dumps(dict(rom_sha256=m['sha256'],release_checks_passed=True,native_production=dict(passed=True,asset_loaded=1))))
        m['files']={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in public.iterdir()}
        (self.stage/'manifest.json').write_text(json.dumps(m));self.metadata=m
        (self.stage/'card.html').write_text(f'  <section class="card pageCard" id="uzenet-browser"><a href="/api/roms/@ROM_ID@/download">Browser</a><p>{m["sha256"]}</p><a href="/downloads/{m["directory"]}/README.txt">Notes</a></section>')
        sys.path.insert(0,str(API));import audit_client
        self.audit=patch.object(audit_client,'emit');self.audit.start();self.addCleanup(self.audit.stop)
    def invoke(self,commit=False,actor=1):return publish(self.stage,API,self.database,self.roms,self.site,actor,commit)
    def counts(self):
        with sqlite3.connect(self.database) as db:
            return tuple(db.execute(f'SELECT COUNT(*) FROM {name}').fetchone()[0] for name in ('users','user_permissions','official_roms','official_rom_releases','audit_log'))
    def test_preflight_is_read_only_and_publication_is_complete_and_idempotent(self):
        before=self.counts();result=self.invoke();self.assertTrue(result['ready']);self.assertEqual(self.counts(),before)
        self.assertEqual(self.page.read_text(),self.original_page);self.assertEqual(list(self.roms.iterdir()),[])
        result=self.invoke(True);self.assertTrue(result['published']);after=self.counts()
        self.assertEqual(after[:2],before[:2]);self.assertEqual(after[2:4],(1,1));self.assertGreater(after[4],before[4])
        self.assertEqual(next(self.roms.iterdir()).read_bytes(),self.raw)
        self.assertEqual((self.site/'downloads'/self.metadata['directory']/self.metadata['file_name']).read_bytes(),self.raw)
        self.assertIn('<section id="existing">Keep this release</section>',self.page.read_text())
        self.assertEqual(self.page.read_text().count('id="uzenet-browser"'),1)
        self.assertEqual(self.invoke(True)['id'],result['id']);self.assertEqual(self.counts(),after)
    def test_nonfounder_and_changed_payload_are_rejected(self):
        with self.assertRaisesRegex(AssertionError,'founder'):self.invoke(True,actor=2)
        with (self.stage/'public'/self.metadata['file_name']).open('ab') as stream:stream.write(b'changed')
        with self.assertRaises(AssertionError):self.invoke(True)
        self.assertEqual(self.counts()[2:4],(0,0));self.assertEqual(self.page.read_text(),self.original_page)

if __name__=='__main__':unittest.main(verbosity=2)
