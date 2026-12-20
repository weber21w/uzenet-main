"""Asset/codec/packaging and native C bank-copy regressions, then AVR timing."""
from pathlib import Path
import json,os,random,struct,subprocess,sys,zlib
import adpcm_codec as codec
from make_wolfpak import parse_named_c_byte_initializer
R=Path(__file__).resolve().parents[1];O=R/'build/adpcm'
pak=(R/'default/WOLF3D.PAK').read_bytes()
magic,version,count,directory,data=struct.unpack_from('<IHHII',pak)
assert magic==0x4b503357 and version==4
entries={}
for i in range(count):
    rid,kind,flags,offset,packed,unpacked=struct.unpack_from('<HBBIII',pak,directory+i*16)
    assert rid not in entries and flags==0 and packed==unpacked and offset+packed<=len(pak)
    entries[rid]=pak[offset:offset+packed]
assert sum(0<=i<0x100 for i in entries)==60
assert all(len(entries[0x400+i])==524288 for i in range(60))
for i in range(23):assert entries[0x100+i]==(R/f'build/audio/music{i:02}.ad4').read_bytes()
assert entries[0x340]==(R/'build/audio/sfx.ad2').read_bytes()
common=bytearray()
for filename,array in [('Guard','guardSprite'),('Dog','dogSprite'),('SS','ssSprite'),('Decorations','decorations'),('BlockingDecorations','blockingDecorations'),('Items','itemSprites'),('Projectiles','projectileSprite')]:
    common.extend(parse_named_c_byte_initializer(R/f'DataHeaders/Data_{filename}.h','Data_'+array))
assert entries[0x350]==common
rom=(O/'Wolfenduino.bin').read_bytes();uze=(R/'default/Wolfenduino.uze').read_bytes()
assert uze[:6]==b'UZEBOX' and len(uze)==512+len(rom) and uze[512:]==rom
assert struct.unpack_from('<I',uze,8)[0]==len(rom)<=61440
assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(rom) and uze[409]==64
sym={p[-1]:int(p[0],16) for l in (O/'Wolfenduino.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
for name in ('music','aux'):assert sym['audio_'+name+'_delta']%256==0
for state in range(16):
    for code in range(16):
        ns,delta=codec.adpcm4_fast16_transition(state,code);i=state*16+code
        assert rom[sym['audio_music_delta']+i]==delta&255
        assert rom[sym['audio_music_next']+i]==ns*16
rng=random.Random(1);packed=bytes(rng.randrange(256) for _ in range(8192))
actual=[];acc=128;state=0
for byte in packed:
    for shift in (0,2,4,6):
        i=state*2+((byte>>shift)&3)
        acc=(acc+rom[sym['audio_aux_delta']+i])&255
        state=rom[sym['audio_aux_next']+i];actual.append(acc)
assert bytes(actual)==codec.decode_precedent(packed,2,len(packed)*4)
cc=os.environ.get('HOST_CC','C:/MinGW/bin/gcc.exe' if os.name=='nt' else 'cc')
os.environ['PATH']=str(Path(cc).parent)+os.pathsep+os.environ['PATH']
exe=O/('test_pak_copy.exe' if os.name=='nt' else 'test_pak_copy')
subprocess.run([cc,'-std=gnu99','-O2','-flto','-DHOST_BUILD=1','-ffunction-sections','-fdata-sections','-I'+str(R/'Game'),'-I'+str(R/'DataHeaders'),*[str(R/p) for p in ['Tools/test_pak_copy.c','Game/WolfPak.c','Game/WolfSpi.c','Game/WolfAudio.c','Game/Map.c']],'-Wl,--gc-sections','-o',str(exe)],check=True)
subprocess.run([str(exe)],cwd=R/'default',check=True)
subprocess.run([sys.executable,str(R/'Tools/check_audio_mixer.py')],check=True)
subprocess.run([sys.executable,str(R/'Tools/test_frame_pacing.py')],check=True)
print('PASS: 60 levels, 23 tracks, SFX bank, unchanged sprite pixels, UZE CRC/size, codec tables')
