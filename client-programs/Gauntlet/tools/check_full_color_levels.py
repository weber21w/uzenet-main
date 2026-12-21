"""Independently read FCX1/FCL1 bytes and verify all exported level states.

No emulator or timing claim; checks corruption detection, record offsets,
source coordinates, phase aliases and native mutation/template coverage.
"""
import hashlib,json,struct
from full_color_levels import ROOT,OUT,level_variants
from level_compression import crc16


def main():
    data=(OUT/'FCLEVELS.DAT').read_bytes()
    assert data[:4]==b'FCX1'
    level_count,record_count=struct.unpack_from('<HH',data,4)
    assert (level_count,record_count)==(101,354)
    entries={};last_end=(8+record_count*8+511)&~511;largest_payload=0
    assert data[8+record_count*8:last_end]==bytes(last_end-8-record_count*8)
    for number in range(record_count):
        level,variant,offset,size=struct.unpack_from('<BBIH',data,8+number*8)
        assert (level,variant) not in entries and offset==last_end
        blob=data[offset:offset+size];last_end=offset+size
        assert len(blob)==size and blob[:4]==b'FCL1'
        got_level,got_variant,count,length,checksum=struct.unpack_from('<BBHHH',blob,4)
        assert (got_level,got_variant)==(level,variant)
        payload=blob[12:]
        assert len(payload)==length==16+3840+2048+count*32
        largest_payload=max(largest_payload,length)
        assert crc16(payload)==checksum
        # Check actual corruption, not just recomputation of a saved value.
        corrupt=bytearray(payload);corrupt[-1]^=1
        assert crc16(corrupt)!=checksum
        colors=payload[:16];grid=payload[16:3856];lookup=payload[3856:5904]
        assert len(set(colors))==16 and 0<count<=255
        assert max(grid)<count and all(value==255 or value<count for value in lookup)
        tiles=[bytes(colors[index] for byte in payload[5904+n*32:5936+n*32]
                     for index in (byte>>4,byte&15)) for n in range(count)]
        assert len(set(tiles))==count
        entries[level,variant]=(grid,lookup,tiles)
    assert last_end==len(data)
    checked_keys=0;mutations=0;phase_checks=0
    for level in range(101):
        for variant,pack in level_variants(level):
            grid,lookup,tiles=entries.pop((level,variant))
            for cell,(ref,attr) in enumerate(zip(pack[80704:84544],pack[84544:88384])):
                assert grid[cell]==lookup[(attr&7)*256+ref]
            # Independently enumerate mutable object forms from the native
            # kind/state mirrors, then expand each weakening generator.
            kinds=set(pack[15810:15936])|{0,1,74}
            for slot in range(2,128):
                if pack[15808+slot] in (4,47):
                    state=pack[15936+slot];kinds.add(17 if state&128 else state)
            for kind in kinds.copy():
                if 28<=kind<=45:
                    kinds.update(range(28+(kind-28)//3*3,kind+1))
            for kind in kinds:
                if kind>=76 or 18<=kind<=27:continue
                desc=pack[107424+kind*5:107429+kind*5]
                for ref in desc[:4]:
                    assert lookup[(desc[4]&7)*256+ref]!=255,(level,variant,kind)
                    assert lookup[((desc[4]&7)^4)*256+ref]!=255
                    mutations+=1
            # Verify every wall shape under one common palette. The
            # converter identifies that palette from actual wall references.
            wall_palettes=[pal for pal in range(4) if all(lookup[pal*256+ref]!=255 for ref in pack[107804:108180])]
            assert wall_palettes,(level,variant,'wall connectivity')
            for attr in range(4):
                for ref in range(256):
                    first=lookup[attr*256+ref];second=lookup[(attr+4)*256+ref]
                    assert (first==255)==(second==255)
                    if first==255:continue
                    checked_keys+=1;phase_checks+=1
                    if ref<128:assert first==second
    assert not entries
    # Refactoring the material painter must not silently change the
    # already approved / AVR-tested level-9 art.
    from full_color_recolor import live_scene
    scene=live_scene(texture=True)
    module=ROOT/'build/full-color-256k/renderer-texture'
    linked=json.loads((module/'result.json').read_text());binary=(module/'renderer.bin').read_bytes()
    start=linked['asset_addresses']['fc_terrain']-linked['fixture_flash_origin']
    assert scene['flash']==binary[start:start+4096]
    from full_color_spi_layout import VALUES
    upper_bytes=VALUES['FC_ATLAS_BYTES']+VALUES['FC_MONSTER_COMMAND_BYTES']+largest_payload
    assert upper_bytes<=131072
    result=dict(passed=True,records=record_count,levels=level_count,lookup_pairs=checked_keys,
        mutable_quadrants=mutations,phase_checks=phase_checks,bundle_bytes=len(data),
        approved_level9_pixels_unchanged=True,
        upper_spi_payload_bytes=upper_bytes,upper_spi_payload_headroom=131072-upper_bytes,
        normal_uze_sha256=hashlib.sha256((ROOT/'default/GAUNT128.UZE').read_bytes()).hexdigest(),
        scope='Serialized all-level graphics assets and mutation coverage; not a playable renderer or timing test')
    (OUT/'check.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))


if __name__=='__main__':main()
