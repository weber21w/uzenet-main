"""Place whole clips outside the displayed128x80 framebuffer planes.

Only the tails of banks61/62 are allocated. Clips never cross a bank boundary;
duplicate compressed clips share their actual bytes. Returned load regions
are appended to the single AUDIO.DAT/ALL payload, not separate SD files.
"""
FRAME_BYTES = 128 * 80
REGIONS = tuple((bank * 65536 + FRAME_BYTES, (bank + 1) * 65536) for bank in (61, 62))


def place(records, encoded, indices, disk_start):
    chunks = [bytearray() for _ in REGIONS]
    shared = {}
    owners = {}
    for index in indices:
        record = records[index]
        data = encoded[index]
        if not data:
            record.update(offset=0, disk_offset=0)
            continue
        assert record['kind'] == 'sfx' and len(data) % 2 == 0
        if data in shared:
            owner = shared[data]
            record.update(offset=records[owner]['offset'], shared_with=owner)
            owners[index] = owners[owner]
            continue
        region = next((n for n, (start, end) in enumerate(REGIONS)
                       if len(chunks[n]) + len(data) <= end - start), None)
        if region is None:
            raise ValueError('Victim voices exceed unused framebuffer tails')
        start, end = REGIONS[region]
        local = len(chunks[region])
        record['offset'] = start + local
        assert (record['offset'] & 65535) >= FRAME_BYTES
        assert record['offset'] + len(data) <= end
        chunks[region].extend(data)
        owners[index] = (region, local)
        shared[data] = index
    offsets = []
    regions = []
    payload = bytearray()
    for (start, _), chunk in zip(REGIONS, chunks):
        offsets.append(disk_start + len(payload))
        if chunk:
            regions.append(dict(disk_offset=offsets[-1], address=start, bytes=len(chunk)))
            payload.extend(chunk)
    for index, (region, local) in owners.items():
        records[index]['disk_offset'] = offsets[region] + local
    assert len(payload) == sum(len(data) for data in shared)
    return bytes(payload), regions
