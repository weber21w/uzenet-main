"""Bake and verify a 256-frame BG animation cycle through original routines."""
import copy

_cache={}


def capture(asset):
    source=asset['g']
    group=source.mem[0xFFA4]
    if group==0:
        # SkipTilesGroupAnimation updates Link tiles only (outside signed BG).
        return dict(frames=[{}]*256,loop=0,verified=0)
    phase=source.mem[0xFFA6]
    key=(group,phase,source.mem[0xFFF7]==255,
         source.mem[0xFFF6] if source.mem[0xFFF7]==255 or group in (1,17) else 0,
         bytes(source.vram[0][0x10C0:0x1100]),
         bytes(source.vram[0][0x16C0:0x1700]),bytes(source.mem[0xDCC0:0xDD00]))
    if key in _cache:
        return _cache[key]
    g=copy.deepcopy(asset['g'])
    initial=[bytes(v) for v in g.vram]
    frames=[]; changed=set()
    # Three periods distinguish one-time initialization from the stable loop.
    for frame in range(1,769):
        g.dirty_tiles.clear()
        g.mem[0xFFA6]=(phase+frame)&255
        g.mem[0xFFE7]=(phase+frame)&255
        g.call(0x1BD2,0x2C)
        changed.update((b,t) for b,t in g.dirty_tiles if 0x80<=t<0x180)
        frames.append({(b,t):bytes(g.vram[b][t*16:t*16+16]) for b,t in changed})
    # Normalize tiles not yet touched in early frames to their initial value.
    for frame in frames:
        for b,t in changed:
            frame.setdefault((b,t),initial[b][t*16:t*16+16])
    start={key:initial[key[0]][key[1]*16:key[1]*16+16] for key in changed}
    if frames[:256]==frames[256:512] and frames[255]==start:
        result=dict(frames=[start]+frames[:255],loop=0,verified=768)
    elif frames[256:512]==frames[512:] and frames[255]==frames[511]:
        result=dict(frames=[start]+frames[:511],loop=256,verified=768)
    else:
        raise ValueError('BG animation did not settle into a verified 256-frame loop')
    _cache[key]=result
    return result
