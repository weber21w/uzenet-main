#!/usr/bin/env python3
"""Preview safety tests without root, remote calls or production writes."""
from pathlib import Path
import json,subprocess,tempfile,unittest
from unittest.mock import patch
import upgrade_preview as u

class PreviewTests(unittest.TestCase):
    def frontend(self,root):
        source=root/'input';source.mkdir()
        for name in u.PUBLIC_ASSETS:(source/name).write_text(name)
        for name in ('test_frontend.cjs','proof.png','server.key'):(source/name).write_text('never publish')
        manifest=root/'manifest.json'
        manifest.write_text(json.dumps({'protocol':'uzeweb-v1','room_rom_id':'UZWEB001','public_files':{name:u.sha(source/name) for name in u.PUBLIC_ASSETS}}))
        return source,manifest
    def test_public_allowlist_and_checksum_pin(self):
        with tempfile.TemporaryDirectory(prefix='uze-preview-assets-') as tmp:
            root=Path(tmp);source,manifest=self.frontend(root)
            hashes=u.verify_frontend(source,manifest);u.stage_public(source,hashes,root/'public')
            self.assertEqual({path.name for path in (root/'public').iterdir()},u.PUBLIC_ASSETS)
            self.assertEqual((root/'public').stat().st_mode&0o777,0o755)
            self.assertTrue(all(path.stat().st_mode&0o777==0o644 for path in (root/'public').iterdir()))
            (source/'app.js').write_text('upload changed')
            with self.assertRaisesRegex(RuntimeError,'checksum mismatch'):u.verify_frontend(source,manifest)
            metadata=json.loads(manifest.read_text());metadata['public_files']['server.key']=u.sha(source/'server.key');manifest.write_text(json.dumps(metadata))
            with self.assertRaisesRegex(RuntimeError,'eight allowed'):u.verify_frontend(source,manifest)
    def fixture(self,root):
        release=root/'release';release.mkdir();(release/'UzenetBrowser').mkdir()
        source,manifest=self.frontend(root);u.stage_public(source,u.verify_frontend(source,manifest),release/'frontend')
        (release/'frontend-manifest.json').write_bytes(manifest.read_bytes())
        previous=root/'previous';previous.mkdir();(previous/'UzenetBrowser').mkdir()
        project=root/'project';project.symlink_to(previous/'UzenetBrowser');frontend=root/'site-browser'
        bridge=root/'live-bridge.py';bridge.write_text('previous bridge');bridge.chmod(0o640)
        new=root/'new-bridge.py';new.write_text('new bridge');gateway=root/'new-gateway.py';gateway.write_text('new gateway');added=root/'live-gateway.py'
        state={'kind':'browser-preview','phase':'prepared','services':{unit:'active' for unit in u.UNITS},'frontend_sha256':u.verify_frontend(source,manifest),
               'project_link':u.link_state(project),'frontend_link':u.link_state(frontend),
               'changes':[{'target':str(bridge),'new':str(new),'before':u.sha(bridge),'after':u.sha(new)},
                          {'target':str(added),'new':str(gateway),'before':None,'after':u.sha(gateway)}]}
        return release,project,frontend,bridge,added,previous,state
    def test_failed_canary_restores_bridge_links_and_only_restarts_two_services(self):
        with tempfile.TemporaryDirectory(prefix='uze-preview-rollback-') as tmp:
            release,project,frontend,bridge,gateway,previous,state=self.fixture(Path(tmp));calls=[]
            def run(command,**_):calls.append(command);return subprocess.CompletedProcess(command,0)
            with patch.object(u,'PROJECT_LINK',project),patch.object(u,'FRONTEND_LINK',frontend),patch.object(u,'status',return_value='active'),patch.object(u,'run',side_effect=run),patch.object(u,'runtime_canary',side_effect=RuntimeError('canary failed')):
                with self.assertRaisesRegex(RuntimeError,'canary failed'):u.activate(release,state)
            self.assertEqual(bridge.read_text(),'previous bridge');self.assertEqual(bridge.stat().st_mode&0o777,0o640)
            self.assertFalse(gateway.exists());self.assertFalse(frontend.exists())
            self.assertEqual(project.resolve(),previous/'UzenetBrowser');self.assertEqual(state['phase'],'rolled-back')
            self.assertEqual({command[-1] for command in calls},set(u.UNITS))
    def test_unchanged_bridge_restarts_only_web_service(self):
        with tempfile.TemporaryDirectory(prefix='uze-preview-server-only-') as tmp:
            release,project,frontend,bridge,gateway,previous,state=self.fixture(Path(tmp));calls=[]
            for item in state['changes']:
                target=Path(item['target']);target.write_bytes(Path(item['new']).read_bytes())
                item['before']=item['after']
            def run(command,**_):calls.append(command);return subprocess.CompletedProcess(command,0)
            with patch.object(u,'PROJECT_LINK',project),patch.object(u,'FRONTEND_LINK',frontend),patch.object(u,'status',return_value='active'),patch.object(u,'run',side_effect=run),patch.object(u,'runtime_canary'):
                u.activate(release,state)
            self.assertEqual([command[-1] for command in calls],['uzenet-web.service'])
            self.assertEqual(state['phase'],'active')

    def test_drift_after_preparation_is_rejected_before_changes(self):
        with tempfile.TemporaryDirectory(prefix='uze-preview-drift-') as tmp:
            release,project,frontend,bridge,gateway,previous,state=self.fixture(Path(tmp))
            bridge.write_text('concurrent production update')
            with patch.object(u,'PROJECT_LINK',project),patch.object(u,'FRONTEND_LINK',frontend),patch.object(u,'run') as run:
                with self.assertRaisesRegex(RuntimeError,'Bridge changed'):u.activate(release,state)
                run.assert_not_called()
            self.assertFalse(gateway.exists());self.assertEqual(project.resolve(),previous/'UzenetBrowser')
    def test_reused_dependencies_must_match_installed_versions(self):
        with tempfile.TemporaryDirectory(prefix='uze-preview-deps-') as tmp:
            root=Path(tmp);project=root/'new';previous=root/'previous'
            old=previous/'UzenetBrowser/server';new=project/'server'
            package={'dependencies':{'playwright':'1.64.1'},'engines':{'node':'>=20'}}
            for server in (old,new):
                server.mkdir(parents=True);(server/'requirements.txt').write_text('Pillow==11.3.0\n');(server/'package.json').write_text(json.dumps(package))
            for name in ('playwright','playwright-core'):
                directory=old/'node_modules'/name;directory.mkdir(parents=True);(directory/'package.json').write_text('{"version":"1.64.1"}')
            with patch.object(u.subprocess,'check_output',side_effect=['11.3.0\n','v24.24.0\n']):u.verify_dependencies(project,previous)
            (old/'node_modules/playwright-core/package.json').write_text('{"version":"1.64.0"}')
            with patch.object(u.subprocess,'check_output') as command:
                with self.assertRaisesRegex(RuntimeError,'Playwright version'):u.verify_dependencies(project,previous)
                command.assert_not_called()

if __name__=='__main__':unittest.main(verbosity=2)
