"""Run from the staged release on uzenet.us; update only its reviewed browser JS reference."""
from pathlib import Path
import hashlib
import json
import os
import sys

release = Path(__file__).resolve().parent
manifest = json.loads((release/'browser.json').read_text())
root = Path('/opt/uzenet/uzenet-site/try')
old_name = 'uzenet-merged-20261208.js'
new_name = 'uzenet-merged-20261214.js'
assert manifest['old_name'] == old_name and manifest['new_name'] == new_name
digest = lambda data: hashlib.sha256(data).hexdigest()
old = (root/old_name).read_bytes()
assert digest(old) == manifest['old_sha256'], 'Live JS changed; review before replacing its reference'
patched = (release/new_name).read_bytes()
assert digest(patched) == manifest['new_sha256']
original_html = (release/'browser-before.html').read_bytes()
assert digest(original_html) == manifest['html_before_sha256']
old_ref = (old_name+'?v=1').encode()
new_ref = (new_name+'?v=1').encode()
assert original_html.count(old_ref) == 1
new_html = original_html.replace(old_ref, new_ref)
assert digest(new_html) == manifest['html_after_sha256']
html = root/'index.html'
current = html.read_bytes()
assert current in (original_html, new_html), 'Live HTML changed; review before replacing its reference'
target = root/new_name
if target.exists():
    assert target.read_bytes() == patched, 'Browser target already has different bytes'
if '--check' in sys.argv:
    print(json.dumps(dict(validated=True, **manifest)))
    raise SystemExit(0)
backup = release/'browser-rollback.html'
if backup.exists():
    assert backup.read_bytes() == original_html
else:
    backup.write_bytes(original_html)
    backup.chmod(0o600)
if not target.exists():
    with target.open('xb') as output:
        output.write(patched)
    target.chmod(0o644)
    owner = (root/old_name).stat()
    os.chown(target, owner.st_uid, owner.st_gid)
if current != new_html:
    temp = root/'.gauntlet-match-status.html'
    with temp.open('xb') as output:
        output.write(new_html)
    owner = html.stat()
    temp.chmod(owner.st_mode & 0o777)
    os.chown(temp, owner.st_uid, owner.st_gid)
    os.replace(temp, html)
assert html.read_bytes() == new_html and target.read_bytes() == patched
report = dict(passed=True, script=new_name, sha256=digest(patched),
              html_sha256=digest(new_html), old_script_retained=True)
(release/'browser-publication.json').write_text(json.dumps(report, indent=2)+'\n')
print(json.dumps(report))
