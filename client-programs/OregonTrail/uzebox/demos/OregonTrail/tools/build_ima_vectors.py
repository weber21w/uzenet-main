#!/usr/bin/env python3
"""Independent IMAGE oracle: execute the original resident MECC and ROM code.

Optional regeneration uses py65 and the verified original TAS capture. The
normal build only checks the resulting hashes; neither is a runtime dependency.
"""
import argparse,gzip,hashlib,json,sys,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--py65-root',type=Path,default=ROOT.parent/'MegaPackICOM/Shadowgate/default/pass52/vendor');args=ap.parse_args();sys.path.insert(0,str(args.py65_root))
 from py65.devices.mpu6502 import MPU
 import py65.devices.mpu6502 as cpu
 from mecc_ima_preview import parse_ima
 from build_store_art import ART
 folder=ROOT/'tests/build/tas-replay/full';manifest=json.loads((folder/'replay_manifest.json').read_text());zpath=folder/'snapshots.zip'
 assert not manifest['core_modified'] and hashlib.sha256(zpath.read_bytes()).hexdigest()==manifest['capture_files']['snapshots.zip']
 with zipfile.ZipFile(zpath) as z:context=z.read('ram/02033.bin');snapshots={n:z.read('ram/'+n+'.bin') for n in ('00952','01695','02033','02187')}
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();assert hashlib.sha256(rom).hexdigest()=='aab38a03ca8deabbb2f868733148c2efd6f655a59cd9c5d058ef3e0b7aa86a1a'
 def hgr(m):return bytes(m[0x4000+((y&7)<<10)+(((y>>3)&7)<<7)+(y>>6)*40+x] for y in range(192) for x in range(40))
 def draw(filename,index,x,y):
  m=MPU();m.memory[:len(context)]=context;m.memory[0xc000:]=rom;ima=(ROOT/'reference/extracted/side1'/filename).read_bytes();m.memory[37380:37380+len(ima)]=ima
  def call(text):
   m.memory[0x200:0x201+len(text)]=text.encode()+b'\0';m.memory[0xb8:0xba]=[0,2];m.a=ord(text[0]);m.pc=0x3f5;m.sp=255;m.stPushWord(0x2ff)
   for _ in range(2000000):
    if m.pc==0x300:return
    m.step()
   raise RuntimeError((text,hex(m.pc)))
  call('DFT,7,37380');m.memory[0x4000:0x6000]=bytes(8192);call(f'IMAGE,{index+1},{x},{y}');return hgr(m.memory)
 cases=[]
 for filename in ('FIRST.IMA','OREGON.IMA','PRAIRIE.IMA'):
  for index,flag,offset,record in parse_ima(ROOT/'reference/extracted/side1'/filename):
   assert not flag
   for x,y in ((0,0),(7,0)):
    if x//7+record[0]>40 or record[1]>192:continue
    actual=draw(filename,index,x,y);cases.append(dict(file=filename,index=index,byte_x=x//7,y=y,hgr_sha256=hashlib.sha256(actual).hexdigest()))
 # Unaligned store pictures, and naming/Matt at the original source coordinates.
 placements=[('FIRST.IMA',0,7,0,'00952'),('FIRST.IMA',3,0,50,'01695')]+[('OREGON.IMA',i,x,y,{'food':'02033','cloth':'02187'}.get(n)) for n,i,x,y in ART]
 placements += [('PRAIRIE.IMA',i,186,32,None) for i in range(3)]
 placements += [('FIRST.IMA',1,1,10,None),('FIRST.IMA',2,8,40,None),('FIRST.IMA',4,55,0,None)]
 placed=[]
 for filename,index,x,y,snapshot in placements:
  actual=draw(filename,index,x,y);record=next(r for i,_,_,r in parse_ima(ROOT/'reference/extracted/side1'/filename) if i==index);w=min(40-x//7,record[0]+bool(x%7));height=record[1]
  crop=bytes(actual[(y+yy)*40+x//7+bx] for yy in range(height) for bx in range(w))
  if snapshot:
   captured=hgr(snapshots[snapshot]);assert crop==bytes(captured[(y+yy)*40+x//7+bx] for yy in range(height) for bx in range(w)),(filename,index,'original whole-game capture')
  placed.append(dict(file=filename,index=index,x=x,y=y,width=w,height=height,crop_sha256=hashlib.sha256(crop).hexdigest(),original_tas_snapshot=snapshot))
 fixture=dict(cases=cases,placements=placed,rom_sha256=hashlib.sha256(rom).hexdigest(),context_sha256=hashlib.sha256(context).hexdigest(),cpu_source_sha256=hashlib.sha256(Path(cpu.__file__).read_bytes()).hexdigest(),capture_snapshots_sha256=manifest['capture_files']['snapshots.zip'],files={f:hashlib.sha256((ROOT/'reference/extracted/side1'/f).read_bytes()).hexdigest() for f in ('FIRST.IMA','OREGON.IMA','PRAIRIE.IMA')},scope='Unmodified original resident &DFT/&IMAGE and Apple ROM executed with literal parameters; full HGR hashes. Four placements additionally match complete original TAS screen regions. This does not certify surrounding port text or timing.')
 path=ROOT/'tests/fixtures/ima_original.json.gz';path.write_bytes(gzip.compress(json.dumps(fixture,separators=(',',':')).encode(),mtime=0));print('Original IMAGE:',len(cases),'aligned draws and',len(placed),'source placements')
if __name__=='__main__':main()
