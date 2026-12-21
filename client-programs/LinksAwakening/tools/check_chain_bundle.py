"""Audit the one-file deployment against linked programs and exported assets."""
import hashlib,json,re,struct,zlib
from pathlib import Path
from uze_bundle import INDEXED_LIMIT,asset_key
ROOT=Path(__file__).resolve().parents[1]


def check():
    folder=ROOT/'default/chain-overworld';path=folder/'LINKAWAK.UZE';blob=path.read_bytes()
    def program(data,source):
        assert data[:8]==b'UZEBOX\x01\0',source
        size=struct.unpack_from('<I',data,8)[0];assert 0<size<=61440
        payload=data[512:512+size]
        assert payload==source.read_bytes(),source
        assert zlib.crc32(payload)==struct.unpack_from('<I',data,334)[0],source
        assert data[512+size:61952]==bytes([255])*(61440-size),source
        return size
    sizes={'overworld':program(blob,folder/'combat.bin')}
    assert struct.unpack_from('<I',blob,405)[0]==len(blob)-61952
    magic,count,reserved=struct.unpack_from('<8sHH',blob,61952)
    assert magic==b'UZFILES2' and reserved==0 and 1<=count<=INDEXED_LIMIT
    source=ROOT/'default/combat'
    assets={p.name:p for p in source.glob('*') if p.suffix in ('.DAT','.GBR') and p.name!='sfx-source.gbr' and not re.fullmatch(r'R[0-9A-F]{2}\.DAT',p.name)}
    assets['MOLDORM.DAT']=ROOT/'default/boss/MOLDORM.DAT'
    children={'TAIL.UZE':('tail_cave',ROOT/'default/chain-tail/combat.bin'),
              'BOSS.UZE':('boss_and_instrument',ROOT/'default/chain-boss/boss.bin'),
              'HIDEOUT.UZE':('bowwow_hideout',ROOT/'default/chain-hideout/combat.bin'),
              'FIELD.UZE':('post_rescue_overworld',ROOT/'default/chain-field/combat.bin'),
              'BOTTLE.UZE':('bottle_grotto',ROOT/'default/chain-bottle/combat.bin')}
    names=[];cursor=65536
    for i in range(count):
        raw,size=struct.unpack_from('<12sI',blob,61964+i*16)
        name=raw.rstrip(b'\0').decode('ascii')
        assert re.fullmatch(r'[A-Z0-9_]{1,8}\.[A-Z0-9_]{1,3}',name) and size>0
        names.append(name)
        aligned=(cursor+65535)//65536*65536
        assert blob[cursor:aligned]==bytes([255])*(aligned-cursor)
        cursor=aligned;data=blob[cursor:cursor+size];assert len(data)==size
        if name in children:
            key,source_program=children[name];assert len(data)==61952
            assert struct.unpack_from('<I',data,405)[0]==0
            sizes[key]=program(data,source_program)
        else:assert data==assets[name].read_bytes(),name
        cursor+=size
    assert len({asset_key(n) for n in names})==count
    assert len(set(names))==count and set(names)==set(assets)|set(children)
    assert blob[61964+count*16:65536]==bytes([255])*(65536-61964-count*16)
    assert cursor==len(blob)
    report=dict(passed=True,artifact=path.name,sha256=hashlib.sha256(blob).hexdigest(),bytes=len(blob),
                packrom_dependency=True,padded_program_bytes=61440,indexed_entries=count,
                program_bytes=sizes,all_program_crc_and_payload_bytes_match=True,deployment_files=[path.name])
    (folder/'bundle-audit.json').write_text(json.dumps(report,indent=2)+'\n')
    return report

if __name__=='__main__':print(json.dumps(check(),indent=2))
