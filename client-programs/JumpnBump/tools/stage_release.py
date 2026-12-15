"""Run on uzenet.us: prepare browser from the exact current GPL source archive."""
from pathlib import Path
import hashlib,json,tarfile,sys
r=Path('/home/ubuntu/releases/jumpnbump-build1-20261025')
live=Path('/opt/uzenet/uzenet-site/try')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
s=AccountStore.__new__(AccountStore);s.database_path='/var/lib/uzenet/accounts.db'
old=s.get_official_rom_by_room_id('JNBBOT01',include_unpublished=True)
assert old is None, 'JumpnBump is already registered; inspect release history'
assert not (r/'web-manifest.json').exists()
m={'previous':{n:sha(live/n) for n in ('index.html','source.tar.gz','build.json')}}
(r/'web-manifest.json').write_text(json.dumps(m,indent=2)+'\n')
tree=r/'web-build';tree.mkdir()
with tarfile.open(live/'source.tar.gz','r:gz') as archive:
    for item in archive:
        target=(tree/item.name).resolve()
        assert target.is_relative_to(tree.resolve()) and not item.issym() and not item.islnk()
        archive.extract(item,tree)
p=tree/'cuzebox-ex/browser_firmware/src/un_endpoint.c'
text=p.read_text()
needle='        UoPeer *v=c->oob.peer+peer;\n        if(v->rx_channel==0xce && v->rx_total==16){'
assert text.count(needle)==1
p.write_text(text.replace(needle,needle.replace('\n        if(', '\n        if(v->rx_channel!=0xce)continue;\n        if(',1)))
print('Prepared browser candidate from current production sources; catalog slot is free.')
