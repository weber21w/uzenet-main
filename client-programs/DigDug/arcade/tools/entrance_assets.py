"""Compile native entrance changes, full-size arcade cartoons, and rich intro palettes."""
import json, gzip

def build(root, tiles, palette, encode):
    assets = root / 'assets/arcade'
    trace = root / 'arcade/generated/entrance-rom-trace.json'
    frames = json.loads(
        trace.read_text() if trace.exists() else gzip.decompress(trace.with_suffix('.json.gz').read_bytes())
    )[:1181]
    chars = (assets / 'dd1.9').read_bytes()
    master = (assets / '136007.113').read_bytes()
    pf_gfx = (assets / 'dd1.11').read_bytes()
    sp_clut = (assets / '136007.111').read_bytes()
    sp_rom = b''.join((assets / f'dd1.{n}').read_bytes() for n in (15, 14, 13, 12))

    def rgb(v):
        return ((v & 7) * 255 // 7, ((v >> 3) & 7) * 255 // 7, ((v >> 6) & 3) * 255 // 3)
    def prom(v):
        return (
            33 * (v & 1) + 71 * ((v >> 1) & 1) + 151 * ((v >> 2) & 1),
            33 * ((v >> 3) & 1) + 71 * ((v >> 4) & 1) + 151 * ((v >> 5) & 1),
            71 * ((v >> 6) & 1) + 151 * ((v >> 7) & 1),
        )

    # Rich arcade intro palettes:
    #   pal[11] = 0xe8 RGB(0,182,255)  arcade cyan (Dig Dug cartoon gloves/helmet)
    #   pal[12] = 0xd0 RGB(0,72,255)   arcade cobalt (cartoon outlines)
    #   pal[13] = 0x80 RGB(0,0,170)    arcade deep navy sky (0x52 / 0x8C)
    #   pal[14] = 0x36 (Phase 0 yellow ground behind DIG DUG) / 0x00 (Title/Phase 1/Tutorial black)
    ent_pal = list(palette)
    ent_pal[11] = 0xe8
    ent_pal[12] = 0xd0
    ent_pal[13] = 0x80
    ent_pal[14] = 0x36
    intro_black_pal = list(ent_pal)
    intro_black_pal[14] = 0x00

    # Keep mapping[] populated for host/compat tools without inflating arcade_title_tiles.
    mapping = [0] * 256
    for code in sorted({v for f in frames for v in f['tiles']}):
        target = prom(master[((code >> 4) & 14) | ((code >> 3) & 2)])
        colour = min(range(15), key=lambda n: sum((a - b) ** 2 for a, b in zip(rgb(palette[n]), target)))
        pixels = [colour if chars[(code & 127) * 8 + 7 - x] & (1 << y) else 0 for y in range(8) for x in range(8)]
        data = [encode[pixels[n] | (pixels[n + 1] << 4)] for n in range(0, 64, 2)]
        mapping[code] = tiles.index(data) if data in tiles else 0

    # Verify solid yellow ground is at tile index 42 (from DIG DUG yellow letter interior).
    solid_yellow = [encode[4 | (4 << 4)]] * 32
    assert tiles[42] == solid_yellow, ('Expected solid yellow at title tile 42', tiles.index(solid_yellow))

    # Append 8 authentic Playfield Map #3 top tiles to arcade_title_tiles (slots 110..117):
    #   110: deep navy sky (pal[13])
    #   111: wavy navy/yellow horizon (dd1.11 tile 0x51)
    #   112..117: serrated tunnel-carving masks (dd1.9 0x02, 0x03, 0x04, 0x05, 0x08, 0x09)
    #             including authentic rounded bottom corners 0x04/0x05 over yellow pal[4].
    def pack_tile(px):
        return [encode[px[n] | (px[n + 1] << 4)] for n in range(0, 64, 2)]
    def append_tile(px):
        tiles.append(pack_tile(px))
        return len(tiles) - 1

    ent_blue = append_tile([13] * 64)
    raw51 = pf_gfx[0x51 * 16:0x51 * 16 + 16]
    horiz_px = []
    for y in range(8):
        for x in range(8):
            b = raw51[(8 if y < 4 else 0) + (7 - x)]
            pen = bool(b & (8 >> (y & 3))) + 2 * bool(b & (128 >> (y & 3)))
            horiz_px.append(4 if pen == 1 else 13)
    ent_horiz = append_tile(horiz_px)
    for mcode in (2, 3, 4, 5, 8, 9):
        append_tile([0 if chars[mcode * 8 + 7 - x] & (1 << y) else 4 for y in range(8) for x in range(8)])
    assert (ent_blue, ent_horiz, len(tiles)) == (110, 111, 118), (ent_blue, ent_horiz, len(tiles))

    # Decode the 12 original double-size (32x32) layered cartoon sprites (slots 0x0a..0x20)
    # into a dedicated 114-tile bottom bank (arcade_entrance_bot_tiles) with solid yellow at
    # slot 42 (matching arcade_title_tiles[42] for seamless sprite blitting across row 14).
    f0 = frames[0]
    canvas = [[4] * 224 for _ in range(64)]
    allowed = [1, 2, 3, 4, 5, 9, 10, 11, 12]
    for s in range(0x0a // 2, 0x20 // 2 + 1):
        code, col, x, y, fl = f0['sprites'][s * 5:s * 5 + 5]
        sx = x - 17
        sy = y + 16 - 160
        cols = []
        for p in range(4):
            ci = sp_clut[(col & 63) * 4 + p] & 15
            if p == 0 or ci == 15:
                cols.append(None)
            else:
                target = prom(master[16 + ci])
                cols.append(min(allowed, key=lambda n: sum((a - b) ** 2 for a, b in zip(rgb(ent_pal[n]), target))))
        base = (code & 0xc0) | ((code & 0x3f) << 2)
        for q, sub in enumerate((base + 2, base, base + 3, base + 1)):
            for py in range(16):
                for px in range(16):
                    at = ((py & 8) << 1) + (((px & 8) ^ 8) << 2) + (7 - (px & 7)) + 2 * (py & 4)
                    b = sp_rom[sub * 64 + at]
                    pen = bool(b & (8 >> (py & 3))) + 2 * bool(b & (128 >> (py & 3)))
                    c = cols[pen]
                    if c is not None:
                        dx, dy = sx + (q % 2) * 16 + px, sy + (q // 2) * 16 + py
                        if 0 <= dx < 224 and 0 <= dy < 64:
                            canvas[dy][dx] = c

    # Build 114-tile bottom bank in deterministic scan order (skipping reserved slot 42 = yellow):
    #   1. Dig Dug: rows 0..7, cols 2..9 (8x8 box, 8-byte bitmask, bit c = col 2+c)
    #   2. Pooka:   rows 4..7, cols 15..18 (4x4 box, all 16 cells non-yellow)
    #   3. Fygar:   rows 0..7, cols 19..26 (8x8 box, 8-byte bitmask, bit c = col 19+c)
    bot_tiles = []
    def push_bot_tile(data):
        if len(bot_tiles) == 42:
            bot_tiles.append(solid_yellow)
        idx = len(bot_tiles)
        bot_tiles.append(data)
        return idx

    bot_mask = []
    # 1. Dig Dug (8 rows x 8 cols at cols 2..9)
    for r in range(8):
        m = 0
        for c in range(8):
            px = [canvas[r * 8 + y][(2 + c) * 8 + x] for y in range(8) for x in range(8)]
            if any(v != 4 for v in px):
                m |= 1 << c
                push_bot_tile(pack_tile(px))
        bot_mask.append(m)
    # 2. Pooka (4 rows x 4 cols at rows 4..7, cols 15..18)
    for r in range(4, 8):
        for c in range(15, 19):
            px = [canvas[r * 8 + y][c * 8 + x] for y in range(8) for x in range(8)]
            assert any(v != 4 for v in px)
            push_bot_tile(pack_tile(px))
    # 3. Fygar (8 rows x 8 cols at cols 19..26)
    for r in range(8):
        m = 0
        for c in range(8):
            px = [canvas[r * 8 + y][(19 + c) * 8 + x] for y in range(8) for x in range(8)]
            if any(v != 4 for v in px):
                m |= 1 << c
                push_bot_tile(pack_tile(px))
        bot_mask.append(m)
    # Verify no stray non-yellow cartoon pixels exist outside the 3 boxes.
    for r in range(8):
        for c in range(28):
            in_dd = 2 <= c <= 9
            in_pk = 4 <= r <= 7 and 15 <= c <= 18
            in_fg = 19 <= c <= 26
            if not (in_dd or in_pk or in_fg):
                assert all(canvas[r * 8 + y][c * 8 + x] == 4 for y in range(8) for x in range(8)), (r, c)
    assert len(bot_tiles) == 114 and bot_tiles[42] == solid_yellow and len(bot_mask) == 16

    # Compact lossless entrance sprite replay:
    # Track the 7 independent slots directly into their exact arcade_enemies byte offsets,
    # plus logo_y (offset 70) and phase (offset 71). Runtime derives namco slots 10..12
    # (offsets 50..64) from slot 9 and shovel slot 13 (offsets 65..69) from slot 0 with
    # 0 mismatches across all 1,181 native ticks.
    all_slots = [0x22, 0x64, 0x6c, 2, 4, 6, 0x24, 0x26, 0x28, 0x54, 0x56, 0x58, 0x5a, 0]
    tracked = [
        (0, 0x22), (5, 0x64), (10, 0x6c),
        (30, 0x24), (35, 0x26), (40, 0x28), (45, 0x54),
    ]
    def full_state(f):
        return [v for slot in all_slots for v in f['sprites'][slot // 2 * 5:slot // 2 * 5 + 5]] + [f['sprites'][0x40 // 2 * 5 + 3]]
    def tracked_map(f):
        d = {}
        for off, slot in tracked:
            for k in range(5):
                d[off + k] = f['sprites'][slot // 2 * 5 + k]
        d[70] = f['sprites'][0x40 // 2 * 5 + 3]
        d[71] = f['phase'] & 15
        return d

    dt_table = (1, 2, 4, 60)
    patterns = []
    events = []
    prev = tracked_map(frames[0])
    prev_t = 0
    for t, f in enumerate(frames[1:], 1):
        cur = tracked_map(f)
        diffs = [(idx, (cur[idx] - prev[idx]) & 255) for idx in sorted(cur) if cur[idx] != prev[idx]]
        if diffs:
            if diffs not in patterns:
                patterns.append(diffs)
            dt = t - prev_t
            assert dt in dt_table, ('Unexpected entrance dt', dt)
            token = (dt_table.index(dt) << 6) | patterns.index(diffs)
            events.append(token)
            prev_t = t
            prev = cur
    assert len(patterns) <= 64, len(patterns)

    # Deduplicate (target_idx, delta) pairs across all patterns into a compact 2-byte pair table.
    pair_list = sorted({pair for pat in patterns for pair in pat})
    assert len(pair_list) <= 255
    pair_bytes = [v for pair in pair_list for v in pair]
    offsets = []
    pat_data = []
    for pat in patterns:
        offsets.extend((len(pat_data) & 255, len(pat_data) >> 8))
        pat_data.append(len(pat))
        for pair in pat:
            pat_data.append(pair_list.index(pair))

    # Repeat-compress the 1-byte (dt_code<<6 | pid) token stream.
    def repeat(at):
        best = (0, 1, 1)
        for length in range(1, min(64, (len(events) - at) // 2) + 1):
            count = 1
            while count < 255 and events[at + count * length:at + (count + 1) * length] == events[at:at + length]:
                count += 1
            saving = count * length - length - 2
            if saving > best[0]:
                best = (saving, count, length)
        return best

    stream = []
    at = 0
    while at < len(events):
        saving, count, length = repeat(at)
        if saving <= 0:
            length = 1
            while length < 255 and at + length < len(events) and repeat(at + length)[0] <= 0:
                length += 1
            count = 1
        stream.extend((count, length, *events[at:at + length]))
        at += count * length

    # Independently simulate our exact runtime decoder & derived slots across all 1,181 frames!
    sim = list(full_state(frames[0]))
    sim_phase = frames[0]['phase'] & 15
    expanded = []
    at = 0
    while at < len(stream):
        count, length = stream[at:at + 2]
        expanded += stream[at + 2:at + 2 + length] * count
        at += length + 2
    assert expanded == events
    ev_i = 0
    wait = 0
    for tick in range(1, 1181):
        if wait == 0 and ev_i < len(expanded):
            tok = expanded[ev_i]
            wait = dt_table[tok >> 6]
        wait -= 1
        if wait == 0 and ev_i < len(expanded):
            tok = expanded[ev_i]
            ev_i += 1
            pid = tok & 63
            off = offsets[pid * 2] | (offsets[pid * 2 + 1] << 8)
            cnt = pat_data[off]
            for k in range(cnt):
                pair_id = pat_data[off + 1 + k]
                idx, delta = pair_bytes[pair_id * 2], pair_bytes[pair_id * 2 + 1]
                if idx == 71:
                    sim_phase = (sim_phase + delta) & 255
                else:
                    sim[idx] = (sim[idx] + delta) & 255
            # Derive namco slots 10..12 from slot 9
            x0, y0 = sim[47], sim[48]
            for k in range(1, 4):
                sim[45 + k * 5 + 2] = min(241, x0 + k * 16)
                sim[45 + k * 5 + 3] = y0
            # Derive shovel slot 13 from slot 0
            sim[65], sim[66], sim[69] = 56, 6, 0
            if sim[0] < 4:
                sim[67], sim[68] = sim[2], sim[3]
            else:
                sim[67], sim[68] = 0, 0
        assert sim == full_state(frames[tick]) and sim_phase == (frames[tick]['phase'] & 15), (
            f'Entrance sim mismatch at tick {tick}'
        )
    assert ev_i == len(expanded)

    return dict(
        mapping=mapping,
        decor=[],
        initial_sprites=full_state(frames[0]),
        initial_runs=[1, 0],
        patterns=pat_data,
        offsets=offsets,
        stream=stream,
        pairs=pair_bytes,
        pattern_count=len(patterns),
        duration=1180,
        bot_tiles=bot_tiles,
        bot_mask=bot_mask,
        entrance_palette=ent_pal,
        intro_black_palette=intro_black_pal,
    )
