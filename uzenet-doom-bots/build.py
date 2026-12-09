#!/usr/bin/env python3
"""Compile the cartridge gameplay source with the cartridge's map options."""
import argparse,hashlib,json,os,shlex,subprocess
from pathlib import Path
R=Path(__file__).resolve().parent
G=R.parent/'client-programs/DoomNew'
ap=argparse.ArgumentParser();ap.add_argument('--map',default='E1M1',choices=('all','E1M1','MAP01','MAP07','MAP32','GDM03','DW501'));args=ap.parse_args()
if args.map=='all':
    for name in ('E1M1','MAP01','MAP07','MAP32','GDM03','DW501'):
        subprocess.run(['python3',str(R/'build.py'),'--map',name],check=True)
    raise SystemExit(0)
descriptor=G/'doom_native_build.json'
if not descriptor.exists():raise SystemExit('Missing doom_native_build.json: build the MegaDoom bundle first, then include its source descriptor.')
metadata=json.loads(descriptor.read_text())
if metadata['format']!=1:raise SystemExit('Unsupported native game build descriptor')
for name,digest in metadata['sources'].items():
    if hashlib.sha256((G/name).read_bytes()).hexdigest()!=digest:
        raise SystemExit('Game source changed since the ROM was packed: '+name)
maps=metadata['maps'];selected=next(m for m in maps if m['name']==args.map)
raw=subprocess.check_output(['make','-s','-f','Makefile',*selected['flags'],
    '--eval=doom-native-flags:;@echo $(CFLAGS)','doom-native-flags'],cwd=G/'default',text=True,env={**os.environ,'MAKEFLAGS':''})
defines=[v for v in shlex.split(raw) if v.startswith('-D')]
out=R/'build';out.mkdir(exist_ok=True)
generated=out/args.map.lower();generated.mkdir(exist_ok=True)
if '-DDOOM_FAST_SEG_HOTPATH=1' in defines:
    subprocess.run(['python3',str(G/'tools/gen_hot_map.py'),'--input',str(G/('maps/doom_map_'+args.map.lower()+'.h')),
                    '--output',str(generated/'doom_hot_map.h')],check=True,stdout=subprocess.DEVNULL)
header='#include <stdint.h>\n'
header+='#define DOOM_NET_COMPAT_BYTES '+','.join(map(str,metadata['compatibility']))+'\n'
for key,field in [('doom_flash_support_sector','support_sector'),('doom_flash_support_sectors','support_sectors')]:
    header+='static const uint16_t '+key+'[6]={'+','.join(str(m[field]) for m in maps)+'};\n'
header+='static const uint8_t doom_bundle_hash[32]={'+','.join(map(str,bytes.fromhex(metadata['bundle_sha256'])))+'};\n'
(generated/'doom_bot_assets.h').write_text(header)
subprocess.run(['cc','-std=gnu11','-O2','-fPIC','-fwrapv','-fsigned-char','-ffunction-sections','-fdata-sections',
    '-fvisibility=hidden','-Wall','-Wextra','-Wno-unused-function','-Wno-unused-variable',
    '-I'+str(R/'compat'),'-I'+str(G),'-I'+str(generated),*defines,
    '-shared',str(R/'simulation.c'),'-Wl,--gc-sections,--no-undefined','-o',str(out/(args.map.lower()+'.so'))],check=True)
