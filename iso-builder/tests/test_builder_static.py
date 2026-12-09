#!/usr/bin/env python3
from __future__ import annotations
import json, subprocess, sys
from pathlib import Path

builder=Path(sys.argv[1]).resolve()
stage=Path(sys.argv[2]).resolve()

user_data=(stage/'nocloud/user-data').read_text()
assert '#cloud-config' in user_data
assert 'autoinstall:' in user_data
assert 'version: 1' in user_data
assert 'interactive-sections:' in user_data
assert '- "*"' in user_data
assert '/cdrom/uzenet/payload/' in user_data
assert 'install-stage.sh' in user_data

meta=(stage/'nocloud/meta-data').read_text()
assert 'instance-id:' in meta

payload=stage/'payload'
manifest=json.loads((payload/'build-manifest.json').read_text())
assert manifest['schema']==1
assert manifest['ubuntu_version']=='26.04'
assert manifest['architecture']=='amd64'
for name in ('uzenet-master.tar.gz','install-stage.sh','uzenet-setup','uzenet-iso-info','install-media.env'):
    assert name in manifest['files'], name
    assert (payload/name).is_file(), name

for script in ('build-uzenet-server-iso.sh','verify-uzenet-server-iso.sh','templates/install-stage.sh','templates/uzenet-setup','templates/uzenet-iso-info'):
    subprocess.run(['bash','-n',str(builder/script)],check=True)

# Ensure the payload really includes the current UzeNet core installer.
out=subprocess.check_output(['tar','-tzf',str(payload/'uzenet-master.tar.gz')],text=True)
assert 'uzenet-master/install-uzenet-core.sh\n' in out
assert 'uzenet-master/uzenet-room/' in out
approved=json.loads((builder/'ubuntu-approved.json').read_text())
assert approved['version']=='26.04'
assert approved['architecture']=='amd64'
assert approved['iso_name']=='ubuntu-26.04-live-server-amd64.iso'
assert len(approved['sha256'])==64
assert (builder/'update-md5.py').is_file()

print('PASS: UzeNet ISO autoinstall payload and shell syntax')
