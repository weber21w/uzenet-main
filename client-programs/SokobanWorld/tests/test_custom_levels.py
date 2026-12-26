#!/usr/bin/env python3
from pathlib import Path
import re
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SECTOR=512
STOCK_RECORD=113
STOCK_LEVELS=50
EP_REGION=12*SECTOR
EP1=SECTOR
EP2=EP1+EP_REGION
EP1_SOL_INDEX=EP2+EP_REGION
EP1_SOL_DATA=EP1_SOL_INDEX+SECTOR
EP1_SOL_REGION=7*SECTOR
EP2_SOL_INDEX=EP1_SOL_DATA+EP1_SOL_REGION
EP2_SOL_DATA=EP2_SOL_INDEX+SECTOR
EP2_SOL_REGION=10*SECTOR
CUSTOM=EP2_SOL_DATA+EP2_SOL_REGION
MUSIC=CUSTOM+13*SECTOR
COOP=MUSIC+42*SECTOR
SIZE=COOP+3*SECTOR

NUM_RE=re.compile(r"(?<![A-Za-z_])(?:0[xX][0-9A-Fa-f]+|\d+)")

def extract(path, marker):
    text=path.read_text(); a=text.index(marker)+len(marker); b=text.index("};",a)
    body=re.sub(r"//.*?$|/\*.*?\*/","",text[a:b],flags=re.M|re.S)
    return bytes(int(v,0) for v in NUM_RE.findall(body))

def maps(path):
    out=extract(path,"const char Maps[] PROGMEM = {")
    assert len(out)==STOCK_LEVELS*STOCK_RECORD
    return out

def solutions(path):
    out=extract(path,"const char Demos[] PROGMEM = {")
    offs=[0]
    for i,v in enumerate(out):
        if v==17: offs.append(i+1)
    assert len(offs)==51 and offs[-1]==len(out)
    assert max(b-a for a,b in zip(offs,offs[1:])) < 256
    return out, offs

def read_index(data, base):
    return [int.from_bytes(data[base+i*2:base+i*2+2],"little") for i in range(51)]

