"""Recover victim physics, reaction scripts and hurtboxes from the supplied ROM.

--reactions captures 22 grounded and 22 jumping-defender fixtures per fighter.
The exported data is research/staging data, not linked into the selected ROM.
"""
import csv
import hashlib
import json
import struct
from pathlib import Path
from PIL import Image
from graphics import sprite_canvas, palette
from export_motion_profiles import key

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/recovered-combat/reactions'
ROM_PATH = ROOT / 'assets/Street Fighter Alpha 2 (USA).sfc'
ROM = ROM_PATH.read_bytes()

def word(b, p): return int.from_bytes(b[p:p+2], 'little')
def fixed(b, p): return int.from_bytes(b[p:p+3], 'little')
def signed(n): return (n + 32768) % 65536 - 32768
def digest(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def physics(b): return list(struct.unpack_from('<hhhh', b, 0x32))

def main():
    OUT.mkdir(parents=True, exist_ok=True)
    # BF is mirrored to ROM bank 1F, not 3F, in this S-DD1 mapping.
    tables = {name: [list(struct.unpack_from('<hhhh', ROM, addr+i*8))
                     for i in range(42)]
              for name, addr in [('launch', 0x1fa8bc), ('bounce', 0x1fab5c)]}
    result = dict(units='signed 8.8; tables ordered vx, ax, vy, ay', tables=tables,
                  reaction_classes=[list(ROM[0x1fd6be+i*2:0x1fd6c0+i*2]) for i in range(30)],
                  fighters={}, provenance={str(ROM_PATH.relative_to(ROOT)): digest(ROM_PATH)})
    checks = dict(initializations=0, physics_updates=0, animation_entries=0,
                  pose_observations=0, mirrored_updates=0)
    vectors = []
    for name in ('ryu', 'ken'):
        folder = ROOT / f'build/reference-timing/reactions-clean-{name}'
        ram = (folder / 'initial.wram').read_bytes()
        initial = ram[0x980:0xa80]
        base = word(initial, 0xf6)
        bank = (initial[0xee]-126)*65536
        char = initial[0xa2]
        assert ROM[0x1fa0e3+char] == 0  # Both fighters use the ordinary weight table.
        animation_table = base + word(ROM, 0x1f9fbc+char*2)
        descriptor_base = base + word(ROM, 0x1f9f92+char*2)
        data = dict(scripts={}, descriptors={}, poses={}, launches=[], phases={}, contacts=[])
        result['fighters'][name] = data
        # Include all reaction selectors through the uppercut-specific selector 34.
        for selector in range(35):
            p = base + word(ram, bank+animation_table+selector*2)
            entries = []
            for _ in range(128):
                e = list(ram[bank+p:bank+p+4])
                entries.append(dict(pointer=p, duration=e[0], flags=e[1], pose=e[2], descriptor=e[3]))
                p += 4
                if e[1] & 128: break
            else: raise AssertionError((name, selector, 'unterminated reaction script'))
            data['scripts'][selector] = dict(entries=entries, loop_pointer=base+word(ram, bank+p))
        pending = {}
        for row in csv.reader((folder/'reaction-physics.csv').open()):
            tick, pc, raw = int(row[0]), row[1], bytes.fromhex(row[2])
            if pc in ('c1fb54', 'c1fbd6', 'c1ef44'):
                pending[pc] = (tick, raw)
                continue
            entry_pc = {'c1fb98':'c1fb54', 'c1fc0c':'c1fbd6', 'c1f293':'c1ef44'}[pc]
            before_tick, before = pending.pop(entry_pc)
            assert tick == before_tick
            if pc != 'c1f293':
                kind = 'launch' if pc == 'c1fb98' else 'bounce'
                assert before[0x74] == 0  # Custom-combo physics is a separate table.
                index = before[0x45] & 63
                vx, ax, vy, ay = tables[kind][index]
                if not before[0x25]: vx, ax = -vx, -ax
                assert physics(raw) == [vx, vy, ax, ay], (name, tick, kind, index)
                assert raw[8:14] == before[8:14], (name, tick, 'launch reset position')
                data['launches'].append(dict(tick=tick, phase=(tick-2400)//220, kind=kind,
                    reaction=raw[0x43], modifier=raw[0x45], index=index,
                    height_fixed=word(raw, 0x4c)*256-fixed(raw, 11), physics=physics(raw)))
                checks['initializations'] += 1
            else:
                vx, vy, ax, ay = physics(before)
                expected = [(fixed(before,8)+vx)&0xffffff,
                            (fixed(before,11)-vy)&0xffffff, signed(vx+ax), signed(vy+ay)]
                actual = [fixed(raw,8),fixed(raw,11),*physics(raw)[:2]]
                assert expected == actual, (name, tick, expected, actual)
                vectors.append([fixed(before,8),fixed(before,11),vx,vy,ax,ay,*actual])
                checks['physics_updates'] += 1
                # Exercise the exact opposite-facing arithmetic, including fractions.
                vectors.append([(0xffffff-fixed(before,8)),fixed(before,11),-vx,vy,-ax,ay,
                                0xffffff-actual[0],actual[1],-actual[2],actual[3]])
                checks['mirrored_updates'] += 1
        rows = [(int(r[0]), bytes.fromhex(r[2])) for r in csv.reader((folder/'impact-steps.csv').open())]
        assert rows[-1][0]>=12077, (name,'incomplete capture')
        for tick, b in rows:
            phase = (tick-2400)//220
            if b[5] != 2: continue
            trace = data['phases'].setdefault(phase, [])
            trace.append(dict(tick=tick, handler=b[6], substate=b[7], pause=b[0x2e],
                reaction=b[0x43], modifier=b[0x45], knockdown=b[0xb7], juggle=b[0x4e],
                x_fixed=fixed(b,8), height_fixed=word(b,0x4c)*256-fixed(b,11),
                physics=physics(b), pose=b[0x21], entry=word(b,0x1a), timer=b[0x1e],
                descriptor=word(b,0x1c)))
            if b[6:8] == b'\0\0': continue  # Collision has not initialized the reaction yet.
            p = word(b,0x1a)
            e = ram[bank+p:bank+p+4]
            assert e[2] == b[0x21] and e[1] == b[0x1f], (name,tick,'animation entry')
            assert descriptor_base+e[3]*16 == word(b,0x1c), (name,tick,'descriptor')
            checks['animation_entries'] += 1
            desc = ram[bank+word(b,0x1c):bank+word(b,0x1c)+16]
            boxes = []
            for slot in range(3):
                q = word(b,0xd6+slot*2)+desc[slot]*4
                boxes.append(list(struct.unpack_from('bbbB',ram,bank+q)) if desc[slot] else [0]*4)
            data['descriptors'][e[3]] = dict(raw=desc.hex(), hurtboxes=boxes,
                mask=sum(1<<i for i in range(3) if desc[i]), juggle_allowance=desc[11])
        library = ROOT / f'build/extracted/{name}'
        known = {key(Image.open(p).convert('RGBA')): int(p.stem.split('-')[1]) for p in library.glob('pose-*.png')}
        snapshots=sorted(folder.glob('*.json'))
        # Fire reactions temporarily tint CGRAM. Use the same fighter's first
        # neutral snapshot palette, preserving the captured indexed sprite art.
        neutral_palette=palette(snapshots[0].with_suffix('.cgram'))
        assert json.loads(snapshots[0].read_text())['draw_origins'][1][2] == 0
        for path in snapshots:
            origin = json.loads(path.read_text())['draw_origins'][1]
            im = sprite_canvas(path.with_suffix(''), {7}, neutral_palette)
            box = im.getbbox()
            assert box and box[0]>0 and box[2]<256 and box[1]>0 and box[3]<256, (path,'clipped pose')
            im = im.crop(box)
            dx = box[0]-origin[0]
            if not origin[3]&64:
                im = im.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
                dx = origin[0]-box[2]+1
            filename = f'{name}-source-pose-{origin[2]:03}.png'
            im.save(OUT/filename)
            data['poses'][origin[2]] = dict(image=filename, dx=dx, dy=box[1]-origin[1],
                library_pose=known.get(key(im)), source=str(path.relative_to(ROOT)))
            checks['pose_observations'] += 1
        for path in sorted(folder.glob('*-c0a646.wram')):
            hit=path.read_bytes();tick=int(path.name[:6]);p=word(hit,0x1c);attack_bank=hit[0x1e]
            attack=(hit[(attack_bank-126)*65536+p:][:28] if attack_bank in (126,127)
                    else ROM[((attack_bank&63)<<16)+p:][:24])
            before_path=path.with_name(path.name.replace('c0a646','c0a356'))
            before=before_path.read_bytes();victim=word(hit,0x14)
            data['contacts'].append(dict(tick=tick,phase=(tick-2400)//220,attack=attack.hex(),
                airborne=before[victim+0x30],reaction=hit[victim+0x43],modifier=hit[victim+0x45],
                knockdown=hit[victim+0xb7],juggle_before=before[victim+0x4e]))
        if name=='ken':
            juggle=[v for v in data['contacts'] if v['phase']==43]
            assert [(v['juggle_before'],v['reaction'],v['knockdown']) for v in juggle]==[(0,3,0),(1,3,0)]
            checks['ryu_air_mp_two_hit_reference']=True
        for path in [folder/'initial.wram', folder/'reaction-physics.csv',folder/'impact-steps.csv',
                     *folder.glob('*-c0a646.wram'),*folder.glob('*-c0a356.wram'),
                     *folder.glob('*.json'),*folder.glob('*.vram'),*folder.glob('*.oam'),*folder.glob('*.cgram')]:
            result['provenance'][str(path.relative_to(ROOT))] = digest(path)
    result['checks'] = checks
    result['production_integrated'] = False
    (OUT/'reactions.json').write_text(json.dumps(result,indent=2)+'\n')
    (OUT/'physics-vectors.txt').write_text('\n'.join(' '.join(map(str,v)) for v in vectors)+'\n')
    print(json.dumps(checks))

if __name__ == '__main__': main()
