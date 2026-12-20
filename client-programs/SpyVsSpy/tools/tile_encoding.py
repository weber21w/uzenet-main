"""Native color-pair lookup encodings.

The legacy raster uses a 15-color, 226-vertex walk and reserves guard offsets.
The SPI raster uses a closed four-color walk for each background palette and
all 256 foreground pairs from a sixteen-color walk. Its LDD access reads the
closing vertex from a separate wrap byte without advancing the LUT pointer.
"""


def pair_tables():
    remaining = [list(range(15)) for _ in range(15)]
    stack, reversed_path = [0], []
    while stack:
        node = stack[-1]
        if remaining[node]:
            stack.append(remaining[node].pop())
        else:
            reversed_path.append(stack.pop())
    path = bytes(reversed(reversed_path))
    encode = {(left | (right << 4)): i for i, (left, right) in enumerate(zip(path, path[1:]))}
    assert len(path) == 226 and len(encode) == 225
    return encode, path + bytes(256 - len(path))


def stream_pair_tables():
    """Closed four-color walk; repeat its 16 vertices in each BG LUT page."""
    remaining = [list(range(4)) for _ in range(4)]
    stack, reverse = [0], []
    while stack:
        if remaining[stack[-1]]:
            stack.append(remaining[stack[-1]].pop())
        else:
            reverse.append(stack.pop())
    path = bytes(reversed(reverse))
    encode = {(a | b << 2): i for i, (a, b) in enumerate(zip(path, path[1:]))}
    assert len(encode) == 16 and len(path) == 17 and path[0] == path[-1] == 0
    return encode, path


def stream_foreground_tables():
    """All 256 pairs of 16 colors; LDD reads the closing color at LUT+256."""
    remaining = [list(range(16)) for _ in range(16)]
    stack, reverse = [0], []
    while stack:
        if remaining[stack[-1]]:
            stack.append(remaining[stack[-1]].pop())
        else:
            reverse.append(stack.pop())
    path = bytes(reversed(reverse))
    encode = {(a | b << 4): i for i, (a, b) in enumerate(zip(path, path[1:]))}
    assert len(encode) == 256 and len(path) == 257 and path[0] == path[-1] == 0
    assert encode[0] == 255
    return encode, path
