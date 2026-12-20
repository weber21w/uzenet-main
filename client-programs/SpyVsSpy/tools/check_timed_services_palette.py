#!/usr/bin/env python3
"""Supplement the bound service corpus with the source CMP-N $8F corner.

Reuse the unchanged full comparison harness with one explicit vector factory.
The wrapper and selected state are bound in the supplemental report. This
does not alter or relabel the preceding 815-case proof.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import check_timed_services as suite
from rom import ROOT,Rom,source_rom,write_if_changed


def main(args):
    d=ROOT/'data/tests/timed-services';baseline=json.loads((d/'report.json').read_text())
    baseline_images={ext:(d/('timed-services.'+ext)).read_bytes() for ext in ('elf','hex','uze')}
    assert sha256(baseline_images['elf']).hexdigest()==baseline['fixture_elf_sha256'],'Run the full service corpus first'
    vector=next(row for row in suite.cases(Rom.read(source_rom())) if row['name']=='clear-high-palette-bytes')
    state=bytearray(vector['before']);state[0x55a]=state[0x56a]=0x8f
    vector={**vector,'name':'palette-edge-8f','before':bytes(state)}
    wrapper_sha=sha256(Path(__file__).read_bytes()).hexdigest()
    # An explicit alternate host input set, not a runtime instruction/timing
    # provider. All ROM execution, native work, clocks and comparisons stay in
    # the already bound harness.
    suite.cases=lambda rom:[vector]
    args.limit=None;args.match='palette-edge-8f'
    try:
        suite.main(args)
        report=json.loads((d/'quick-report.json').read_text())
        for ext in baseline_images:
            write_if_changed(d/'palette-image'/('timed-services.'+ext),(d/('timed-services.'+ext)).read_bytes())
    finally:
        # AVR GCC's temporary object names can change ELF debug/file symbols
        # without changing executable bytes. Keep both checked ELF witnesses.
        for ext,raw in baseline_images.items():write_if_changed(d/('timed-services.'+ext),raw)
    assert sha256(Path(__file__).read_bytes()).hexdigest()==wrapper_sha
    report['sources'][str(Path(__file__).resolve())]=wrapper_sha
    report['vector_factory_sha256']=wrapper_sha
    report['vector_source_ram_sha256']=sha256(vector['before']).hexdigest()
    report['supplemental_scope']=__doc__
    assert report['cases']==1 and report['results'][0]['name']=='palette-edge-8f'
    for pc in (0xfe7a,0xfe84,0xfe90,0xfe91,0xfe93,0xfe96,0xfe97,0xfe98,0xfe9a,0xfe9d):
        assert pc in report['source_pcs'],hex(pc)
    assert [0xfe78,False] in report['branch_outcomes'] and [0xfe82,False] in report['branch_outcomes']
    write_if_changed(d/'palette-edge.json',json.dumps(report,indent=2)+'\n')
    print('PASS: source palette $8F corner, both subtraction paths and complete fade/clear',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('emulator','kernel','packrom'):p.add_argument('--'+n,required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
