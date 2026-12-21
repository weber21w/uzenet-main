"""Integrated cartridge policy against production ESP request handling."""
from pathlib import Path
import argparse
import json
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--firmware', type=Path, required=True)
    parser.add_argument('--out', type=Path, default=ROOT/'build/uzenet-integration')
    args = parser.parse_args()
    fw = args.firmware.resolve()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    binary = out/'online-endpoint'
    sources = [fw/('src/un_'+n+'.c') for n in
               ('wire', 'endpoint', 'services', 'game', 'client', 'direct',
                'relay', 'pace', 'oob', 'round', 'scores')]
    subprocess.run(['cc', '-std=gnu99', '-O2', '-Wall', '-Wextra',
                    '-DGAUNTLET_DIAGNOSTICS=1', '-DGAUNTLET_BL5=1', '-I'+str(ROOT/'tests/net-host'),
                    '-I'+str(ROOT), '-I'+str(fw/'include'), '-I'+str(fw/'client'),
                    str(ROOT/'tests/online_endpoint.c'), str(ROOT/'network/snapshot.c'),
                    str(fw/'client/un_minimal.c'), *map(str, sources),
                    str(fw/'tests/relay_crypto.c'), '-lcrypto', '-o', str(binary)],
                   check=True)
    outputs = []
    for mode in range(12):
        result = subprocess.run([str(binary), str(mode)], text=True,
                                capture_output=True, timeout=60)
        print(result.stdout, end='', flush=True)
        print(result.stderr, end='', flush=True)
        result.check_returncode()
        outputs.append(result.stdout)
    (out/'online-endpoint.json').write_text(
        json.dumps(dict(passed=True, output=outputs), indent=2)+'\n')


if __name__ == '__main__':
    main()
