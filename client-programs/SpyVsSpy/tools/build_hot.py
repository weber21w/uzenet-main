"""Build source oracle fixtures with fixed hot-RAM access specialization."""
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from build_outlined import build as initial_build,eligible
from hot_source_selection import fixed_source,flow_source
from native_hot_state import specialize
from native_outline_extended import outline
from rom import ROOT,write_if_changed


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def build(args,name,sources,extra=()):
    elf,_=initial_build(args,name,sources,extra)
    directory=elf.parent;metadata=directory/'build.json'
    initial=json.loads(metadata.read_text())
    write_if_changed(directory/'base-build.json',json.dumps(initial,indent=2)+'\n')
    records=initial['original_objects']
    paths=[r['object'] for r in records]+[str(directory/'obj/pointers.o')]
    selected=[r['object'] for r in records if eligible(r['source'])]
    fixed=[r['object'] for r in records if eligible(r['source']) and fixed_source(r['source'])]
    flow=[r['object'] for r in records if flow_source(r['source'])]+[str(directory/'obj/pointers.o')]
    hot,hot_report=specialize(paths,selected,flow,directory/'hot',fixed_source=fixed)
    paired=dict(zip(paths,hot));inputs=[paired[p] for p in selected]
    outputs,outline_report=outline(inputs,directory/'hot-outlined')
    replaced=dict(zip(inputs,outputs));linked=[replaced.get(p,p) for p in hot]
    command=list(initial['link_command']);previous=list(initial['selected_objects'])
    assert len(previous)==len(linked)
    mapping=dict(zip(previous,linked));command=[mapping.get(p,p) for p in command]
    subprocess.run(command,cwd=ROOT/'default',check=True)
    subprocess.run([args.avr_prefix+'objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
    subprocess.run([str(Path(args.packrom).resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),
        '../gameinfo.properties'],cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    needs_zp=any(site['kind']!='direct_constant' for site in hot_report['sites'])
    if needs_zp:assert 'spy_oam' in symbols and (symbols['spy_oam']&65535)>=0x100
    write_if_changed(metadata,json.dumps(dict(tool_sha256=h(Path(__file__)),
        base_build_sha256=h(directory/'base-build.json'),hot_tool_sha256=h(ROOT/'tools/native_hot_state.py'),
        edits_tool_sha256=h(ROOT/'tools/native_edits.py'),selection_sha256=h(ROOT/'tools/hot_source_selection.py'),
        outliner_extension_sha256=h(ROOT/'tools/native_outline_extended.py'),
        hot_manifest_sha256=h(directory/'hot/manifest.json'),outline_manifest_sha256=h(directory/'hot-outlined/manifest.json'),
        selected_objects={p:h(p) for p in linked},elf_sha256=h(elf),link_command=command,
        hot_sites=len(hot_report['sites']),outlined_helpers=len(outline_report['helpers']),
        required_source_zp='spy_oam' if needs_zp else None,
        source_zp_address=(symbols['spy_oam']&65535) if needs_zp else None,
        source_routines_removed=False,production_timing_qualified=False),indent=2)+'\n')
    return elf,symbols
