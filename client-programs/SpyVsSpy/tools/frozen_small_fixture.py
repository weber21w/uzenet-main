"""Keep one checked small-sequence fixture across bounded verification jobs."""
from hashlib import sha256
import json
from pathlib import Path
import re
import shutil
import subprocess
from build_small import build
from summarize_lookup_integration import check_base
from native_short_branches import verify as verify_branches
from verify_native_outline_late import verify as verify_late
from verify_native_outline_small import verify as verify_small
from rom import ROOT, write_if_changed


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def frozen_build(args,name,sources,extra,properties=None):
    directory=ROOT/'data/tests'/name;frozen=directory/'frozen';manifest=frozen/'manifest.json'
    signature=dict(sources=[str((ROOT/p).resolve()) for p in sources],flags=list(extra),
        avr_prefix=args.avr_prefix,kernel=str(Path(args.kernel).resolve()),packrom_sha256=h(args.packrom),properties_sha256=h(properties) if properties else None)
    valid=False
    if manifest.exists():
        r=json.loads(manifest.read_text())
        valid=(r['tool_sha256']==h(__file__) and r['signature']==signature and
            all(Path(p).is_file() and h(p)==digest for p,digest in r['inputs'].items()) and
            all((frozen/p).is_file() and h(frozen/p)==digest for p,digest in r['images'].items()))
    if not valid:
        elf,_=build(args,name,sources,extra)
        if properties:
            subprocess.run([str(Path(args.packrom).resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),str(Path(properties).resolve())],cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        check_base(directory,directory/'base-build.json')
        verify_branches(directory/'branches/manifest.json');verify_late(directory/'late/manifest.json');verify_small(directory/'small/manifest.json')
        inputs={}
        def add(path):
            p=Path(path).resolve();inputs[str(p)]=h(p)
        for p in ('tools/frozen_small_fixture.py','tools/build_small.py','tools/native_outline_small.py','tools/verify_native_outline_small.py','tools/build_late.py','tools/build_short.py',
                'tools/native_outline_late.py','tools/verify_native_outline_late.py','tools/native_short_branches.py',
                'tools/check_mainloop.py','tools/check_audio.py','gameinfo.properties','data/SpyVsSpy.dat'):
            add(ROOT/p)
        if properties:add(properties)
        for filename in ('build.json','late-build.json','short-build.json','base-build.json'):
            path=directory/filename;add(path);metadata=json.loads(path.read_text())
            for p in metadata['selected_objects']:add(p)
            for p in metadata.get('tool_dependencies',{}):add(ROOT/p)
            for record in metadata.get('original_objects',()):
                for key in ('source','compiled_source','object'):add(record[key])
                for preprocessed in record['preprocess']:
                    for p in preprocessed['dependencies']:add(p)
                for filename in re.findall(r'\.incbin\s+"([^"]+)"',Path(record['source']).read_text()):
                    add(ROOT/'default'/filename)
        for sub in ('hot','outlined','branches','late','small','lookups'):
            add(directory/sub/'manifest.json')
        for p in (directory/'native').glob('*'):
            if p.suffix in ('.S','.json'):add(p)
        for record in json.loads((directory/'lookups/manifest.json').read_text())['sources']:
            add(record['generated'])
            for table in record['tables']:add(table['extracted'])
        frozen.mkdir(parents=True,exist_ok=True)
        images={}
        for suffix in ('.elf','.hex','.uze'):
            target=frozen/(name+suffix);shutil.copyfile(elf.with_suffix(suffix),target);images[target.name]=h(target)
        write_if_changed(manifest,json.dumps(dict(tool_sha256=h(__file__),signature=signature,
            inputs=inputs,images=images,scope=__doc__),indent=2)+'\n')
        print('PASS: froze one checked fixture executable for all batches',flush=True)
    else:print('PASS: reused identical frozen fixture executable',flush=True)
    elf=frozen/(name+'.elf')
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output(
        [args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    return elf,symbols
