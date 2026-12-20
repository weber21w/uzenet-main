#!/usr/bin/env python3
"""Package the rebuilt input emulator using the prior exact source inventory.

Apply emulator-input.patch to the build-2 source archive before compiling with
Emscripten 6.0.12: make -j4 TSYS=emscripten FLAG_NOGAMEFILE=1.
Pass the original archive and extracted, patched source root to this helper.
"""
from pathlib import Path
import argparse,hashlib,io,json,shutil,tarfile

ROOT=Path(__file__).resolve().parent

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('baseline',type=Path)
    p.add_argument('source',type=Path)
    args=p.parse_args()
    frontend=ROOT/'frontend'
    replacements={f'cuzebox-ex/{name}' for name in ('browser_uart.inc','cu_vdev.c','cu_kbd.c')}
    with tarfile.open(args.baseline) as previous:
        blobs={}
        for member in previous:
            assert not member.name.startswith('/') and '..' not in Path(member.name).parts
            if member.isfile():
                assert member.name not in blobs
                blobs[member.name]=(args.source/member.name).read_bytes() if member.name in replacements else previous.extractfile(member).read()
    assert replacements.issubset(blobs)
    blobs['uzenet-browser/uzebrowser-input.patch']=(ROOT/'emulator-input.patch').read_bytes()
    blobs['BROWSER-INPUTS.txt']=b'''Uzenet Browser build 3 input overlay (GPL-3.0-or-later)
This archive contains the exact applied source. Build from cuzebox-ex with
Emscripten 6.0.12: make -j4 TSYS=emscripten FLAG_NOGAMEFILE=1
Combined pad and mouse on P1, UzeBus keyboard on P2, cartridge-ready handoff.
The patch records differences from the build-2 exact emulator source archive.
'''
    with tarfile.open(frontend/'source.tar.gz','w:gz') as archive:
        for name,blob in sorted(blobs.items()):
            info=tarfile.TarInfo(name);info.size=len(blob);info.mode=0o644
            archive.addfile(info,io.BytesIO(blob))
    for name in ('cuzebox.js','cuzebox.wasm'):
        shutil.copyfile(args.source/'cuzebox-ex/_obj_/emscripten'/name,frontend/name)
    metadata=json.loads((frontend/'build.json').read_text())
    metadata['features']=list(dict.fromkeys(metadata['features']+['browser-pad-mouse-uzebus-v1','cartridge-input-handoff-v1']))
    metadata['reused_from']='UNOS pinned source plus uzenet-browser/uzebrowser-input.patch'
    metadata['sha256']={name:hashlib.sha256((frontend/name).read_bytes()).hexdigest() for name in ('cuzebox.js','cuzebox.wasm','source.tar.gz')}
    (frontend/'build.json').write_text(json.dumps(metadata,indent=2)+'\n')
    print('Packaged exact input emulator source and pinned runtime hashes')

if __name__=='__main__':main()
