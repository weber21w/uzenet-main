"""Retain the snapshots consumed by final-roster importers and all tick traces."""
import csv
from pathlib import Path
from final_roster import ROSTER
ROOT=Path(__file__).resolve().parents[1]/'build/reference-timing'

def compact(folder):
    folder=folder.resolve()
    if folder.parent!=ROOT.resolve():raise ValueError(folder)
    snapshots=sorted(folder.glob('[0-9]*.wram'))
    keep=set()
    if folder.name.startswith('celebrate-'):
        rows=list(csv.reader((folder/'motion-steps.csv').open()))
        for intro in (True,False):
            row=next(r for r in rows if (bytes.fromhex(r[2])[5]==14 if intro else bytes.fromhex(r[2])[5:7]==b'\x08\x06'))
            keep.add(next(p.stem for p in snapshots if int(p.stem)>=int(row[0])))
    elif folder.name.startswith('throw-'):
        keep.add(next(p.stem for p in snapshots if int(p.stem)>=2420))
    else:return
    for p in folder.iterdir():
        if p.stem.isdecimal() and p.stem not in keep and p.suffix in ('.json','.wram','.vram','.oam','.cgram','.rgb565'):
            p.unlink()

if __name__=='__main__':
    for name,identity in ROSTER:
        for folder in (ROOT/f'celebrate-{identity}',ROOT/f'throw-{name}'):
            if (folder/'capture-complete.txt').exists():compact(folder)
