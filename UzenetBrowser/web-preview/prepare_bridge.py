#!/usr/bin/env python3
"""Add the narrow browser route to the inspected production bridge source."""
from pathlib import Path
import argparse
import difflib
import hashlib
import json


def transform(text):
    replacements = [
        ('from unos_gateway import UnosCommands\n',
         'from unos_gateway import UnosCommands\nfrom uzeweb_gateway import UzewebCommands\n'),
        ('def authenticate(self, cookie, csrf, radio=False, unos=False, lobby=False):',
         'def authenticate(self, cookie, csrf, radio=False, unos=False, lobby=False, uzeweb=False):'),
        ('if not {"room.use", "ssh.use" if unos else "radio.use" if radio else "gameplay.use"}.issubset(set(user["permissions"])):\n            raise ValueError("Gameplay permission required")',
         'if not {"room.use", "browser.use" if uzeweb else "ssh.use" if unos else "radio.use" if radio else "gameplay.use"}.issubset(set(user["permissions"])):\n            if uzeweb:\n                raise GuestError("This account needs Room and Web browser permission.")\n            raise ValueError("Gameplay permission required")'),
        ('"fujinet-v1", "unos-v1", "uzespy-v1"):',
         '"fujinet-v1", "unos-v1", "uzespy-v1", "uzeweb-v1"):'),
        ('await ws.close(1008,"UNOS requires a signed-in account with SSH permission");return\n',
         'await ws.close(1008,"UNOS requires a signed-in account with SSH permission");return\n            if guest and protocol=="uzeweb-v1":\n                await ws.close(1008,"Web browser requires a signed-in account with browser permission");return\n'),
        ('protocol == "radio-v1", protocol == "unos-v1", lobby)',
         'protocol == "radio-v1", protocol == "unos-v1", lobby, uzeweb=protocol == "uzeweb-v1")'),
        ('"fujinet-v1", "unos-v1"):',
         '"fujinet-v1", "unos-v1", "uzeweb-v1"):'),
        ('fujinet=protocol == "fujinet-v1", unos=protocol == "unos-v1")',
         'fujinet=protocol == "fujinet-v1", unos=protocol == "unos-v1", uzeweb=protocol == "uzeweb-v1")'),
        ('fujinet=False, unos=False):\n        commands = UnosCommands()',
         'fujinet=False, unos=False, uzeweb=False):\n        commands = UzewebCommands() if uzeweb else UnosCommands()'),
        ("{'room.use','ssh.use' if unos else 'gameplay.use' if stud or farkle or holdem or connect_four or reversi or fujinet else 'radio.use'}",
         "{'room.use','browser.use' if uzeweb else 'ssh.use' if unos else 'gameplay.use' if stud or farkle or holdem or connect_four or reversi or fujinet else 'radio.use'}"),
    ]
    for old, new in replacements:
        count = text.count(old)
        if count != 1:
            raise ValueError(f'Expected one production bridge anchor, found {count}: {old[:90]}')
        text = text.replace(old, new, 1)
    compile(text, 'bridge.py', 'exec')
    return text


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('baseline', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    original = args.baseline.read_bytes()
    old = original.decode().replace('\r\n', '\n')
    new = transform(old)
    updated = new.replace('\n', '\r\n').encode() if b'\r\n' in original else new.encode()
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / 'bridge.py').write_bytes(updated)
    (args.output / 'bridge.patch').write_text(''.join(difflib.unified_diff(
        old.splitlines(True), new.splitlines(True), 'a/bridge.py', 'b/bridge.py')))
    (args.output / 'baseline.json').write_text(json.dumps({
        'before_sha256': hashlib.sha256(original).hexdigest(),
        'after_sha256': hashlib.sha256(updated).hexdigest(),
        'protocol': 'uzeweb-v1', 'permission': 'browser.use', 'tunnel': 11,
    }, indent=2) + '\n')


if __name__ == '__main__':
    main()
