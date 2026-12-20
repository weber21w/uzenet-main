"""Ship throw records and shared fatality sectors, retaining sources for exporters.

Each matchup is a list of shared 512-byte disk sectors. The loader reconstructs
the original resident bundle, so playback and all embedded addresses stay intact.
"""
import json, struct, mmap

BLOCK = 512


def generate(out):
    # The unchanged source archive is much larger than a resident bundle.
    # Map it read-only so a rebuild does not commit another 73 MB copy.
    with (out/'FATAL.DAT').open('rb') as stream:
        with mmap.mmap(stream.fileno(),0,access=mmap.ACCESS_READ) as source:
            return pack_source(out,source)


def pack_source(out,source):
    cache = json.loads((out/'fatal-cache.json').read_text())
    sprites = json.loads((out/'fatal-sprites.json').read_text())
    original = json.loads((out/'fatalities.json').read_text())['bytes']
    throws = source[original:sprites['base']]
    assert len(throws) % 512 == 0
    maps, unique, blocks, offsets = [], {}, [], []
    cursor = len(throws)
    for bundle in cache['bundles']:
        data = source[bundle['offset']:bundle['offset']+bundle['bytes']]
        assert len(data) == bundle['bytes'] and len(data) % 512 == 0
        indices = []
        # Preserve 4 KiB runs: sector-level sharing causes thousands of backward
        # FAT seeks. Larger blocks keep nearly all savings with only a few seeks.
        for start in range(0, len(data), BLOCK):
            block = data[start:start+BLOCK]
            if block not in unique:
                unique[block] = len(blocks)
                blocks.extend(block[a:a+512] for a in range(0,len(block),512))
            indices.extend(range(unique[block],unique[block]+len(block)//512))
        assert len(indices)*2 <= 16384, 'Resident sector map exceeds reserved bank space'
        offsets.append(cursor)
        cursor += len(indices)*2
        maps.append(indices)
    offsets.append(cursor)
    pool = (cursor+511)//512*512
    assert pool//512+len(blocks) <= 65536
    packed = bytearray(throws)
    for indices in maps:
        packed.extend(struct.pack('<'+'H'*len(indices), *(pool//512+i for i in indices)))
    packed.extend(bytes(pool-len(packed)))
    for block in blocks:
        packed.extend(block)
    # Exhaustively reconstruct every bundle before allowing it into a ROM.
    for bundle, indices in zip(cache['bundles'], maps):
        rebuilt = b''.join(packed[pool+i*512:pool+(i+1)*512] for i in indices)
        assert rebuilt == source[bundle['offset']:bundle['offset']+bundle['bytes']]
    (out/'FATAL_PACK.DAT').write_bytes(packed)
    (out/'fatal_runtime.h').write_text(
        '#undef MK_FATALITY_BYTES\n#define MK_FATALITY_BYTES %dUL\n'
        '#undef MK_THROW_VICTIM_DISK\n#define MK_THROW_VICTIM_DISK 0UL\n' % len(packed))
    (out/'fatal_runtime_offsets.h').write_text(
        'static const u32 mk_fatal_cache_offsets[71] PROGMEM={' +
        ','.join(str(x)+'UL' for x in offsets)+'};\n')
    report = dict(source_bytes=len(source), runtime_bytes=len(packed),
                  throw_bytes=len(throws), map_bytes=cursor-len(throws),
                  shared_sectors=len(blocks), bundle_bytes=cache['bytes'],
                  saved_bytes=len(source)-len(packed), reconstructed_bundles=len(maps),
                  sharing_block_bytes=BLOCK)
    (out/'fatal-runtime.json').write_text(json.dumps(report, indent=2))
    return bytes(packed)
