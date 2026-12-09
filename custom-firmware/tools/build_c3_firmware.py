"""Build the isolated ESP32-C3 target in an activated ESP-IDF environment."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--checkout', type=Path, default=ROOT / 'upstream/esp-at-c3')
parser.add_argument('--jobs', type=int, default=4)
args = parser.parse_args()
if args.jobs<1:
    raise SystemExit('Build jobs must be positive')
tree = args.checkout.resolve()
lock = json.loads((ROOT / 'upstream.c3.lock.json').read_text())
for repo, revision in ((tree, lock['commit']), (tree / 'esp-idf', lock['sdk_commit'])):
    actual = subprocess.check_output(['git', '-C', str(repo), 'rev-parse', 'HEAD'], text=True).strip()
    if actual != revision:
        raise SystemExit('Unexpected source revision: ' + str(repo))
submodules = subprocess.check_output(['git', '-C', str(tree / 'esp-idf'),
    'submodule', 'status', '--recursive'], text=True)
if any(line and line[0] != ' ' for line in submodules.splitlines()):
    raise SystemExit('Initialize the pinned ESP-IDF submodules recursively first')
version_path = tree / 'esp-idf/version.txt'
version = 'v5.4.1-' + lock['sdk_commit'][:8] + '\n'
if not version_path.exists() or version_path.read_text() != version:
    version_path.write_text(version)
dependencies = (ROOT / 'firmware/c3/dependencies.lock').read_bytes()
dependency_path = tree / 'dependencies.lock'
if dependency_path.exists() and dependency_path.read_bytes() != dependencies:
    raise SystemExit('Managed component versions differ from the C3 lock')
if not dependency_path.exists():
    dependency_path.write_bytes(dependencies)
subprocess.check_call([sys.executable, str(ROOT / 'tools/apply_overlay.py'),
                       str(tree), '--target', 'esp32c3'])

env = os.environ.copy()
env.update(IDF_PATH=str(tree / 'esp-idf'), ESP_AT_PROJECT_PATH=str(tree),
           ESP_AT_PROJECT_PLATFORM='PLATFORM_ESP32C3', ESP_AT_MODULE_NAME='MINI-1',
           ESP_AT_PROJECT_BRANCH=lock['tag'], SILENCE='0',
           AT_EXT_MODULE_CFG=str(ROOT / 'firmware/c3'))
subprocess.check_call([sys.executable, str(tree / 'esp-idf/tools/idf.py'),
                       '-DIDF_TARGET=esp32c3', '-DCMAKE_DISABLE_FIND_PACKAGE_Git=TRUE',
                       '-DGIT_FOUND=FALSE', 'reconfigure'], cwd=tree, env=env)
subprocess.check_call(['cmake','--build',str(tree/'build'),'--parallel',str(args.jobs)],cwd=tree,env=env)
print('C3 build complete. This command does not flash or replace UNTool release payloads.')
