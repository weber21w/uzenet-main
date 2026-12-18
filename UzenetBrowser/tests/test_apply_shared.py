#!/usr/bin/env python3
"""Verify integration preflight, rollback and idempotence using temporary files."""
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('apply_shared',ROOT/'tools/apply_shared.py')
apply_shared=importlib.util.module_from_spec(spec);spec.loader.exec_module(apply_shared)
class ApplySharedTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup)
        self.repo=Path(self.tmp.name)/'repo';self.integration=Path(self.tmp.name)/'integration'
        self.before=b'original\r\n';self.after=b'updated\r\n';entries=[]
        for relative in sorted(apply_shared.ALLOWED):
            target=self.repo/relative;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(self.before);target.chmod(0o640)
            staged=self.integration/'staged'/relative;staged.parent.mkdir(parents=True,exist_ok=True);staged.write_bytes(self.after)
            entries.append(dict(path=relative,before_sha256=apply_shared.sha(self.before),after_sha256=apply_shared.sha(self.after)))
        (self.integration/'manifest.json').write_text(json.dumps(dict(tunnel=11,permission='browser.use',files=entries)))
    def test_check_apply_and_second_apply(self):
        self.assertEqual(apply_shared.integrate(self.repo,self.integration),7)
        self.assertFalse((self.integration/'backups').exists())
        self.assertEqual(apply_shared.integrate(self.repo,self.integration,True),7)
        for relative in apply_shared.ALLOWED:
            target=self.repo/relative
            self.assertEqual(target.read_bytes(),self.after)
            self.assertEqual(target.stat().st_mode&0o777,0o640)
            self.assertEqual((self.integration/'backups'/relative).read_bytes(),self.before)
        self.assertEqual(apply_shared.integrate(self.repo,self.integration,True),0)
    def test_source_conflict_prevents_all_writes(self):
        last=sorted(apply_shared.ALLOWED)[-1];(self.repo/last).write_bytes(b'new user edit')
        with self.assertRaisesRegex(ValueError,'Source changed since review'):
            apply_shared.integrate(self.repo,self.integration,True)
        for relative in apply_shared.ALLOWED-{last}:self.assertEqual((self.repo/relative).read_bytes(),self.before)
        self.assertFalse((self.integration/'backups').exists())
    def test_write_failure_rolls_back_completed_files(self):
        original=apply_shared.replace;calls=0
        def fail_second(path,raw,mode):
            nonlocal calls
            calls+=1
            if calls==2:raise OSError('simulated write failure')
            original(path,raw,mode)
        with patch.object(apply_shared,'replace',side_effect=fail_second):
            with self.assertRaisesRegex(OSError,'simulated'):
                apply_shared.integrate(self.repo,self.integration,True)
        for relative in apply_shared.ALLOWED:self.assertEqual((self.repo/relative).read_bytes(),self.before)
if __name__=='__main__':unittest.main()
