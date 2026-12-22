"""Reject stale layout/data headers for the maintained normal128K assembly."""
import argparse, hashlib, json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--uzenet-fw',required=True,type=Path)
    parser.add_argument('--contract',type=Path,default=ROOT/'normal-asm/contract.json')
    args = parser.parse_args()
    contract = json.loads(args.contract.read_text())
    changed = []
    for name,expected in contract['headers'].items():
        path = (args.uzenet_fw/name[len('$UZENET_FW/'):]) if name.startswith('$UZENET_FW/') else ROOT/name
        allowed = expected if isinstance(expected, list) else [expected]
        if not path.is_file() or hashlib.sha256(path.read_bytes().replace(b'\r\n',b'\n')).hexdigest() not in allowed:
            changed.append(name)
    if changed:
        raise SystemExit('Normal assembly layout/data contract changed: '+', '.join(changed)+
                         '. Update the assembly and contract together, or use ASM_RUNTIME=0 for the C reference build.')


if __name__=='__main__':
    main()
