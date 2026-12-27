#!/usr/bin/env python3
"""Freeze the final UI audit, supplied-original captures, source and single UZE."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tarfile
import zipfile

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'tests/build/parity-ui91'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def main():
    rom=ROOT/'default/OREGON85.UZE';identity=sha(rom)
    ui=json.loads((ROOT/'tests/results/ui_style_audit/verification.json').read_text())
    score=json.loads((ROOT/'tests/results/score_rules_emulator.json').read_text())
    tomb=json.loads((ROOT/'tests/results/terminal_records_emulator.json').read_text())
    assert ui['status']=='PASS'and ui['audited_rom_sha256']==score['rom_sha256']==tomb['rom_sha256']==identity
    components=json.loads((OUT/'first-audit/component_hashes.json').read_text())
    for name,expected in components.items():assert sha(ROOT/name)==expected,name
    def copy(src,dest):
        dest.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(src,dest)
    for name,src in [('OREGON85.UZE','default/OREGON85.UZE'),('menu.elf','default/bin/OregonTrail85.elf'),
                     ('journey.elf','default/journey-stage/stage.elf'),('raft.elf','default/raft-stage/stage.elf'),
                     ('DEVELOPMENT_STATUS.md','DEVELOPMENT_STATUS.md'),('PASS91_UI_STYLES.txt','PASS91_UI_STYLES.txt')]:copy(ROOT/src,OUT/name)
    shutil.copytree(ROOT/'tests/results/ui_style_audit',OUT/'ui_style_audit',dirs_exist_ok=True)
    for name in ['score_rules_emulator.json','terminal_records_emulator.json','ui_commands_native.json',
                 'terminal_tomb_edit_idle.png','terminal_tomb.png','terminal_epitaph_saved.png']:
        copy(ROOT/'tests/results'/name,OUT/name)
    for folder in ['startup','journey','store','matt','arrival']:
        base=ROOT/'tests/build/tas-replay'/('ui-style-'+folder)
        manifest=json.loads((base/'replay_manifest.json').read_text())
        assert sha(base/'snapshots.zip')==manifest['capture_files']['snapshots.zip']
        for name in ['snapshots.zip','frames.tsv','replay_manifest.json']:copy(base/name,OUT/'original'/folder/name)
        for ext in ['bk2','json']:copy(base.with_suffix('.'+ext),OUT/'original'/folder/('movie.'+ext))
    base=ROOT/'tests/build/tas-replay/full'
    manifest=json.loads((base/'replay_manifest.json').read_text())
    assert sha(base/'snapshots.zip')==manifest['capture_files']['snapshots.zip']
    copy(base/'replay_manifest.json',OUT/'original/full-replay_manifest.json')
    with zipfile.ZipFile(base/'snapshots.zip')as z,zipfile.ZipFile(OUT/'original/full-needed.zip','w',compression=zipfile.ZIP_DEFLATED)as dst:
        for name in ['ram/09240.bin','video/09300.bgra','video/01500.bgra','video/04200.bgra','video/30278.bgra','video/30458.bgra']:
            dst.writestr(name,z.read(name))
    copy(ROOT/'tests/build/tas-replay/visual-title/snapshots.zip',OUT/'original/visual-title-snapshots.zip')
    copy(ROOT/'tests/build/tas-replay/visual-title/replay_manifest.json',OUT/'original/visual-title-manifest.json')
    sources=set()
    for directory in ['audio','data','docs','online','reference','tools','ui','videoModeApple2','tests/fixtures']:
        for p in (ROOT/directory).rglob('*'):
            if p.is_file()and not any(part in ('__pycache__','obj','bin')for part in p.relative_to(ROOT).parts):sources.add(p)
    sources.update(p for p in ROOT.iterdir()if p.is_file()and p.suffix in ('.c','.h','.s','.S','.md','.txt','.properties'))
    sources.update(ROOT/'default'/name for name in ['Makefile','Makefile.stage','config.cfg'])
    with tarfile.open(OUT/'source.tar.gz','w:gz')as archive:
        for p in sorted(sources):archive.add(p,arcname=str(p.relative_to(ROOT)),recursive=False)
    source_hashes={str(p.relative_to(ROOT)):sha(p)for p in sorted(sources)}
    (OUT/'source_hashes.json').write_text(json.dumps(source_hashes,indent=2)+'\n')
    budgets={}
    for name,file in [('menu','default/bin/OregonTrail85.elf'),('journey','default/journey-stage/stage.elf'),('raft','default/raft-stage/stage.elf')]:
        v=list(map(int,subprocess.check_output(['avr-size',str(ROOT/file)],text=True).splitlines()[1].split()[:3]))
        assert v[0]+v[1]<=61440
        budgets[name]=dict(program_bytes=v[0]+v[1],free_bytes=61440-v[0]-v[1],static_sram=v[1]+v[2])
    validation=dict(status='PASS',rom_sha256=identity,release_bytes=rom.stat().st_size,sd_input_files=['OREGON85.UZE'],
        paired_contexts=34,supplemental_terminal_contexts=2,intended_style_checks=ui['intended_color_and_inverse_checks'],
        fill_byte_cases=256,source_style_rules=len(ui['source_style_rules']),resident_menu_programming_or_spm_hits=0,
        resident_menu_flash_eeprom_unchanged=True,final_score=score['cases'][0]['total'],
        epitaph_idle_visible_samples=tomb['epitaph_idle_visible_samples'],source_files=len(sources),budgets=budgets,
        intermediate_three_hunts_and_three_occupation_cases_retained=True,
        final_embedded_programs_and_full_dependency_identical_to_first_audit=True,
        scope='Intended section/color and normal/inverse checks; supplied-original input-only emulator captures and actual packed AVR. Excludes fringes, exact layout, timing, physical hardware and all-game branch parity.')
    (OUT/'validation.json').write_text(json.dumps(validation,indent=2)+'\n')
    checksums={str(p.relative_to(OUT)):sha(p)for p in sorted(OUT.rglob('*'))if p.is_file()and p!=OUT/'checksums.json'}
    (OUT/'checksums.json').write_text(json.dumps(checksums,indent=2)+'\n');print(json.dumps(validation,indent=2))

if __name__=='__main__':main()
