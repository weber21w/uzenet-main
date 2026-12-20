#!/usr/bin/env python3
"""Bind a fresh title smoke run to the unchanged package tested by the setup matrix.

Requires byte-identical deployed code and payload. This updates provenance;
it neither substitutes for a changed-game matrix run nor reruns gameplay.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import tempfile
from rom import ROOT,write_if_changed


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    directory=ROOT/'data/tests/stream-runtime';path=directory/'current-binding.json'
    previous=json.loads(path.read_text());assert previous['passed']
    matrix_path=directory/'report.json';matrix=json.loads(matrix_path.read_text())
    smoke_path=directory/'title-report.json';smoke=json.loads(smoke_path.read_text())
    assert matrix['passed'] and smoke['passed']
    elf=ROOT/'default/SpyVsSpy.elf';uze=ROOT/'default/SpyVsSpy.uze';uze_hash=h(uze)
    assert uze_hash==matrix['uze_sha256']==smoke['uze_sha256']==previous['uze_sha256'], 'Changed deployed package: rerun the full setup matrix'
    assert h(elf)==smoke['elf_sha256'], 'ELF changed since title smoke'
    assert all(h(ROOT/p)==v for p,v in smoke['sources'].items()), 'Smoke source binding is stale'
    with tempfile.TemporaryDirectory(prefix='spy-build-binding-') as temporary:
        program_path=Path(temporary)/'program.bin'
        subprocess.run([args.avr_prefix+'objcopy','-O','binary',str(elf),str(program_path)],check=True)
        program=program_path.read_bytes()
    assert 0<len(program)<=61440 and program==uze.read_bytes()[512:512+len(program)]
    program_hash=sha256(program).hexdigest()
    assert program_hash==previous['resident_program_sha256'], 'Changed resident program: rerun the full setup matrix'
    report=dict(passed=True,scope=__doc__,matrix_report_sha256=h(matrix_path),smoke_report_sha256=h(smoke_path),
        current_elf_sha256=h(elf),uze_sha256=uze_hash,resident_program_sha256=program_hash,
        current_elf_program_equals_matrix_tested_uze=True,current_sources_match_smoke_report=True,
        source_changes_since_matrix=sorted(p for p,v in smoke['sources'].items() if p in matrix['sources'] and matrix['sources'][p]!=v),
        source_additions_since_matrix=sorted(set(smoke['sources'])-set(matrix['sources'])),
        tool_sha256=h(Path(__file__)),
        note='Unselected backend additions do not change the deployed code/payload. ELF debug hashes may vary with assembler temporary names.')
    write_if_changed(path,json.dumps(report,indent=2)+'\n')
    print(f'PASS: fresh title smoke and identical matrix-tested UZE, {len(program)} program bytes')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
