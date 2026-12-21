"""Static room capacity census. Counts references, not pixel-deduplicated art.

Overworld overlays only for backgrounds; entity placements cover all maps.
Runtime spawns, boss states, HUD and mutations require a separate trace.
"""
import json
import re
from collections import Counter
from export_ladx import SRC, OUT, bytes_in


def blocks(text):
    matches = list(re.finditer(r'^(\w+)::', text, re.M))
    for i, m in enumerate(matches):
        yield m[1], text[m.end():matches[i+1].start() if i+1 < len(matches) else len(text)]


def audit():
    entities = []
    for name in ('overworld', 'indoors_a', 'indoors_b', 'color_dungeon'):
        for label, body in blocks((SRC / f'data/entities/{name}.asm').read_text()):
            placed = re.findall(r'^\s*entity\s+\$([\dA-Fa-f]+),\s*\$([\dA-Fa-f]+),\s*(ENTITY_\w+)', body, re.M)
            entities.append(dict(room=label, count=len(placed), types=dict(Counter(p[2] for p in placed))))
    attrs = {}
    for p in (SRC / 'data/object_attributes').glob('overworld_*.asm'):
        for label, body in blocks(p.read_text()):
            if label.startswith('OverworldObjectsAttrmap_'):
                values = bytes_in(body)
                assert len(values) == 1024, (label, len(values))
                attrs[label] = values
    pointers = (SRC / 'data/object_attributes/pointers.asm').read_text().split('BGAttributesPointers_Overworld::')[1]
    pointers = re.split(r'^\w+::', pointers, maxsplit=1, flags=re.M)[0]
    pointers = re.findall(r'dw\s+(OverworldObjectsAttrmap_\w+)', pointers)
    assert len(pointers) == 256
    tilemap = bytes_in((SRC / 'data/objects_tilemaps/overworld.cgb.asm').read_text())
    assert len(tilemap) == 1024
    rooms = []
    for path in (SRC / 'data/rooms_gbc_overlays').glob('*.asm'):
        for label, body in blocks(path.read_text()):
            match = re.fullmatch(r'RoomGBCOverlay([0-9A-F]{2})(.*)', label)
            if not match:
                continue
            objects = bytes_in(body.split('; Unused, padding')[0])
            assert len(objects) == 80, (label, len(objects))
            attribute = attrs[pointers[int(match[1], 16)]]
            refs = [(tilemap[obj*4+q], attribute[obj*4+q]) for obj in objects for q in range(4)]
            rooms.append(dict(room=label, cells=320, object_types=len(set(objects)),
                              flip_cells=dict(Counter(('normal','x','y','xy')[(a>>5)&3] for _,a in refs)),
                              tile_bank_references=len({(t, a & 8) for t,a in refs}),
                              tile_bank_flip_references=len({(t, a & 0x68) for t,a in refs}),
                              tile_bank_flip_palette_references=len({(t, a & 0x6f) for t,a in refs})))
    flip_cells=Counter()
    for room in rooms: flip_cells.update(room['flip_cells'])
    report = dict(scope='Static overworld overlays and all room entity placement lists; excludes dynamic states, indoor backgrounds, HUD, pixel deduplication.',
                  flip_summary=dict(cells=dict(flip_cells),
                                    rooms_using_flip=sum(any(r['flip_cells'].get(f,0) for f in ('x','y','xy')) for r in rooms),
                                    raw_patterns=sum(r['tile_bank_references'] for r in rooms),
                                    used_oriented_patterns=sum(r['tile_bank_flip_references'] for r in rooms)),
                  backgrounds=sorted(rooms, key=lambda r:r['tile_bank_references'], reverse=True),
                  entities=sorted(entities, key=lambda r:r['count'], reverse=True))
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / 'capacity-audit.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(dict(background_rooms=len(rooms), entity_lists=len(entities), flips=report['flip_summary'],
                         backgrounds=report['backgrounds'][:10], entities=report['entities'][:12]), indent=2))


if __name__ == '__main__':
    audit()
