"""Install opt-in Spades dispatch in an existing UzeNet checkout.
Dry-run by default; never starts, restarts or publishes services.
"""
import argparse
import ast
import difflib
from pathlib import Path
import re

def adapter_patch(source):
    changed=source
    anchor='    args = parser.parse_args()'
    if "'--spades'" not in source:
        if source.count(anchor)!=1:raise ValueError('Unrecognized sidecar arguments')
        changed=changed.replace(anchor,"    parser.add_argument('--spades',action='store_true',help='Enable shared Spades tables')\n    parser.add_argument('--spades-port',type=int,default=8103,help='Spades HTTP service loopback port')\n"+anchor)
    if 'games[19]' not in source:
        anchor='    if args.reversi_server:'
        if source.count(anchor)!=1:raise ValueError('Unrecognized sidecar dispatch')
        changed=changed.replace(anchor,"    if args.spades:\n        from spades_adapter import SpadesAdapter\n        games[19] = SpadesAdapter(args.spades_port)\n"+anchor)
    elif 'games[19] = SpadesAdapter(args.spades_port)' not in source:raise ValueError('Protocol 19 already occupied')
    compile(changed,'adapter.py','exec');return changed

def gateway_patch(source):
    entries=None
    for node in ast.walk(ast.parse(source)):
        if isinstance(node,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='GAMES' for t in node.targets):entries=ast.literal_eval(node.value)
    if entries is None:raise ValueError('Unrecognized game gateway')
    if any(game!=b'FNSPADE1' and protocol[0]==19 for game,protocol in entries.items()):raise ValueError('Gateway protocol 19 occupied')
    if b'FNSPADE1' in entries:
        if entries[b'FNSPADE1']!=(19,12):raise ValueError('Conflicting Spades gateway')
        return source
    return source.replace('GAMES = {',"GAMES = {b'FNSPADE1': (19, 12), ",1)

def browser_patch(source):
    def add(match):
        array=match[1]
        if "'FNSPADE1'" not in array:array=array[:-1]+",'FNSPADE1']"
        return array+'.'+match[2]
    changed,n=re.subn(r"(\[[^\n]*'FUJITZEE'[^\n]*\])\.(includes|some)",add,source)
    if n!=2:raise ValueError('Unrecognized browser game classification')
    return changed

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--uzenet-root',type=Path,required=True)
    p.add_argument('--browser',action='store_true',help='Also add the ROM to existing browser allowlists')
    p.add_argument('--apply',action='store_true');a=p.parse_args()
    root=a.uzenet_root.resolve();project=Path(__file__).resolve().parents[1]
    files=[(root/'fujinet/integration/adapter.py',adapter_patch)]
    if a.browser:files.extend([(root/'uzenet-browser/fujinet_gateway.py',gateway_patch),(root/'uzenet-site/try/uzenet.js',browser_patch)])
    prepared=[(path,path.read_text(encoding='utf-8'),fn(path.read_text(encoding='utf-8'))) for path,fn in files]
    diff=''.join(''.join(difflib.unified_diff(old.splitlines(True),new.splitlines(True),fromfile=str(path),tofile=str(path))) for path,old,new in prepared)
    (project/'default/spades-integration.patch').write_text(diff,encoding='utf-8')
    if a.apply:
        for path,old,new in prepared:
            backup=path.with_name(path.name+'.before-spades')
            if not backup.exists():backup.write_text(old,encoding='utf-8')
            path.write_text(new,encoding='utf-8',newline='\n')
        (root/'fujinet/integration/spades_adapter.py').write_text((project/'server/spades_adapter.py').read_text(encoding='utf-8'),encoding='utf-8',newline='\n')
        print('Installed opt-in Spades bridge. No service restarted and no ROM published.')
    else:print('Prepared default/spades-integration.patch. Add --apply to install locally.')

if __name__=='__main__':main()

