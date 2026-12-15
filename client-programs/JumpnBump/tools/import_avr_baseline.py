"""One-time import of GCC's *native* AVR output, never LTO bytecode.

This preserves the compiled baseline; it is not an optimization. Hand changes
to assembly/ are protected from regeneration by the destination-exists guard.
"""
from pathlib import Path
import hashlib, json, re, shutil

root = Path(__file__).resolve().parents[1]
out = root/'assembly'
assert not out.exists(), 'Do not overwrite the maintained assembly sources'
build = root/'default'
temp = root/'tests/build/assembly55-lto-tmp'
lto = max(temp.glob('*.ltrans.s'), key=lambda p:p.stat().st_mtime_ns)
sha = lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(build/'JUMPNBMP.UZE') == 'aecc859130508de83985a4e3e4b6d164a6f56484eb01707e5bb0b1ac0a1545a3'
reference = root/'tests/build/assembly55-reference54'
reference.mkdir(exist_ok=True)
for name in ['JUMPNBMP.UZE','JumpnBump.elf','JumpnBump.map']:
    shutil.copyfile(build/name, reference/name)
out.mkdir()
inputs = {'game':build/'JumpnBump.s','mode':build/'rcproam_spivram_mode.s',
          'video':build/'videoModeRcProAm.s','audio':build/'JnbAudio.s','support':lto}
manifest = {'origin_build':54,'origin_rom_sha256':sha(build/'JUMPNBMP.UZE'),
    'compiler':'AVR GCC 7.3.0; original optimization and LTO decisions retained',
    'provenance':'Compiler-derived native assembly baseline, not a hand-optimized rewrite.',
    'configuration':(root/'tests/build/assembly55-profile.txt').read_text().strip(),
    'units':{},'resource_inputs':{}}
assert manifest['configuration'].startswith('-DVIDEO_MODE=0 '), 'Capture the completed assembly-profile command before importing'
manifest['reference_c_sources']={name:sha(root/name) for name in ['JumpnBump.c','rcproam_spivram_mode.c','videoModeRcProAm/videoMode.c','audio/JnbAudio.c','kernel/uzeboxCore.c','JnbUzeNet.c','audio/jnb_bootfs.c','audio/jnb_diskio.c']}
for name,p in inputs.items():
    source = p.read_text()
    assert '.gnu.lto_' not in source, 'LTO bytecode is not native assembly'
    rows=[]; debug=False
    for line in source.splitlines():
        if re.match(r'\s*\.section\s+',line):
            debug = bool(re.match(r'\s*\.section\s+\.debug',line))
        elif re.match(r'\s*\.(text|data|bss)\b',line):
            debug=False
        if debug or re.match(r'\s*\.(file|loc|cfi_\w+|ident)\b',line):
            continue
        rows.append(line)
    body='\n'.join(rows)+'\n'
    if name=='game':
        body,count=re.subn(r'(jnb_release_metadata:\n\s*\.ascii\s+"UZROMID1"\n\s*\.ascii\s+"JNBBOT01"\n)\s*\.byte\s+54\n\s*\.byte\s+0\n\s*\.byte\s+0\n\s*\.byte\s+0\n',r'\1\t.long JNB_ROM_BUILD\n',body)
        assert count==1,'Release metadata layout changed'
    header = f'/* Native AVR assembly baseline imported from {name}.\n * Compiler-derived from the retained C references; no speed gain implied.\n * Original copyright/license notices apply; see LICENSES.md.\n * This is a maintained production source, not a generated build artifact.\n */\n'
    (out/(name+'.s')).write_text(header+body)
    manifest['units'][name]={'raw_emission_sha256':sha(p),'imported_assembly_sha256':sha(out/(name+'.s'))}
# Freeze data/layout inputs used by the imported code. C references stay editable.
for dep in (build/'dep').glob('*.d'):
    for token in dep.read_text().replace('\\\n',' ').split():
        if token.endswith(':'):continue
        p=(build/token).resolve()
        if p.is_file() and p.suffix.lower() in ('.h','.inc'):
            try:rel=p.relative_to(root).as_posix()
            except ValueError:continue
            manifest['resource_inputs'][rel]=sha(p)
(out/'BASELINE.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('Imported five native assembly units; no C/LTO bytecode in these sources.')
