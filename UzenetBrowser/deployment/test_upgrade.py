#!/usr/bin/env python3
"""Test deployment safety without root, network, systemd or production writes."""
from pathlib import Path
import json
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import upgrade

ROOT=Path(__file__).resolve().parent

class UpgradeTests(unittest.TestCase):
    def test_reviewed_remote_overlay_preserves_source_and_rejects_drift(self):
        with tempfile.TemporaryDirectory(prefix='uze-overlay-') as tmp:
            directory=Path(tmp);candidate=directory/'candidate';runtime=directory/'runtime'
            shutil.copytree(ROOT/'remote-baseline',candidate)
            shutil.copytree(ROOT/'remote-baseline',runtime)
            upgrade.apply_overlay(candidate,directory/'new',ROOT/'overlay',ROOT/'overlay-manifest.json',runtime)
            manifest=json.loads((ROOT/'overlay-manifest.json').read_text())
            for item in manifest['files']:
                self.assertEqual(upgrade.sha(directory/'new'/item['path']),item['after_sha256'])
                self.assertEqual(upgrade.sha(candidate/item['path']),item['before_sha256'])
            (runtime/'uzenet-api/account_store.py').write_text('concurrent production change')
            with self.assertRaisesRegex(RuntimeError,'Production changed'):
                upgrade.apply_overlay(candidate,directory/'rejected',ROOT/'overlay',ROOT/'overlay-manifest.json',runtime)
    def test_payload_checksum_mismatch_is_rejected(self):
        with tempfile.TemporaryDirectory(prefix='uze-payload-') as tmp:
            directory=Path(tmp);shared=directory/'shared';shutil.copytree(ROOT/'overlay',shared)
            (shared/'uzenet-room/uzenet-room-server.h').write_text('bad upload')
            with self.assertRaisesRegex(RuntimeError,'checksum mismatch'):
                upgrade.apply_overlay(ROOT/'remote-baseline',directory/'new',shared,ROOT/'overlay-manifest.json',ROOT/'remote-baseline')
    def test_failed_activation_restores_files_and_previous_project(self):
        with tempfile.TemporaryDirectory(prefix='uze-rollback-') as tmp:
            directory=Path(tmp);release=directory/'release';release.mkdir()
            target=directory/'existing';target.write_text('old runtime');target.chmod(0o640)
            new=directory/'new';new.write_text('new runtime');new.chmod(0o644)
            added=directory/'added';link=directory/'browser';link.mkdir();(link/'old').write_text('previous project')
            project=release/'UzenetBrowser';project.mkdir()
            state={'phase':'prepared','services':{unit:{'active':'active' if unit!=upgrade.UNITS[-1] else 'inactive','enabled':'disabled'} for unit in upgrade.UNITS},
                   'changes':[{'target':str(target),'new':str(new),'before':upgrade.sha(target)},
                              {'target':str(added),'new':str(new),'before':None}]}
            fake_run=lambda *args,**kwargs:subprocess.CompletedProcess(args[0],0)
            with patch.object(upgrade,'BROWSER_LINK',link),patch.object(upgrade,'run',side_effect=fake_run),patch.object(upgrade.subprocess,'run',side_effect=fake_run),patch.object(upgrade,'status',return_value='active'),patch.object(upgrade.urllib.request,'urlopen') as http,patch.object(upgrade,'runtime_check',side_effect=RuntimeError('canary failed')):
                http.return_value.__enter__.return_value.status=200
                with self.assertRaisesRegex(RuntimeError,'canary failed'):upgrade.activate(release,state)
            self.assertEqual(target.read_text(),'old runtime');self.assertEqual(target.stat().st_mode&0o777,0o640)
            self.assertFalse(added.exists());self.assertFalse(link.is_symlink())
            self.assertEqual((link/'old').read_text(),'previous project');self.assertEqual(state['phase'],'rolled-back')

if __name__=='__main__':unittest.main(verbosity=2)
