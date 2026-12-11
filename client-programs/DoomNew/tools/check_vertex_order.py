#!/usr/bin/env python3
"""Check decoded geometry/gameplay equivalence after offline vertex renumbering."""
import argparse
from collections import Counter
from pathlib import Path
import struct

import gen_episode_bundle as gen


def canonical(level):
    data = dict(level['data'])
    vertices = list(struct.iter_unpack('<hh', data.pop('vertices')))
    boundary = level['meta']['line_vertex_count']
    data['line_vertices'] = Counter(vertices[:boundary])
    data['split_vertices'] = Counter(vertices[boundary:])
    formats = dict(segs='<HHbbbbBBBBBB', door_triggers='<HHB',
                   door_use_groups='<HHI', door_walk_groups='<HHI',
                   door_shoot_groups='<HHI', lift_triggers='<HHIB',
                   teleports='<HHhhBB', switches='<HHH')
    counts = dict(segs='seg_count', door_triggers='door_trigger_count',
                  door_use_groups='door_use_group_count', door_walk_groups='door_walk_group_count',
                  door_shoot_groups='door_shoot_group_count', lift_triggers='lift_trigger_count',
                  teleports='teleport_count', switches='switch_count')
    for name, fmt in formats.items():
        data[name] = [(vertices[a], vertices[b], *rest)
                      for a, b, *rest in struct.iter_unpack(fmt, data[name])][:level['meta'][counts[name]]]
    return data


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('before', type=Path)
    ap.add_argument('after', type=Path)
    ap.add_argument('before_support', type=Path)
    ap.add_argument('after_support', type=Path)
    args = ap.parse_args()
    before = gen.parse_level(args.before, args.before_support, 0)
    after = gen.parse_level(args.after, args.after_support, 0)
    assert before['meta'] == after['meta'], 'map metadata changed'
    assert before['support'] == after['support'], 'collision/navigation support changed'
    a, b = canonical(before), canonical(after)
    assert a.keys() == b.keys()
    for name in a:
        assert a[name] == b[name], f'{name} changed'
    # This map format stores collision endpoints as segment references. Those
    # must stay identical too, beyond the external blockmap checked above.
    for name in ('doom_collision_edges', 'doom_collision_door_edges'):
        arrays = [[gen.nums(body) for _, body in gen.find_arrays(p.read_text(), name)]
                  for p in (args.before, args.after)]
        assert arrays[0] == arrays[1], f'{name} changed'
    print('PASS: geometry, NOVT partitions, BSP, triggers, collision, navigation and entities are equivalent')


if __name__ == '__main__':
    main()
