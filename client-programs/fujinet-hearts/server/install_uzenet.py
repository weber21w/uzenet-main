"""Install opt-in Hearts dispatch in an existing UzeNet checkout.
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
    if "'--hearts'" not in source:
        if source.count(anchor)!=1:raise ValueError('Unrecognized sidecar arguments')
        changed=changed.replace(anchor,"    parser.add_argument('--hearts',action='store_true',help='Enable shared Hearts tables')\n    parser.add_argument('--hearts-port',type=int,default=8094,help='Hearts HTTP service loopback port')\n"+anchor)
    if 'games[10]' not in source:
        anchor='    if args.reversi_server:'
        if source.count(anchor)!=1:raise ValueError('Unrecognized sidecar dispatch')
        changed=changed.replace(anchor,"    if args.hearts:\n        from hearts_adapter import HeartsAdapter\n        games[10] = HeartsAdapter(args.hearts_port)\n"+anchor)
    elif 'games[10] = HeartsAdapter(args.hearts_port)' not in source:raise ValueError('Protocol 10 already occupied')
    compile(changed,'adapter.py','exec');return changed

def gateway_patch(source):
    entries=None
    for node in ast.walk(ast.parse(source)):
        if isinstance(node,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='GAMES' for t in node.targets):entries=ast.literal_eval(node.value)
    if entries is None:raise ValueError('Unrecognized game gateway')
    if any(game!=b'FNHEART1' and protocol[0]==10 for game,protocol in entries.items()):raise ValueError('Gateway protocol 10 occupied')
    if b'FNHEART1' in entries:
        if entries[b'FNHEART1']!=(10,12):raise ValueError('Conflicting Hearts gateway')
        return source
    return source.replace('GAMES = {',"GAMES = {b'FNHEART1': (10, 12), ",1)

def browser_patch(source):
    def add(match):
        array=match[1]
        if "'FNHEART1'" not in array:array=array[:-1]+",'FNHEART1']"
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
    (project/'default/hearts-integration.patch').write_text(diff,encoding='utf-8')
    if a.apply:
        for path,old,new in prepared:
            backup=path.with_name(path.name+'.before-hearts')
            if not backup.exists():backup.write_text(old,encoding='utf-8')
            path.write_text(new,encoding='utf-8',newline='\n')
        (root/'fujinet/integration/hearts_adapter.py').write_text((project/'server/hearts_adapter.py').read_text(encoding='utf-8'),encoding='utf-8',newline='\n')
        print('Installed opt-in Hearts bridge. No service restarted and no ROM published.')
    else:print('Prepared default/hearts-integration.patch. Add --apply to install locally.')

if __name__=='__main__':main()
