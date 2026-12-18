#!/usr/bin/env python3
"""Build staged shared-service changes in a temporary merged tree, then test.

Only fixture Unix socketpairs and an in-memory account DB are used. No daemon,
installed account database, credential, or parent repository file is changed.
"""
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
sys.dont_write_bytecode=True
ROOT=Path(__file__).resolve().parents[1]
REPO=ROOT.parent
INTEGRATION=ROOT/"integration"

def run(command):
    result=subprocess.run(list(map(str,command)),text=True,capture_output=True,timeout=30)
    if result.returncode:raise AssertionError(f"Command failed: {command}\n{result.stdout}\n{result.stderr}")
    return result.stdout

def overlay(destination,entries):
    changed={item["path"] for item in entries}
    def merge(relative):
        source=REPO/relative;target=destination/relative
        if str(relative) in changed:shutil.copyfile(INTEGRATION/"staged"/relative,target)
        elif str(relative)=="." or any(path.startswith(str(relative)+"/") for path in changed):
            target.mkdir(exist_ok=True)
            for child in source.iterdir():merge(child.relative_to(REPO))
        else:target.symlink_to(source,target_is_directory=source.is_dir())
    merge(Path("."))

class SharedBrowserIntegration(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.manifest=json.loads((INTEGRATION/"manifest.json").read_text())
        for item in cls.manifest["files"]:
            source=REPO/item["path"];staged=INTEGRATION/"staged"/item["path"]
            assert hashlib.sha256(source.read_bytes()).hexdigest() in (item["before_sha256"],item["after_sha256"]),f"shared source changed: {source}"
            assert hashlib.sha256(staged.read_bytes()).hexdigest()==item["after_sha256"]
        cls.temporary=tempfile.TemporaryDirectory(prefix="uze-browser-shared-")
        cls.work=Path(cls.temporary.name);cls.merged=cls.work/"repo";cls.merged.mkdir()
        overlay(cls.merged,cls.manifest["files"])
        room=cls.merged/"uzenet-room";identity=cls.merged/"uzenet-identity"
        flags=["gcc","-std=gnu11","-O2","-Wall","-Wextra","-Werror","-pthread"]
        libs=[identity/"uzenet-identity-client.c",cls.merged/"uzenet-audit/native.c","-lssl","-lcrypto","-lsqlite3"]
        defs=["-DUZENET_UNFS_ENABLED=1","-DUZENET_SUPPORT_ENABLED=1"]
        run([*flags,*defs,room/"uzenet-room-server.c",*libs,"-o",cls.work/"room-daemon"])
        run([*flags,identity/"uzenet-identity-server.c","-lcrypto","-lsqlite3","-o",cls.work/"identity-daemon"])
        run([*flags,"-I",identity,INTEGRATION/"identity_contract.c","-lcrypto","-lsqlite3","-o",cls.work/"identity-contract"])
        run([*flags,*defs,"-I",room,INTEGRATION/"room_contract.c",*libs,"-o",cls.work/"room-contract"])

    @classmethod
    def tearDownClass(cls):cls.temporary.cleanup()

    def test_real_identity_and_room_routing(self):
        masks=run([self.work/"identity-contract"]).split();self.assertEqual(len(masks),3)
        output=run([self.work/"room-contract",*masks]);self.assertIn("PASS:",output);print(output.strip())

    def test_admin_permission_registration_has_safe_browser_default(self):
        path=self.merged/"uzenet-api/account_store.py"
        spec=importlib.util.spec_from_file_location("staged_browser_accounts",path)
        module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
        self.assertIn("browser.use",module.KNOWN_PERMISSIONS)
        self.assertEqual(module.DEFAULT_PERMISSIONS,("room.use","radio.use","chat.use","gameplay.use",
                         "matchmaking.use","sideload.use","updater.use","lichess.use","roms.download","scores.submit",
                         "browser.use"))
        for permission in ("phone.use","external.proxy","ssh.use","developer.upload","admin.access"):
            self.assertNotIn(permission,module.DEFAULT_PERMISSIONS)
        for relative in ("uzenet-site/admin/admin.js","uzenet-site/account.js"):
            self.assertIn('"browser.use":"Web browser"',(self.merged/relative).read_text())

    def test_staged_line_endings_and_contract(self):
        self.assertEqual((self.manifest["tunnel"],self.manifest["permission"],self.manifest["permission_bit"]),(11,"browser.use","0x00008000"))
        for entry in self.manifest["files"]:
            raw=(INTEGRATION/"staged"/entry["path"]).read_bytes()
            if entry["line_endings"]=="CRLF":self.assertEqual(raw.count(b"\n"),raw.count(b"\r\n"))
            else:self.assertNotIn(b"\r\n",raw)

if __name__=="__main__":unittest.main(verbosity=2)
