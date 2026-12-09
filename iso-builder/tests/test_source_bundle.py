#!/usr/bin/env python3
"""Exercise source selection and leaked-key rejection with adversarial fixtures."""
import importlib.util
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile

script = Path(__file__).resolve().parents[2] / 'tools/build_core_source_bundle.py'
spec = importlib.util.spec_from_file_location('bundle', script)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
with tempfile.TemporaryDirectory() as temporary:
    root = Path(temporary) / 'source'
    root.mkdir()
    for name in module.ROOT_FILES:
        (root / name).write_text('fixture\n')
    fixtures = {
        'uzenet-room/main.c': 'int main(void) { return 0; }\n',
        'uzenet-radio/audio.c': '/* keep radio */\n',
        'uzenet-api/tests/test_example.py': 'print("test")\n',
        'uzenet-room/build/secret.json': '{"secret": "never ship"}',
        'build/private.key': 'private',
        'uzenet-room/private.key': 'private',
        'uzenet-room/accounts.db': 'database',
        'uzenet-room/.env': 'SECRET=example',
        'uzenet-phone/server.c': '/* optional service */\n',
        'uzenet-radio.before-info/old.c': '/* obsolete */\n',
    }
    for name, content in fixtures.items():
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content)
    def build(name, profile='lightweight', success=True):
        output = Path(temporary) / name
        result = subprocess.run([sys.executable, str(script), str(output),
                                 '--source', str(root), '--profile', profile],
                                capture_output=True, text=True)
        assert (result.returncode == 0) == success, result.stderr
        return output
    first = build('one.tgz')
    second = build('two.tgz')
    assert first.read_bytes() == second.read_bytes()
    with tarfile.open(first) as archive:
        names = archive.getnames()
        assert 'uzenet-core/uzenet-radio/audio.c' in names
        assert 'uzenet-core/uzenet-api/tests/test_example.py' in names
        assert not any('secret' in n or n.endswith(('.key', '.db', '.env')) for n in names)
        assert not any('uzenet-phone' in n or 'before-info' in n for n in names)
        assert archive.getmember('uzenet-core/install-uzenet-core.sh').mode == 0o755
    with tarfile.open(build('dev.tgz', 'development')) as archive:
        assert 'uzenet-core/uzenet-phone/server.c' in archive.getnames()
    (root / 'uzenet-room/leaked.txt').write_text(
        '-----BEGIN PRIVATE KEY-----\n' + 'A' * 64 + '\n-----END PRIVATE KEY-----\n')
    build('rejected.tgz', success=False)
print('PASS: reproducible source bundles, runtime preservation, cache/credential exclusions, private-key rejection')
