#!/usr/bin/env python3
"""Publish the verified cartridge; existing profile-8 browser binaries suffice."""
from pathlib import Path
import argparse,hashlib,json,os,re

def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 p=argparse.ArgumentParser();p.add_argument('stage',type=Path)
 p.add_argument('--site',type=Path,default=Path('/opt/uzenet/uzenet-site'));p.add_argument('--expected-old-sha256',required=True)
 a=p.parse_args();m=json.loads((a.stage/'manifest.json').read_text());report=json.loads((a.stage/'public-latejoin.json').read_text())
 assert m['build']==2026121605 and m['version']=='1.3.0' and report['passed'] and report['profile']==8 and report['rom_sha256']==m['sha256']
 assert digest(a.stage/'UFORACE.UZE')==m['sha256']
 assert json.loads((a.stage/'published.json').read_text())['sha256']==m['sha256']
 backup=a.stage/'site-before';backup.mkdir(exist_ok=True)
 folder=a.site/'downloads'/('ufo-race-'+str(m['build']));folder.mkdir(parents=True,exist_ok=True)
 def install(src,dst):
  if dst.exists():assert digest(dst)==digest(src),f'Existing content differs: {dst}';return
  with dst.open('xb') as f:f.write(src.read_bytes());f.flush();os.fsync(f.fileno())
  dst.chmod(0o644)
 for line in (a.stage/'SHA256SUMS.txt').read_text().splitlines():
  expected,name=line.split(maxsplit=1);src=a.stage/name;assert digest(src)==expected;install(src,folder/name)
 install(a.stage/'SHA256SUMS.txt',folder/'SHA256SUMS.txt')
 page=a.site/'roms.html';old=page.read_bytes();text=old.decode();match=re.search(r'  <section\b[^>]*\bid="ufo-race"[^>]*>.*?</section>\s*',text,re.S);assert match
 assert a.expected_old_sha256 in match.group() or m['sha256'] in match.group()
 if not (backup/'roms.html').exists():(backup/'roms.html').write_bytes(old)
 temp=page.with_name(page.name+'.uforace.tmp');temp.write_text(text[:match.start()]+(a.stage/'site-card.html').read_text()+text[match.end():]);temp.chmod(page.stat().st_mode&0o777)
 assert page.read_bytes()==old,'Concurrent publication detected';os.replace(temp,page)
 print(json.dumps({'published':True,'build':m['build'],'sha256':m['sha256'],'browser_changed':False,'download':str(folder)}))
if __name__=='__main__':main()
