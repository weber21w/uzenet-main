"""Install the tested opt-in handler in an existing UzeNet sidecar checkout.
Without --apply, write a reviewable diff in this project's default directory.
No service is started, stopped, or restarted by this command.
"""
import argparse
import difflib
from pathlib import Path

def prepare(target):
    adapter=target/'adapter.py'
    original=adapter.read_text(encoding='utf-8')
    changed=original
    if "'--backgammon'" not in original:
        anchor="    parser.add_argument('--checkers',action='store_true',help='Enable UzeNet Checkers tables')"
        if original.count(anchor)!=1: raise ValueError('Unrecognized adapter argument layout')
        changed=changed.replace(anchor,anchor+"\n    parser.add_argument('--backgammon',action='store_true',help='Enable UzeNet Backgammon tables')")
    if 'games[9]' not in original:
        anchor="        games[8] = CheckersAdapter()"
        if original.count(anchor)!=1: raise ValueError('Unrecognized adapter dispatch layout')
        changed=changed.replace(anchor,anchor+"\n    if args.backgammon:\n        from backgammon_adapter import BackgammonAdapter\n        games[9] = BackgammonAdapter()")
    elif not any(s in original for s in ('games[9] = BackgammonAdapter()', 'games[9] = BackgammonAdapter(args.backgammon_port)')):
        raise ValueError('Protocol 9 is already occupied')
    anchor="    parser.add_argument('--backgammon',action='store_true',help='Enable UzeNet Backgammon tables')"
    if "'--backgammon-port'" not in changed:
        if changed.count(anchor)!=1: raise ValueError('Unrecognized Backgammon argument layout')
        changed=changed.replace(anchor,anchor+"\n    parser.add_argument('--backgammon-port',type=int,default=8093,help='Shared Backgammon HTTP service loopback port')")
    changed=changed.replace('games[9] = BackgammonAdapter()','games[9] = BackgammonAdapter(args.backgammon_port)')
    compile(changed,str(adapter),'exec')
    return original,changed

if __name__=='__main__':
    p=argparse.ArgumentParser(); p.add_argument('--target',required=True,type=Path); p.add_argument('--apply',action='store_true'); a=p.parse_args()
    target=a.target.resolve(); original,changed=prepare(target)
    project=Path(__file__).resolve().parents[1]
    diff=''.join(difflib.unified_diff(original.splitlines(True),changed.splitlines(True),fromfile='a/adapter.py',tofile='b/adapter.py'))
    (project/'default'/'backgammon-server-integration.patch').write_text(diff,encoding='utf-8')
    if a.apply:
        backup=target/'adapter.py.before-backgammon'
        if not backup.exists(): backup.write_text(original,encoding='utf-8')
        (target/'backgammon_adapter.py').write_text((project/'server'/'backgammon_adapter.py').read_text(encoding='utf-8'),encoding='utf-8')
        (target/'adapter.py').write_text(changed,encoding='utf-8')
        print('Installed opt-in --backgammon handler. Existing service was not restarted.')
    else: print('Prepared default/backgammon-server-integration.patch; use --apply to install.')
