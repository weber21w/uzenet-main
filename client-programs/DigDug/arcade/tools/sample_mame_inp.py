#!/usr/bin/env python3
"""Make a separate INP with P1 input held across each Uzebox logic-tick group.

The first sampled P1 direction/pump level wins within a port video field.
No changes to original timestamps, DIPs, coins, P2 inputs, ROM or original INP.
MAME must independently replay this derived movie before port comparison.
"""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
import zlib
from capture_mame_inp import FRAME, decode
from replay_mame_cuzebox import NUM, DEN


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('movie', type=Path)
    p.add_argument('--port-trace', type=Path, required=True)
    p.add_argument('--captured-groups', action='store_true', help='Use recorded field groups/round anchors, including traces awaiting a matching MAME reference')
    p.add_argument('--output', type=Path, required=True)
    a = p.parse_args()
    if a.output.resolve() == a.movie.resolve():
        raise ValueError('The original movie must be preserved')
    report, _ = decode(a.movie)
    encoded = a.port_trace.read_bytes()
    trace = json.loads(gzip.decompress(encoded))
    result = trace['result']
    assert result['source_sha256'] == report['source_sha256']
    assert result['passed'] or a.captured_groups
    anchor, delay = result['native_anchor_frame'], result['input_delay_ticks']
    first = trace['rows'][0]
    # Each field adds NUM-DEN once, regardless of whether it emits one or two
    # logic ticks. Undo one field's addition, then validate every saved group.
    remainder = (int.from_bytes(bytes(first['state']['arcade_game_state'][13:17]), 'little')
                 - (NUM - DEN)) % DEN
    initial = remainder
    groups = []
    if a.captured_groups:
        previous_frame = anchor-1
        previous_remainder = initial
        for row in trace['rows']:
            native, count = row['first_native_frame'], row['ticks']
            after = int.from_bytes(bytes(row['state']['arcade_game_state'][13:17]), 'little')
            before = (after - (NUM-DEN)) % DEN
            assert count == 1 + (before + NUM-DEN >= DEN)
            assert row['native_frame'] == native + count-1
            if native == previous_frame+1:
                assert before == previous_remainder
            else:
                assert any(e['from_native_frame'] == previous_frame and e['to_native_frame'] == native
                           for e in result.get('round_transitions', []))
            groups.append(dict(first_native_frame=native, ticks=count, input_frame=native-delay))
            previous_frame, previous_remainder = row['native_frame'], after
        assert len(groups) == result['port_fields']
    else:
        native = anchor
        for row in trace['rows']:
            count = 1 + (remainder + NUM - DEN >= DEN)
            remainder = (remainder + NUM - DEN) % DEN
            assert row['native_frame'] == native + count - 1
            assert remainder == int.from_bytes(bytes(row['state']['arcade_game_state'][13:17]), 'little')
            native += count
        remainder, native = initial, anchor
        while native < report['frames']:
            count = 1 + (remainder + NUM-DEN >= DEN)
            if native+count > report['frames']:
                break
            remainder = (remainder + NUM-DEN) % DEN
            groups.append(dict(first_native_frame=native, ticks=count, input_frame=native-delay))
            native += count
    source = a.movie.read_bytes()
    rows = [list(row) for row in FRAME.iter_unpack(zlib.decompress(source[64:]))]
    original = [row.copy() for row in rows]
    edits = []
    for group in groups:
        native, count, sample = group['first_native_frame'], group['ticks'], group['input_frame']
        for frame in range(sample + 1, sample + count):
            for index, mask, name in ((8, 15, 'P1 directions'), (10, 1, 'P1 pump')):
                before = rows[frame][index]
                after = (before & ~mask) | (original[sample][index] & mask)
                if after != before:
                    rows[frame][index] = after
                    edits.append(dict(input_frame=frame, native_tick_group_start=native,
                                      field=name, before=before, after=after))
    native = groups[-1]['first_native_frame'] + groups[-1]['ticks']
    data = source[:64] + zlib.compress(b''.join(FRAME.pack(*row) for row in rows))
    a.output.parent.mkdir(parents=True, exist_ok=True)
    a.output.write_bytes(data)
    child, _ = decode(a.output)
    assert child['frames'] == report['frames'] and child['dip_bytes'] == report['dip_bytes']
    manifest = dict(policy='hold first sampled P1 directions/pump across all logic ticks in each port field',
                    original_movie=str(a.movie), original_sha256=report['source_sha256'],
                    derived_movie=str(a.output), derived_sha256=child['source_sha256'],
                    port_trace_sha256=hashlib.sha256(encoded).hexdigest(),
                    port_elf_sha256=result['elf_sha256'], native_anchor_frame=anchor,
                    captured_groups=a.captured_groups, round_transitions=result.get('round_transitions', []),
                    input_delay_ticks=delay, initial_fractional_remainder=initial,
                    tick_num=NUM, tick_den=DEN, edited_values=edits,
                    complete_port_fields=len(groups), native_ticks=sum(g['ticks'] for g in groups),
                    last_native_frame=native-1, independent_mame_reference_required=True)
    a.output.with_suffix('.sampling.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(json.dumps(manifest, indent=2))


if __name__ == '__main__':
    main()
