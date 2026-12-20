"""Inject every SFX slot on both lanes at a real gameplay trigger breakpoint.

Run against an API-enabled emulator already in gameplay: script.py <port>.
No ROM bytes are modified. Debugger register injection selects the slot/lane
just after the normal sound-ID lookup, exercising the actual producer/mixer.
"""
from pathlib import Path
import hashlib,json,re,sys
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/adpcm'
sym={p[-1].split('.lto_priv')[0]:int(p[0],16) for l in (O/'Wolfenduino.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
layout=json.loads((O/'emulator_layout.json').read_text())
asm=(O/'Wolfenduino.lss').read_text();body=asm.split('<Platform_playSoundVolumeRouted.lto_priv.',1)[-1]
# Match the function definition, excluding its call sites.
body=re.search(r'^([0-9a-f]+) <Platform_playSoundVolumeRouted[^>]*>:\n(.*?)(?=^\n[0-9a-f]+ <)',asm,re.M|re.S)[2]
entry=re.search(r'^\s*([0-9a-f]+):.*\blpm\s+r30, Z\s*$',body,re.M)
assert entry,'Inspect the compiler output before adapting this injection site'
inject=int(entry[1],16)+2
commit=re.search(r'^\s*([0-9a-f]+):.*\bst\s+Y, r24\s*$',body,re.M)
assert commit
after=int(commit[1],16)+2
a=Api(int(sys.argv[1]));a.command('PAUSE')
def rd(n,count=1):return int.from_bytes(a.memory('SRAM',sym[n],count),'little')
def write(addr,values):a.command(f'WRITE_MEM SRAM {addr&4095} '+' '.join(map(str,values)))
def healthy():
    # Edit player state between updates, never inside an in-flight shot.
    a.command(f'RUN_TO {sym["WolfProfile_frame_begin"]//2}');a.wait()
    assert (a.command('READ_REGS')['pc']&0x7fff)==sym['WolfProfile_frame_begin']//2
    for player in (layout['player'],layout['remote_player']):
        write(sym['engine']+player+layout['hp'],[100])
        write(sym['engine']+player+layout['weapon'],[2,99,0,0,0])
    a.command('SET_INPUT 0 1 100000');a.command('SET_INPUT 1 1 100000')
assert a.memory('SRAM',sym['engine']+layout['state'],1)==b'\x04','Enter gameplay first'
cases=0;overlap=False
try:
    for slot in range(51):
        for lane in (0,1):
            healthy()
            a.command(f'RUN_TO {inject//2}');a.wait()
            # CUzeBox's CPU PC can retain upper bits; its debugger uses the
            # ATmega644's 15-bit word address (api_parse_word_addr_or_pc).
            assert (a.command('READ_REGS')['pc']&0x7fff)==inject//2
            a.command(f'WRITE_REG R30 {slot}')
            a.command(f'WRITE_REG R20 {lane}')
            a.command('WRITE_REG R22 192')
            a.command(f'RUN_TO {after//2}');a.wait()
            states=a.memory('SRAM',sym['spiram_adpcm_sfx_active'],2)
            assert states[lane] in (1,2),(slot,lane,states)
            overlap |= all(states)
            a.frames(2)
            assert rd('WolfAudio_error')==rd('WolfSpi_faultCode')==rd('audio_music_underruns')==rd('audio_sfx_underruns',2)==0
            assert rd('spiram_adpcm_music_active')==1
            cases+=1
        if slot%10==0:print(f'SFX slots {slot+1}/51: both lanes passed',flush=True)
    assert overlap
    result=dict(passed=True,cases=cases,slots=51,overlapping_lanes=True,music_underruns=0,sfx_underruns=0,
                rom_sha256=hashlib.sha256((O/'Wolfenduino.bin').read_bytes()).hexdigest(),pak_sha256=hashlib.sha256((R/'default/WOLF3D.PAK').read_bytes()).hexdigest(),method='debugger slot/lane injection at normal gameplay sound trigger')
    (O/'sfx-emulator-checks.json').write_text(json.dumps(result,indent=2)+'\n');print(result,flush=True)
finally:
    a.command('CLEAR_INPUT 0');a.command('CLEAR_INPUT 1');a.close()
