"""Check real C synthesis and all compiled AVR audio sync paths."""
import os
import re
import subprocess
import shutil
import struct
import zlib
import binascii
from functools import lru_cache
from build import ROOT, BUILD, tool, MUSIC_FILE_OFFSET

def timing(elf=None):
    dump = subprocess.check_output([tool("avr-objdump"), "-dz", str(elf or BUILD / "GoldenAxeWarrior.elf")], text=True)
    labels = {n:int(a,16) for a,n in re.findall(r"^([0-9a-f]+) <([^>]+)>:",dump,re.M)}
    instructions = {}
    for line in dump.splitlines():
        match=re.match(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)\s*([a-z]+)\s*(.*)$",line)
        if match:
            a,raw,op,arg=match.groups()
            instructions[int(a,16)]=(len(raw.split()),op,arg)
    @lru_cache(None)
    def walk(pc,mode,cycles=0,edges=(),outputs=(),known=True,t=None):
        # mode is ZL on entry; T holds its bit 1 from the first BST until noise.
        size,op,arg=instructions[pc]; nxt=pc+size
        if op=="ret": return frozenset({(cycles+4,edges,outputs)})
        if op=="sbi" and arg.startswith("0x05, 0"): edges+=(cycles,)
        if op=="sts" and arg.lower().startswith("0x00b3,"): outputs+=(cycles,)
        if op=="rjmp":
            target=int(re.search(r";\s*0x([0-9a-f]+)",arg)[1],16)
            return walk(target,mode,cycles+2,edges,outputs,known,t)
        if op in ("brts","brtc"):
            assert t is not None
            if t==(op=="brts"): return walk(nxt+int(arg[1:].split()[0].lstrip('+')),mode,cycles+2,edges,outputs,known,t)
            return walk(nxt,mode,cycles+1,edges,outputs,known,t)
        if op.startswith("br"):
            target=int(re.search(r";\s*0x([0-9a-f]+)",arg)[1],16)
            return walk(target,mode,cycles+2,edges,outputs,known,t)|walk(nxt,mode,cycles+1,edges,outputs,known,t)
        if op in ("sbrc","sbrs"):
            skip=instructions[nxt][0]
            reg,bit=[x.strip() for x in arg.split(";")[0].split(",")]
            if known and reg=="r30":
                taken=bool(mode>>int(bit)&1)==(op=="sbrs")
                return walk(nxt+(skip if taken else 0),mode,cycles+1+(skip//2 if taken else 0),edges,outputs,known,t)
            return walk(nxt,mode,cycles+1,edges,outputs,known,t)|walk(nxt+skip,mode,cycles+1+skip//2,edges,outputs,known,t)
        if op=="bst" and known and arg.startswith("r30"): t=bool(mode>>int(arg.split(",")[1].split()[0])&1)
        elif op=="ldi" and arg.startswith("r30,"):
            value=int(arg.split(",")[1].split()[0],0)
            if known and value==0: mode=0
            else: known=False
        costs={"lds":2,"sts":2,"ld":2,"st":2,"push":2,"pop":2,"sbi":2,"cbi":2,"subi":1,"sbci":1,"sub":1,"dec":1,"andi":1,"cpi":1,"tst":1,"clr":1}
        if op not in {*costs,"ldi","cp","mov","inc","nop","add","adc","neg","lsr","ror","and","eor","bst","bld"}:
            raise AssertionError(f"Unmodelled instruction: {op}")
        return walk(nxt,mode,cycles+costs.get(op,1),edges,outputs,known,t)
    actual={mode:walk(labels["update_sound"],mode) for mode in (1,2,4)}
    assert actual=={1:{(272,(60,),(2,))},2:{(217,(127,),(2,))},4:{(216,(),(2,))}},actual
    print("PASS compiled mixer: HSYNC 217 cycles / edge 127; EQ 272 / edge 60; serration 216 / no edge; output cycle 2 on every path")

def main():
    from check_encounters_source import check as check_encounters
    check_encounters()
    BUILD.mkdir(parents=True,exist_ok=True)
    store=[str(ROOT/'storage/assets.c'),str(ROOT/'storage/music.c')]
    hitbox_exe=BUILD/("test_hitboxes.exe" if os.name=="nt" else "test_hitboxes")
    subprocess.run([os.environ.get("CC","gcc"),"-std=c99","-O2","-Wall","-Wextra","-Werror",
                    f"-I{ROOT}",str(ROOT/'tests/test_hitboxes.c'),str(ROOT/'game/render.c'),
                    str(ROOT/'game/save.c'),str(ROOT/'game/coop.c'),*store,'-o',str(hitbox_exe)],check=True)
    subprocess.run([str(hitbox_exe)],cwd=ROOT,check=True)
    game_exe=BUILD/("test_game.exe" if os.name=="nt" else "test_game")
    subprocess.run([os.environ.get("CC","gcc"),"-std=c99","-O2","-Wall","-Wextra","-Werror",
                    f"-I{ROOT}",str(ROOT/"tests/test_game.c"),str(ROOT/"game/core.c"),
                    str(ROOT/"game/render.c"),str(ROOT/"game/save.c"),str(ROOT/"game/coop.c"),*store,"-o",str(game_exe)],check=True)
    subprocess.run([str(game_exe)],cwd=ROOT,check=True)
    assets_exe=BUILD/("test_assets.exe" if os.name=="nt" else "test_assets")
    subprocess.run([os.environ.get("CC","gcc"),"-std=c99","-O2","-Wall","-Wextra","-Werror",
                    f"-I{ROOT}",str(ROOT/"tests/test_assets.c"),*store,"-o",str(assets_exe)],check=True)
    subprocess.run([str(assets_exe),str(BUILD/"game_asset_reference.bin")],check=True)
    text_exe=BUILD/("test_text.exe" if os.name=="nt" else "test_text")
    subprocess.run([os.environ.get("CC","gcc"),"-std=c99","-O2","-Wall","-Wextra","-Werror",
                    f"-I{ROOT}",str(ROOT/"tests/test_text.c"),*store,"-o",str(text_exe)],check=True)
    subprocess.run([str(text_exe),str(BUILD/"ui_text_reference.bin")],check=True)
    coop_exe=BUILD/("test_coop.exe" if os.name=="nt" else "test_coop")
    subprocess.run([os.environ.get("CC","gcc"),"-std=c99","-O2","-Wall","-Wextra","-Werror",
                    f"-I{ROOT}",str(ROOT/"tests/test_coop.c"),str(ROOT/"game/core.c"),
                    str(ROOT/"game/render.c"),str(ROOT/"game/save.c"),str(ROOT/"game/coop.c"),*store,"-o",str(coop_exe)],check=True)
    subprocess.run([str(coop_exe)],check=True)
    effects_exe=BUILD/("test_effects.exe" if os.name=="nt" else "test_effects")
    subprocess.run([os.environ.get("CC","gcc"),"-std=c99","-O2","-Wall","-Wextra","-Werror",
                    f"-I{ROOT}",str(ROOT/'tests/test_effects.c'),str(ROOT/'audio/sms_psg.c'),
                    str(ROOT/'audio/output.c'),str(ROOT/'storage/music.c'),'-o',str(effects_exe)],check=True)
    subprocess.run([str(effects_exe)],cwd=ROOT,check=True)
    audio_exe=BUILD/("test_game_audio.exe" if os.name=="nt" else "test_game_audio")
    subprocess.run([os.environ.get("CC","gcc"),"-std=c99","-O2","-Wall","-Wextra","-Werror",
                    f"-I{ROOT}",str(ROOT/"tests/test_game_audio.c"),str(ROOT/"audio/game_audio.c"),
                    str(ROOT/"audio/sms_psg.c"),str(ROOT/"audio/output.c"),str(ROOT/"storage/music.c"),"-o",str(audio_exe)],check=True)
    bundle=(ROOT/'default/GAW.UZE').read_bytes()
    size=struct.unpack_from('<I',bundle,8)[0]
    import json
    release=json.loads((ROOT/'official-rom.json').read_text())
    identity=b'UZROMID1'+release['room_rom_id'].encode('ascii')+struct.pack('<I',release['build'])
    assert bundle[512+size-len(identity):512+size]==identity
    assert struct.unpack_from('<I',bundle,0x195)[0]==len(bundle)-MUSIC_FILE_OFFSET
    assert size<=61440 and struct.unpack_from('<I',bundle,334)[0]==zlib.crc32(bundle[512:512+size])
    assert bundle[512+size:MUSIC_FILE_OFFSET]==b'\xff'*(MUSIC_FILE_OFFSET-512-size)
    music=(BUILD/'GAWMUS.DAT').read_bytes()
    assert bundle[MUSIC_FILE_OFFSET:MUSIC_FILE_OFFSET+len(music)]==music
    bank=(BUILD/'GAWAST.DAT').read_bytes()
    at=int(re.search(r'ASSET_FILE_SECTOR (\d+)',(BUILD/'bundle_layout.h').read_text())[1])*512
    assert bundle[at:]==bank and bank[:8]==b'GAWAST3\0'
    assert binascii.crc_hqx(bank[:510],0xffff)==struct.unpack_from('<H',bank,510)[0]
    rooms,patterns=struct.unpack_from('<HH',bank,8)
    metadata_bytes=int(re.search(r'ASSET_METADATA_BYTES (\d+)',(BUILD/'asset_meta.h').read_text())[1])
    for i in range(rooms+3):
        off,n,crc=struct.unpack_from('<HHH',bank,16+i*6)
        assert n==(patterns*32 if not i else struct.unpack_from('<H',bank,14)[0] if i==rooms+1 else metadata_bytes if i==rooms+2 else 768)
        assert binascii.crc_hqx(bank[off*512:off*512+n],0xffff)==crc
    for macro in ('STORY_PROGRAM_SECTOR','GAME_PROGRAM_SECTOR'):
        at=int(re.search(macro+r' (\d+)',(BUILD/'bundle_layout.h').read_text())[1])*512
        child=bundle[at:at+61952];n=struct.unpack_from('<I',child,8)[0]
        assert child[:8]==b'UZEBOX\1\0' and n<=61440 and struct.unpack_from('<I',child,334)[0]==zlib.crc32(child[512:512+n])
    music_fixture=BUILD/'test-music-source.uze'
    shutil.copy2(ROOT/'default/GAW.UZE',music_fixture)
    subprocess.run([str(audio_exe)],check=True,env={**os.environ,'GAW_MUSIC_FILE':str(music_fixture)})
    exe=BUILD/("test_psg.exe" if os.name=="nt" else "test_psg")
    subprocess.run([os.environ.get("CC","gcc"),"-std=c99","-O2","-Wall","-Wextra","-Werror",
                    f"-I{ROOT}",str(ROOT/"tests/test_psg.c"),str(ROOT/"audio/sms_psg.c"),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
    traces=sorted((ROOT/'assets/audio').glob('command_*.psg'))
    traces.append(BUILD/'frontend/intro-reference.psg')
    if not traces:
        raise SystemExit('Run tools/trace_audio.py before checking real driver streams')
    driver_exe=BUILD/("test_driver_streams.exe" if os.name=="nt" else "test_driver_streams")
    subprocess.run([os.environ.get("CC","gcc"),"-std=c99","-O2","-Wall","-Wextra","-Werror",
                    f"-I{ROOT}",str(ROOT/"tests/test_driver_streams.c"),str(ROOT/"audio/sms_psg.c"),
                    str(ROOT/"audio/output.c"),"-o",str(driver_exe)],check=True)
    subprocess.run([str(driver_exe),*map(str,traces)],check=True)
    timing()
    for name in ('title','story'):timing(BUILD/name/(name+'.elf'))

if __name__=="__main__": main()
