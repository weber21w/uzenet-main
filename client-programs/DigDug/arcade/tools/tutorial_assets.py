"""Sparse assets from the executed CPU1 tutorial, with authentic navy sky and compact spans."""
import json, gzip

def build(root, palette, encode, fast_encode):
    assets = root / 'assets/arcade'
    trace = root / 'arcade/generated/tutorial-rom-trace.json'
    frames = json.loads(
        trace.read_text() if trace.exists() else gzip.decompress(trace.with_suffix('.json.gz').read_bytes())
    )
    chars = (assets / 'dd1.9').read_bytes()
    master = (assets / '136007.113').read_bytes()
    sprites = b''.join((assets / f'dd1.{n}').read_bytes() for n in (15, 14, 13, 12))
    clut = (assets / '136007.111').read_bytes()

    def rgb(v):
        return ((v & 7) * 255 // 7, ((v >> 3) & 7) * 255 // 7, ((v >> 6) & 3) * 255 // 3)
    def prom(v):
        return (
            33 * (v & 1) + 71 * ((v >> 1) & 1) + 151 * ((v >> 2) & 1),
            33 * ((v >> 3) & 1) + 71 * ((v >> 4) & 1) + 151 * ((v >> 5) & 1),
            71 * ((v >> 6) & 1) + 151 * ((v >> 7) & 1),
        )
    def nearest(target):
        return min(range(15), key=lambda n: sum((a - b) ** 2 for a, b in zip(rgb(palette[n]), target)))

    # Map arcade foreground tiles; preserve authentic deep navy sky (0x8C, master[8]) via pal[13]
    # instead of collapsing RGB(0,0,151) to black.
    tiles = [[0] * 32]
    mapping = [0] * 256
    for code in sorted({v for f in frames for v in f['tiles']}):
        prom_idx = ((code >> 4) & 14) | ((code >> 3) & 2)
        if prom_idx == 8:
            colour = 13
        else:
            colour = nearest(prom(master[prom_idx]))
        pixels = [colour if chars[(code & 127) * 8 + 7 - x] & (1 << y) else 0 for y in range(8) for x in range(8)]
        data = [encode[pixels[n] | (pixels[n + 1] << 4)] for n in range(0, 64, 2)]
        if data not in tiles:
            tiles.append(data)
        mapping[code] = tiles.index(data)
    assert len(tiles) <= 128

    def runs(values):
        result = []
        for v in values:
            if result and result[-1] == v and result[-2] < 255:
                result[-2] += 1
            else:
                result.extend((1, v))
        return result

    # Compact tutorial event stream:
    #   header: (dt: 1 byte, count: 1 byte)  [max dt == 172 <= 255]
    #   cmds:   0..69 -> sprite[cmd] = val
    #           70    -> phase = val
    #           71    -> row fill (row, tile); runtime preserves DIG DUG cols 4..23 on rows 8..13
    #           72    -> single cell (at_lo, at_hi, tile)
    #           73    -> contiguous span (at_lo, at_hi, len, tile0..tile_{len-1})
    tape = []
    events = 0
    last = frames[0]
    prev_tick = 0
    for f in frames[1:]:
        patches = []
        for n, (before, after) in enumerate(zip(last['sprites'], f['sprites'])):
            if before != after:
                patches.extend((n, after))
        if f['phase'] != last['phase']:
            patches.extend((70, f['phase']))
        count = len(patches) // 2
        for row in range(36):
            before = [mapping[v] for v in last['tiles'][row * 28:(row + 1) * 28]]
            after = [mapping[v] for v in f['tiles'][row * 28:(row + 1) * 28]]
            if before == after:
                continue
            if len(set(after)) == 1:
                patches.extend((71, row, after[0]))
                count += 1
            else:
                c = 0
                while c < 28:
                    if before[c] == after[c]:
                        c += 1
                        continue
                    c0 = c
                    while c < 28 and before[c] != after[c]:
                        c += 1
                    ln = c - c0
                    at = row * 28 + c0
                    if ln >= 2:
                        patches.extend((73, at & 255, at >> 8, ln, *after[c0:c]))
                    else:
                        patches.extend((72, at & 255, at >> 8, after[c0]))
                    count += 1
        if patches:
            dt = f['tick'] - prev_tick
            assert 1 <= dt <= 255 and count < 256, (dt, count)
            tape.extend((dt, count, *patches))
            prev_tick = f['tick']
            events += 1
        last = f

    # Initial runs for rows 14..35 (rows 0..13 are painted using arcade_title_tiles by
    # ArcadeTutorialInit so the DIG DUG logo & navy sky remain seamless across the handoff).
    bot_initial_runs = runs([mapping[v] for v in frames[0]['tiles'][14 * 28:]])

    pairs = sorted(
        {tuple(f['sprites'][n:n + 2]) for f in frames for n in range(45, 70, 5) if f['sprites'][n + 2] and f['sprites'][n + 3]}
        | {(code, 9) for code in range(72, 76)}
    )
    popup = []
    quad_masks = []
    quad_indices = []
    for code, colour in pairs:
        quad_mask = 0
        colours = []
        for p in range(4):
            index = clut[(colour & 63) * 4 + p] & 15
            target = prom(master[16 + index])
            colours.append(15 if p == 0 or index == 15 or target == (0, 0, 0) else nearest(target))
        for q in range(4):
            standard = []
            for y in range((q // 2) * 8, (q // 2 + 1) * 8):
                for x in range((q % 2) * 8, (q % 2 + 1) * 8, 2):
                    colour_pair = []
                    for px in (x, x + 1):
                        at = ((y & 8) << 1) + (((px & 8) ^ 8) << 2) + (7 - (px & 7)) + 2 * (y & 4)
                        b = sprites[code * 64 + at]
                        pen = bool(b & (8 >> (y & 3))) + 2 * bool(b & (128 >> (y & 3)))
                        colour_pair.append(colours[pen])
                    standard.append(colour_pair[0] | (colour_pair[1] << 4))
            if any(v != 255 for v in standard):
                quad_mask |= 1 << q
                packed = list(fast_encode(bytes(standard)))
                if packed not in popup:
                    popup.append(packed)
                quad_indices.append(popup.index(packed))
            else:
                quad_indices.append(255)
        quad_masks.append(quad_mask)

    return dict(
        tiles=tiles,
        mapping=mapping,
        initial_runs=runs([mapping[v] for v in frames[0]['tiles']]),
        bot_initial_runs=bot_initial_runs,
        initial_sprites=frames[0]['sprites'],
        events=tape,
        event_frames=events,
        duration=frames[-1]['tick'],
        score_pairs=[v for p in pairs for v in p],
        score_tiles=[v for tile in popup for v in tile],
        score_quad_masks=quad_masks,
        score_quad_indices=quad_indices,
    )
