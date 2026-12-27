"""Storage-only fixtures; native cartridge boot is checked by the AVR suites."""
import hashlib
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/port'


def main():
    binary = OUT / 'storage-test'
    subprocess.run(['cc', '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-DPF_USE_LSEEK=1', '-I' + str(ROOT / 'vendor/petitfatfs'),
                    str(ROOT / 'tools/storage_test.c'),
                    str(ROOT / 'vendor/petitfatfs/pff.c'), '-o', str(binary)], check=True)
    result = subprocess.check_output([str(binary)], text=True).strip()
    symbols = subprocess.check_output(['avr-nm', str(OUT / 'OPWOLF.elf')], text=True)
    names = {line.split()[-1] for line in symbols.splitlines()}
    assert 'pf_open_root_sfn' in names and 'pf_open' not in names
    assert not {'follow_path', 'create_name'} & names
    report = {'status': 'passed',
              'uze_sha256': hashlib.sha256((OUT / 'OPWOLF.UZE').read_bytes()).hexdigest(),
              'scope': 'Host FAT16/FAT32 storage fixtures and linked-symbol checks; not gameplay or board qualification',
              'result': result, 'generic_path_parser_removed': True}
    (OUT / 'storage-checks.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
