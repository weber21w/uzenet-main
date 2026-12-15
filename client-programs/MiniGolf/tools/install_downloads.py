#!/usr/bin/env python3
"""Install one immutable release and patch only its card on the live downloads page."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('release',type=Path)
    p.add_argument('--site',type=Path,default=Path('/opt/uzenet/uzenet-site'))
    p.add_argument('--backup',type=Path,required=True)
    args=p.parse_args();source=args.release.resolve()
    assert re.fullmatch(r'minigolf-[0-9]+',source.name)
    for line in (source/'SHA256SUMS.txt').read_text().splitlines():
        sha,name=line.split('  ',1);assert Path(name).name==name
        assert hashlib.sha256((source/name).read_bytes()).hexdigest()==sha,name
    card=(source/'rom-card.html').read_text()
    assert 'id="minigolf"' in card
    page=args.site/'roms.html';old=page.read_text();metadata=page.stat()
    pattern=r'  <section\b[^>]*\bid="minigolf"[^>]*>.*?</section>\s*'
    if re.search(pattern,old,re.S):new=re.sub(pattern,lambda _:card,old,count=1,flags=re.S)
    else:
        anchor=' <main class="narrow wide">\n';assert old.count(anchor)==1
        new=old.replace(anchor,anchor+card,1)
    args.backup.mkdir(parents=True,exist_ok=False)
    shutil.copy2(page,args.backup/'roms.before.html')
    target=args.site/'downloads'/source.name
    assert not target.exists(),'release directory already exists'
    temporary=target.with_name(target.name+'.installing');assert not temporary.exists()
    shutil.copytree(source,temporary)
    for path in temporary.rglob('*'):os.chmod(path,0o755 if path.is_dir() else 0o644)
    os.chmod(temporary,0o755);temporary.rename(target)
    temp_page=page.with_name('roms.html.minigolf-new');assert not temp_page.exists()
    temp_page.write_text(new);os.chmod(temp_page,metadata.st_mode&0o777);os.chown(temp_page,metadata.st_uid,metadata.st_gid)
    assert page.read_text()==old,'download page changed during install'
    temp_page.replace(page)
    print('Installed',target,'and patched the MiniGolf card; previous page:',args.backup/'roms.before.html')
if __name__=='__main__':main()
