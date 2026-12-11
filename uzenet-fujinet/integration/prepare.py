"""Prepare a pinned upstream checkout and a separate patched local build."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
FUJINET = ROOT/'fujinet'


def git(checkout, *args):
    return subprocess.check_output(['git', '-C', str(checkout), *args], text=True).strip()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--go', default='go')
    parser.add_argument('--game', choices=('fujitzee','battleship','5cardstud','fujirkle','texasholdem'), default='fujitzee')
    args = parser.parse_args()
    for tool in ('git', 'patch', args.go):
        if not shutil.which(tool):
            raise SystemExit('Required executable not found: '+tool)
    spec = json.loads((FUJINET/'sources.json').read_text())['servers'][args.game]
    checkout = FUJINET/'upstream'/spec['checkout']
    if checkout.exists():
        if not (checkout/'.git').is_dir():
            raise SystemExit('Existing upstream directory is not a Git checkout.')
        if git(checkout, 'remote', 'get-url', 'origin') != spec['repository']:
            raise SystemExit('Unexpected upstream origin; checkout preserved.')
        if git(checkout, 'status', '--porcelain'):
            raise SystemExit('Upstream checkout has local edits; preserve them before rebuilding.')
        if git(checkout, 'rev-parse', 'HEAD') != spec['commit']:
            raise SystemExit('Upstream revision differs from manifest; checkout preserved.')
    else:
        checkout.mkdir(parents=True)
        subprocess.run(['git', 'init', str(checkout)], check=True)
        git(checkout, 'remote', 'add', 'origin', spec['repository'])
        git(checkout, 'sparse-checkout', 'init', '--cone')
        git(checkout, 'sparse-checkout', 'set', spec['source'])
        git(checkout, 'fetch', '--depth=1', 'origin', spec['commit'])
        git(checkout, 'checkout', '--detach', 'FETCH_HEAD')
    destination = ROOT/'build/fujinet'/args.game
    destination.mkdir(parents=True, exist_ok=True)
    # Patch only a disposable copy, never the upstream checkout.
    with tempfile.TemporaryDirectory(prefix='uzenet-'+args.game+'-') as temp:
        source = Path(temp)/'server'
        shutil.copytree(checkout/spec['source'], source)
        main_source = source/'main.go'
        main_text = main_source.read_text()
        with main_source.open('w', newline='\n') as stream:
            stream.write(main_text)
        patch = FUJINET/'patches'/spec['patch']
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', str(patch)], cwd=source, check=True)
        binary = Path(temp)/(args.game+'-local')
        subprocess.run([args.go, 'build', '-tags', 'purego', '-o', str(binary), '.'], cwd=source, check=True)
        # Failed builds leave the previously built executable intact.
        shutil.copy2(binary, destination/(args.game+'-local.new'))
        (destination/(args.game+'-local.new')).replace(destination/(args.game+'-local'))
    (destination/'build-info.json').write_text(json.dumps(spec, indent=2)+'\n')
    print('Built local-only '+args.game+' from '+spec['commit'])
    print('Original upstream checkout is unchanged: '+str(checkout))


if __name__ == '__main__':
    main()
