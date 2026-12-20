#!/usr/bin/env python3
"""Enable only the web-browser protocol for short-lived browser guests."""
from pathlib import Path
import hashlib,json
ROOT=Path(__file__).resolve().parent
def one(text,old,new):
    assert text.count(old)==1,old[:100]
    return text.replace(old,new,1)
def transform(name,text):
    if name=='bridge.py':
        text=one(text,'            if guest and protocol=="uzeweb-v1":\n                await ws.close(1008,"Web browser requires a signed-in account with browser permission");return\n','')
        return one(text,'self.guests.create(peer, lichess=protocol == "lichess-v1")',
                        'self.guests.create(peer, lichess=protocol == "lichess-v1", web=protocol == "uzeweb-v1")')
    if name=='guests.py':
        text=one(text,'def create(self, peer, lichess=False):','def create(self, peer, lichess=False, web=False):')
        text=one(text,"raise GuestError('Guest play is disabled by this server.')","raise GuestError('Guest access is disabled by this server.')")
        text=one(text,'Sign in to play now.','Sign in to connect now.')
        return one(text,"            if lichess:\n                permissions.append('lichess.use')",
            "            if web:\n                # The web guest cannot use gameplay, Radio, SSH or other tunnels.\n                permissions = ['room.use', 'browser.use', 'browser.guest']\n            elif lichess:\n                permissions.append('lichess.use')")
    raise ValueError(name)
def main():
    manifest={};dest=ROOT/'staged';dest.mkdir(exist_ok=True)
    for name in ('bridge.py','guests.py'):
        old=(ROOT/'baseline'/name).read_bytes();new=transform(name,old.decode().replace('\r\n','\n')).encode()
        compile(new,name,'exec');(dest/name).write_bytes(new)
        manifest[name]={'before':hashlib.sha256(old).hexdigest(),'after':hashlib.sha256(new).hexdigest()}
    (ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print('Prepared protocol-scoped guest access with existing expiry, IP rate limit and revocation')
if __name__=='__main__':main()