with tempfile.TemporaryDirectory() as td:
    out=Path(td)/"SOKOWRLD.DAT"
    subprocess.check_call(["python3",str(ROOT/"tools/make_sokodata.py"),str(out)])
    data=bytearray(out.read_bytes())
    assert len(data)==SIZE
    assert data[:8]==b"SOKOEDIT" and data[8]==6 and data[12:16]==b"SW06"
    assert int.from_bytes(data[20:24],"little")==EP1
    assert int.from_bytes(data[24:28],"little")==EP2
    assert int.from_bytes(data[28:32],"little")==CUSTOM
    assert int.from_bytes(data[32:36],"little")==EP1_SOL_INDEX
    assert int.from_bytes(data[36:40],"little")==EP1_SOL_DATA
    assert int.from_bytes(data[40:44],"little")==EP2_SOL_INDEX
    assert int.from_bytes(data[44:48],"little")==EP2_SOL_DATA
    assert data[EP1:EP1+STOCK_LEVELS*STOCK_RECORD]==maps(ROOT/"data/ep1Maps.inc")
    assert data[EP2:EP2+STOCK_LEVELS*STOCK_RECORD]==maps(ROOT/"data/ep2Maps.inc")
    for src, ibase, dbase in (("ep1Demos.inc",EP1_SOL_INDEX,EP1_SOL_DATA),("ep2Demos.inc",EP2_SOL_INDEX,EP2_SOL_DATA)):
        raw, offs=solutions(ROOT/"data"/src)
        assert read_index(data,ibase)==offs
        assert data[dbase:dbase+len(raw)]==raw
        for lev in range(50):
            got=data[dbase+offs[lev]:dbase+offs[lev+1]]
            assert got==raw[offs[lev]:offs[lev+1]] and got[-1]==17
    # v5 PCE5 audio/VM blob check
    assert int.from_bytes(data[52:56],"little")==MUSIC and data[56]==17
    assert data[MUSIC:MUSIC+4]==b"PCE5"
    hdr=struct.unpack_from("<16H",data,MUSIC+4)
    songs_off,songs_len,blob_off,blob_len,waves_off,waves_len,vm_code_off,vm_code_len=hdr[:8]
    blob_ref=(ROOT/"pce_audio/pce_music_blob.bin").read_bytes()
    vm_code_ref=(ROOT/"pce_audio/pce_coproc_vm.code.bin").read_bytes()
    assert blob_len==len(blob_ref) and data[MUSIC+blob_off:MUSIC+blob_off+blob_len]==blob_ref
    assert songs_len==8360 and data[MUSIC+songs_off:MUSIC+songs_off+songs_len]==blob_ref[1319:]
    assert waves_len==288 and data[MUSIC+waves_off:MUSIC+waves_off+waves_len]==blob_ref[1031:1319]
    assert vm_code_len==len(vm_code_ref) and data[MUSIC+vm_code_off:MUSIC+vm_code_off+vm_code_len]==vm_code_ref
    # v6 12 Co-op levels check
    assert int.from_bytes(data[58:62],"little")==COOP and data[62]==12

    # Four custom records share a sector; changing one must not alter neighbors.
    slot=5; sector=CUSTOM+(slot//4)*SECTOR; rec=sector+(slot%4)*128
    before=bytes(data[sector:sector+SECTOR])
    data[rec:rec+128]=bytes([0xA5,2,3,4])+bytes(124)
    after=bytes(data[sector:sector+SECTOR])
    for i in range(4):
        if i==(slot%4): continue
        a=i*128; assert before[a:a+128]==after[a:a+128]

    # Migration from v2, v4 & v5 preserves custom bytes cleanly.
    for old_ver, old_sz, old_custom in ((2, 19456, 12800), (4, 34816, CUSTOM), (5, 50688, CUSTOM)):
        old=bytearray(old_sz); old[:8]=b"SOKOEDIT"; old[8]=old_ver; old[9]=52; old[10:12]=(128).to_bytes(2,"little")
        old[28:32]=old_custom.to_bytes(4,"little")
        pattern=bytes((i*37+11+old_ver)&255 for i in range(52*128))
        old[old_custom:old_custom+len(pattern)]=pattern
        out.write_bytes(old)
        subprocess.check_call(["python3",str(ROOT/"tools/make_sokodata.py"),"--ensure",str(out)])
        migrated=out.read_bytes()
        assert migrated[8]==6 and len(migrated)==SIZE
        assert migrated[CUSTOM:CUSTOM+len(pattern)]==pattern

src=(ROOT/'SOKOWRLD.c').read_text(encoding='latin1')
assert 'data/music-compressed.inc' not in src and 'PceAudioPlayTrack(' in src
assert 'MUSIC_REGION_OFFSET      (CUSTOM_REGION_OFFSET+(13UL*512UL))' in src
assert '-DSOUND_MIXER=3' in (ROOT/'default/Makefile').read_text()
assert 'data/ep1Demos.inc' not in src and 'data/ep2Demos.inc' not in src
assert 'SokoDataLoadSolution' in src and 'SOLUTION_BUFFER_OFF' in src
assert 'episode ? STOCK_EP2_OFFSET : STOCK_EP1_OFFSET' in src
assert 'episode ? SOL_EP2_INDEX_OFFSET : SOL_EP1_INDEX_OFFSET' in src
assert 'EPISODE_SAVE_OFFSET (episode ? 15u : 0u)' in src
assert 'print(9,12,PSTR("EPISODE3"));' in src and 'print(9,13,PSTR("EPISODE3"));' in src
assert 'SetTile(17,12,FONTSTART+5);' in src and 'SetTile(17,13,FONTSTART+6);' in src
print("stock/solution/custom/PCE5 SD data + episode selection: PASS")
