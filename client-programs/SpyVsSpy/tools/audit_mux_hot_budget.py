#!/usr/bin/env python3
"""Size fixed-source-ZP specialization plus native outlining. No game package.

The source base must be the configured spy_oam symbol. This partial link keeps
all preceding game/audio/MUX roots and exact timed objects. Missing production
services still trap; a size result alone cannot qualify gameplay.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from build_outlined import eligible
from hot_source_selection import fixed_source,flow_source
from native_hot_state import specialize
from native_outline_extended import outline
from rom import ROOT,source_rom,write_if_changed


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    parent=ROOT/'data/tests/mux-game-budget/report.json';baseline=json.loads(parent.read_text())
    assert baseline['passed']
    originals=list(baseline['candidate_objects']['factored-source'])
    for path in originals:assert h(path)==baseline['candidate_objects']['factored-source'][path]
    selected=[p for p in originals if Path(p).name.split('-')[0].isdigit() and p.endswith('-factored.o')
        and eligible(baseline['objects'][int(Path(p).name.split('-')[0])]['source'])]
    source_paths={p:baseline['objects'][int(Path(p).name.split('-')[0])]['source'] for p in originals
        if Path(p).name.split('-')[0].isdigit()}
    flow=[p for p in originals if p in source_paths and flow_source(source_paths[p]) or
          Path(p).name in ('pointers-factored.o','compact-source-abi.o','compact_native_helpers-factored.o')]
    directory=ROOT/'data/tests/mux-game-hot'
    fixed=[p for p in selected if fixed_source(source_paths[p])]
    hot,hot_report=specialize(originals,selected,flow,directory/'hot',fixed_source=fixed)
    paired=dict(zip(originals,hot));outline_inputs=[paired[p] for p in selected]
    outputs,outline_report=outline(outline_inputs,directory/'outlined')
    replacements=dict(zip(outline_inputs,outputs));linked=[replacements.get(p,p) for p in hot]
    original=ROOT/'data/tests/mux-game-outlined/report.json';prior=json.loads(original.read_text())
    elf=directory/'hot.elf';command=list(prior['link_command'])
    mapping=dict(zip(prior['objects'],linked))
    # Both parent links retain the same object order. Use the explicit original
    # list, not a glob which could pick up abandoned intermediate objects.
    assert len(prior['objects'])==len(linked)
    command=[mapping.get(part,part) for part in command]
    command=[str(elf) if part==str(original.parent/'outlined.elf') else
        '-Wl,-Map='+str(elf.with_suffix('.map')) if part=='-Wl,-Map='+str(original.parent/'outlined.map') else part for part in command]
    subprocess.run(command,cwd=ROOT/'default',check=True)
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    assert set(prior['roots'])<=set(symbols)
    assert symbols['__bss_end']&65535==0x3d8 and symbols['spy_oam']&65535==0x2d8
    assert symbols['mux_fg_cache']&65535==0x400 and symbols['mux_lut']&65535==0xb00
    sections={p[0]:int(p[1]) for line in subprocess.check_output([args.avr_prefix+'size','-A',str(elf)],text=True).splitlines()
              if len(p:=line.split())==3 and p[0].startswith('.')}
    size=sections.get('.text',0)+sections.get('.data',0)
    untouched={p:h(p) for p in originals if p not in selected}
    assert all(p in linked for p in untouched), 'Protected object changed'
    report=dict(passed=True,scope=__doc__,rom_sha256=h(source_rom()),baseline_report_sha256=h(parent),
        prior_outlined_report_sha256=h(original),program_bytes=size,program_limit=61440,
        program_fits=size<=61440,bytes_over_limit=max(0,size-61440),roots=prior['roots'],
        fixed_source_zp='spy_oam',source_zp_address=0x2d8,hot_access_sites=len(hot_report['sites']),
        outlined_helpers=len(outline_report['helpers']),protected_objects=untouched,
        objects={p:h(p) for p in linked},link_command=command,elf_sha256=h(elf),
        tool_sha256=h(Path(__file__)),hot_manifest_sha256=h(directory/'hot/manifest.json'),
        outline_manifest_sha256=h(directory/'outlined/manifest.json'),
        execution_verified=False,production_timing_verified=False,complete_game_fit_verified=False,packaged=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'Fixed hot-state native integration: {size}/61440 bytes; {len(hot_report["sites"])} direct accesses; no package',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
