#!/usr/bin/env python3
"""Batch-test public Lix replay proofs against MegaLemmings host physics.

The scanner reconstructs the exact source-index ordering used by lix_source.py,
matches each replay's $FILENAME to a preserved MegaLemmings level, sweeps a
small global replay-tick offset, and records wins plus the best non-winning run.
It does not modify MEGALEMM.DAT or the verified-solution list.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import re
import subprocess
import sys

SCRIPT_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(SCRIPT_DIR))
from lix_source import level_paths  # noqa: E402

RESULT_RE = re.compile(
    r"level=(?P<level>\d+) title=(?P<title>.*?) offset=(?P<offset>-?\d+) "
    r"events=(?P<events>\d+) ticks=(?P<ticks>\d+) mode=(?P<mode>\d+) "
    r"spawned=(?P<spawned>\d+) saved=(?P<saved>\d+) dead=(?P<dead>\d+) "
    r"replay_failed=(?P<failed>\d+) replay_tick=(?P<replay_tick>\d+)"
)


def norm_rel(s: str) -> str:
    s = s.strip().replace('\\', '/').lstrip('/')
    if s.startswith('levels/'):
        s = s[7:]
    return s.lower()


def replay_filename(path: Path) -> str | None:
    try:
        for line in path.read_text(errors='replace').splitlines():
            if line.startswith('$FILENAME '):
                return line[len('$FILENAME '):].strip()
    except OSError:
        return None
    return None


def replay_event_count(path: Path) -> int:
    try:
        return sum(1 for line in path.read_text(errors='replace').splitlines()
                   if line.startswith('! '))
    except OSError:
        return 0


def parse_probe(text: str) -> dict | None:
    m = RESULT_RE.search(text)
    if not m:
        return None
    d = m.groupdict()
    for k in ('level', 'offset', 'events', 'ticks', 'mode', 'spawned',
              'saved', 'dead', 'failed', 'replay_tick'):
        d[k] = int(d[k])
    d['won'] = d['mode'] == 5 and d['failed'] == 0
    return d


def better(a: dict | None, b: dict) -> bool:
    """Whether b is a better diagnostic run than a."""
    if a is None:
        return True
    ka = (a['won'], a['saved'], -a['failed'], a['spawned'], -a['dead'])
    kb = (b['won'], b['saved'], -b['failed'], b['spawned'], -b['dead'])
    return kb > ka


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument('lix_root', type=Path,
                    help='Lix data root containing levels/ and images/')
    ap.add_argument('replay_root', type=Path,
                    help='root of a lemforum-replays checkout')
    ap.add_argument('--manifest', type=Path,
                    default=SCRIPT_DIR / 'MegaLemmings_manifest.json')
    ap.add_argument('--verified', type=Path,
                    default=SCRIPT_DIR / 'MegaLemmings_verified_solutions.json')
    ap.add_argument('--probe', type=Path,
                    default=SCRIPT_DIR.parent / 'host' / 'replay_probe')
    ap.add_argument('--offset-min', type=int, default=-100)
    ap.add_argument('--offset-max', type=int, default=-30)
    ap.add_argument('--max-ticks', type=int, default=20000)
    ap.add_argument('--skip-verified', action='store_true')
    ap.add_argument('--max-events', type=int, default=512,
                    help='ignore larger replays unsupported by replay_probe')
    ap.add_argument('--output', type=Path,
                    default=SCRIPT_DIR / 'MegaLemmings_replay_matrix.json')
    args = ap.parse_args()

    if args.offset_min > args.offset_max:
        ap.error('--offset-min must be <= --offset-max')
    for p, what in ((args.lix_root / 'levels', 'Lix levels directory'),
                    (args.replay_root, 'replay root'), (args.probe, 'replay_probe')):
        if not p.exists():
            ap.error(f'{what} not found: {p}')

    manifest = json.loads(args.manifest.read_text())
    mega_by_source = {
        int(x['source_index']): x for x in manifest['levels']
        if x.get('kind') == 'preserved' and 'source_index' in x
    }
    verified = set()
    if args.verified.exists():
        verified = {int(x['level']) for x in json.loads(args.verified.read_text())}

    source_paths = level_paths(args.lix_root)
    source_by_name = {}
    lvroot = (args.lix_root / 'levels').resolve()
    for idx, p in enumerate(source_paths):
        try:
            rel = p.resolve().relative_to(lvroot).as_posix()
        except ValueError:
            continue
        source_by_name[norm_rel(rel)] = idx

    matches = []
    unmatched = 0
    for rp in sorted(args.replay_root.rglob('*.txt')):
        fn = replay_filename(rp)
        if not fn:
            continue
        src = source_by_name.get(norm_rel(fn))
        if src is None or src not in mega_by_source:
            unmatched += 1
            continue
        mega = int(mega_by_source[src]['index'])
        if args.skip_verified and mega in verified:
            continue
        events = replay_event_count(rp)
        if events > args.max_events:
            continue
        matches.append((mega, src, rp, fn, events))

    results = []
    total = len(matches)
    for n, (mega, src, rp, fn, events) in enumerate(matches, 1):
        best = None
        win = None
        for off in range(args.offset_min, args.offset_max + 1):
            cp = subprocess.run(
                [str(args.probe), str(mega), str(off), str(rp), str(args.max_ticks)],
                text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                check=False,
            )
            run = parse_probe(cp.stdout)
            if not run:
                continue
            if better(best, run):
                best = run
            if run['won']:
                win = run
                break
        row = {
            'level': mega,
            'title': mega_by_source[src].get('title', ''),
            'source_index': src,
            'source_filename': fn,
            'replay': rp.relative_to(args.replay_root).as_posix(),
            'events': events,
            'verified_before_scan': mega in verified,
            'win': win,
            'best': best,
        }
        results.append(row)
        state = f"WIN @{win['offset']}" if win else (
            f"best saved={best['saved']} fail={best['failed']} @{best['offset']}"
            if best else 'no probe result')
        print(f'[{n}/{total}] {mega:3d} {row["title"]}: {state}', flush=True)

    # Sort by level, then put wins / stronger diagnostics first within a level.
    results.sort(key=lambda r: (r['level'], 0 if r['win'] else 1,
                                -(r['best']['saved'] if r['best'] else -1),
                                r['events'], r['replay']))
    summary = {
        'matched_replays': len(results),
        'matched_levels': len({r['level'] for r in results}),
        'winning_replays': sum(bool(r['win']) for r in results),
        'winning_levels': len({r['level'] for r in results if r['win']}),
        'new_winning_levels': len({r['level'] for r in results
                                  if r['win'] and r['level'] not in verified}),
        'unmatched_replays': unmatched,
        'offset_min': args.offset_min,
        'offset_max': args.offset_max,
    }
    payload = {'summary': summary, 'results': results}
    args.output.write_text(json.dumps(payload, indent=2) + '\n')
    print(json.dumps(summary, sort_keys=True))
    print(f'wrote {args.output}')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
