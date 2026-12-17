#!/usr/bin/env python3
from pathlib import Path
import hashlib, json, re, sys
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'data/generated/startup'
DISK=ROOT/'reference/disks/Oregon_Trail_Disk_1_of_2.dsk'
EXPECTED_DISK='eafcda20e184757c2395aaf7d39636bd5f649664631cc37487e55e4b062a22de'
EXPECTED_MODULE='e1bfa427b2545ac8a849ac79d519a10f7507579ff3658769853c36ce13cbcd87'
EXPECTED_HGR='d3b7bedde30922db0abda5504869382e4178b4219c2178a5df27309ac08cb020'

def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def fail(s): raise SystemExit('ERROR: '+s)
if sha(DISK)!=EXPECTED_DISK: fail('Disk 1 hash differs from analyzed source image')
module=OUT/'MECC_BOOT_TITLE_MODULE_7400.bin'
hgr=OUT/'MECC_TITLE_EXACT.hgr'
col=OUT/'MECC_TITLE_EXACT.hgrcol'
orig=OUT/'MECC_TITLE_ORIGINAL_STREAM.pck'
rowp=OUT/'MECC_TITLE_EXACT.pckrow'
inc=OUT/'mecc_boot_title.inc'
prov=OUT/'MECC_TITLE_PROVENANCE.json'
for p in (module,hgr,col,orig,rowp,inc,prov,OUT/'MECC_TITLE_EXACT.png'):
    if not p.exists(): fail(f'missing generated title artifact {p.name}')
if module.stat().st_size!=0xB00 or sha(module)!=EXPECTED_MODULE: fail('hidden $7400 module mismatch')
if hgr.stat().st_size!=7680 or sha(hgr)!=EXPECTED_HGR: fail('exact title row HGR mismatch')
if col.stat().st_size!=7680: fail('exact title column HGR size mismatch')
if orig.stat().st_size!=1780: fail(f'original $7623 stream is {orig.stat().st_size}, expected 1780 bytes')
# Decode runtime row-major repack independently.
b=rowp.read_bytes(); out=bytearray(); i=0
while i<len(b):
    t=b[i]; i+=1
    if t<=0x3f:
        n=t+1; out+=b[i:i+n]; i+=n
    elif t==0xc0: break
    elif t<0x80:
        n=(t&0x3f)+1; v=b[i]; i+=1; out+=bytes((v,))*n
    else:
        n=(t&0x3f)+1; pair=b[i:i+2]; i+=2; out+=pair*n
if bytes(out)!=hgr.read_bytes(): fail('runtime title repack does not reproduce exact title HGR')
meta=json.loads(prov.read_text())
for k,v in [('boot_callsite','$0A38'),('loader','$0B97'),('module_entry','$7400'),('packed_stream','$7623')]:
    if meta.get(k)!=v: fail(f'provenance {k} mismatch')
# Verify the call-site bytes in raw track-0 memory itself. Track 0 raw offset 0 maps to $0800.
disk=DISK.read_bytes(); off=0x0A38-0x0800
sig=bytes.fromhex('a9 00 85 3e a9 74 85 3f a9 02 a0 00 a2 0b')
if disk[off:off+len(sig)]!=sig: fail('boot $0A38 load-parameter signature mismatch')
core=(ROOT/'videoModeApple2/videoModeCore.s').read_text()
flow=(ROOT/'startup_flow.c').read_text()
# Pass 47 keeps the title cold in the appended dependency instead of consuming
# resident bank-1 preload space. Verify the generated dependency bytes directly.
dep=(ROOT/'data/generated/sd/OTDATA.BIN').read_bytes()
cachemeta=json.loads((ROOT/'data/generated/sd/manifest.json').read_text())
cold={p['name']:p for p in cachemeta['cold_entries']}
p=cold.get('BOOT_TITLE_HGR')
if not p or dep[p['offset']:p['offset']+p['length']]!=hgr.read_bytes():
    fail('cold packed dependency does not contain the exact recovered title HGR')
if 'A2VIDEO_FLASH_TITLE' in core:
    fail('obsolete dedicated flash-title renderer remains in video core')
for tok in ('load_exact_boot_title','OTDEP_BOOT_TITLE_HGR_OFFSET','OregonDependencyLoadToSpi','OregonCacheLoadNextSector'):
    if tok not in flow: fail('cold-streamed exact-title runtime path missing '+tok)
# Shared-SPI safety: finish the resident preload before cold-loading/showing the
# title. Active HGR rendering must not overlap Bootlite/Bootloader5 SD transfers.
preload=flow.find('while(!OregonCacheReady())')
title=flow.find('err=load_exact_boot_title()',preload)
render=flow.find('A2HgrResumeRendering()',title)
if min(preload,title,render)<0 or not (preload<title<render):
    fail('startup ordering does not enforce preload -> cold title -> render-on SPI safety')
# The old hand-built / compressed-to-SPI title path must never return.
ui=(ROOT/'ui/oregon_ui.c').read_text()
for forbidden in ('OregonUiLoadMeccTitle','mecc_boot_title_pckrow','minnesota educational'):
    if forbidden in ui: fail(f'obsolete reconstructed/runtime title path remains: {forbidden}')
print('Exact MECC boot/title preflight: PASS')
print('  boot trace: $0A38 -> $0B97 -> $7400 -> packed stream $7623')
print('  hidden module:',module.stat().st_size,'bytes, sha256',sha(module))
print('  original packed stream:',orig.stat().st_size,'bytes')
print('  exact HGR:',hgr.stat().st_size,'bytes, sha256',sha(hgr))
print('  runtime row repack:',rowp.stat().st_size,'bytes, exact round-trip PASS')
print('  production path: resident preload with rendering off -> cold title -> normal SPI-HGR framebuffer')
