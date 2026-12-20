#!/usr/bin/env python3
"""Audit host-reference multiplex plans, cache credit and a real-ROM challenge.

Plans preserve original identities with fixed SPI writes, including safe echoes
to occupied cache bytes. This is not an AVR planner or continuous native field
test. An admitted corpus is not an exhaustive source/gameplay capacity bound.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
from check_sparse_frame import expected_frame
from direct_frame_format import HEADER,PALETTES,from_sparse,to_sparse
from mux_format import plan,receive_count
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def verify(field,planned):
    assert planned['admitted'] and len(planned['rows']) == 240
    cache = bytearray(planned['initial'])
    raw = to_sparse(field)
    offsets = struct.unpack_from('<241H',raw,64)
    received = echoed = 0
    for y,row in enumerate(planned['rows']):
        assert row['y'] == y
        packet = raw[606+offsets[y]:606+offsets[y+1]]
        mask = int.from_bytes(packet[:4],'little')
        stream = row['stream']
        assert len(stream) == 84
        read = row['read_offset']
        destination = row['write_offset']
        assert struct.unpack('<HIH',row['header']) == (planned['cache_base']+read,mask,planned['cache_base']+destination)
        rebuilt = bytearray(packet[:4])
        refill = bytearray()
        at = 0
        foreground_start = read
        for cell in range(32):
            fg = mask >> cell & 1
            count = 3 if cell % 2 else 2
            record = stream[at:at+count]
            at += count
            if fg:
                rebuilt += cache[read:read+4]
                read += 4
            else:
                rebuilt += record[:2]
            if cell % 2:
                refill.append(record[-1])
            elif cell and fg:
                refill.append(record[0])
        assert bytes(rebuilt) == packet, (y,'Original encoded identities')
        assert 0 <= foreground_start <= read <= planned['capacity']
        refill += stream[at:]
        assert len(refill) == receive_count(mask) and refill == row['refill']
        for i,value in enumerate(refill):
            address = destination+i
            if foreground_start <= address < read:
                assert value == cache[address], (y,'Never change the displayed FG row')
                echoed += 1
            cache[address] = value
        received += len(refill)
    assert bytes(cache) == planned['final_cache']
    return dict(rows=240,identities=61440,received_bytes=received,displayed_row_echo_writes=echoed,
        original_sparse_sha256=sha256(raw).hexdigest())


def package(field,planned):
    assert planned['admitted'] and len(planned['rows']) == 240, 'Never publish an incomplete plan'
    assert 0x100 <= planned['cache_base'] and planned['cache_base']+len(planned['initial']) <= 0x1100
    header = bytearray(64)
    header[:7] = b'MUXR\1'+field[HEADER+5:HEADER+7]
    struct.pack_into('<HHHH',header,8,240,92,planned['capacity'],planned['cache_base'])
    header[16:48] = field[HEADER+16:HEADER+48]
    struct.pack_into('<HHH',header,48,124,124+len(planned['initial']),len(planned['initial']))
    return bytes(header)+field[PALETTES:PALETTES+60]+planned['initial']+b''.join(
        row['header']+row['stream'] for row in planned['rows'])


def main():
    directory = ROOT/'data/tests/mux-plan'
    directory.mkdir(parents=True,exist_ok=True)
    parent_path = ROOT/'data/tests/direct-frame/report.json'
    parent_hash = h(parent_path)
    parent = json.loads(parent_path.read_text())
    assert parent['passed'] and all(h(ROOT/p) == v for p,v in parent['sources'].items())
    rom = Rom.read(source_rom())
    assert rom.digest == parent['rom_sha256']
    paths = ('tools/audit_mux_plan.py','tools/mux_format.py','tools/direct_frame_format.py',
        'tools/check_sparse_frame.py','tools/check_sparse.py','tools/sparse_format.py','tools/rom.py')
    hashes = {p:h(ROOT/p) for p in paths}
    results = []
    comparisons = 0
    for frame in parent['results']:
        field = (ROOT/frame['native_field']).read_bytes()
        assert h(ROOT/frame['native_field']) == frame['native_field_sha256']
        capacities = {}
        for size in (512,1024,1280,1344,1536,2048):
            candidate = plan(field,size)
            capacities[str(size)] = dict(admitted=candidate['admitted'],
                first_missing_row=candidate.get('first_missing_row'),missing_bytes=candidate.get('missing_bytes'))
        chosen = plan(field,1536)
        assert chosen['admitted']
        proof = verify(field,chosen)
        assert proof['original_sparse_sha256'] == frame['source_sha256']
        output = ROOT/'data/mux/fields'/(frame['name']+'.mux')
        data = package(field,chosen)
        write_if_changed(output,data)
        assert len(data) == 23775
        results.append(dict(name=frame['name'],source=frame['native_field'],source_sha256=h(ROOT/frame['native_field']),
            plan_file=str(output.relative_to(ROOT)),plan_sha256=h(output),plan_bytes=len(data),
            capacities=capacities,initial_foreground_bytes=chosen['initial_foreground_bytes'],
            new_foreground_bytes=chosen['refill_bytes'],**proof))
        comparisons += proof['identities']
    # Find original 8x16 art with nontransparent pixels on both sides of a
    # cell boundary in every row. This creates a valid OAM rendering input,
    # not a claim that the original game reaches this synthetic arrangement.
    tiles = chr_pixels(rom.chr)
    bank,tile,split = next((bank,tile,split) for bank in range(2) for tile in range(0,256,2)
        for split in range(1,8) if all(
            any(tiles[bank*256+tile+y//8][y%8*8:y%8*8+split]) and
            any(tiles[bank*256+tile+y//8][y%8*8+split:y%8*8+8]) for y in range(16)))
    cpu = bytearray(2048)
    cpu[:2] = bytes([0xa0,20])
    for i in range(64):
        cpu[0x200+i*4:0x204+i*4] = bytes([i//8*16,tile|bank,i % 4,8-split+i % 8*16])
    ppu = bytearray(16384)
    ppu[0x3f00:0x3f20] = to_sparse((ROOT/parent['results'][0]['native_field']).read_bytes())[16:48]
    challenge = from_sparse(expected_frame(tiles,cpu,ppu))
    challenge_path = directory/'original-chr-oam-challenge.sdir'
    write_if_changed(challenge_path,challenge)
    challenge_results = {}
    for size in (512,1024,1536,2048,4096,5120):
        candidate = plan(challenge,size)
        challenge_results[str(size)] = dict(admitted=candidate['admitted'],
            first_missing_row=candidate.get('first_missing_row'),missing_bytes=candidate.get('missing_bytes'))
        if candidate['admitted']:
            verify(challenge,candidate)
    assert not challenge_results['1536']['admitted'] and challenge_results['5120']['admitted']
    assert h(parent_path) == parent_hash and hashes == {p:h(ROOT/p) for p in hashes}
    report = dict(passed=True,scope=__doc__,sources=hashes,rom_sha256=rom.digest,
        native_field_report_sha256=parent_hash,fields=len(results),rows=len(results)*240,
        original_identity_comparisons=comparisons,selected_cache_bytes=1536,guard_bytes=35,
        stream_bytes_per_row=84,header_bytes_per_row=8,results=results,
        original_chr_challenge=dict(source=str(challenge_path.relative_to(ROOT)),sha256=h(challenge_path),
            rom_chr_tile_indexes=[bank*256+tile,bank*256+tile+1],
            rom_file_byte_offsets=[32784+(bank*256+tile)*16,32784+(bank*256+tile+1)*16],
            sprite_count=64,sprite_height=16,all_foreground_cell_rows=2048,foreground_payload_bytes=8192,
            source_rendering_input_valid=True,original_game_reachability_proven=False,capacities=challenge_results),
        host_reference_planner_implemented=True,native_planner_implemented=False,
        continuous_native_field_qualified=False,all_source_rendering_inputs_qualified=False,
        production_deadline_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print('PASS: 23 host-reference plans and 1413120 original identities; valid original-CHR OAM challenge still exceeds candidate cache throughput')


if __name__ == '__main__':
    main()
