"""Compare production AVR damage intervals with signed buffer-history unions.

Only the private fixture's C overlay adapter is replaced with an argument
recorder. RowDamage and its internal helper execute unmodified.
"""
import hashlib,itertools,json,random,socket,struct,subprocess,time,zlib
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from avr_call_fixture import AvrCalls

R=Path(__file__).resolve().parents[1]; O=R/'build/actors'; D=O/'row-damage-test'; D.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rom=(O/'MORTALK1.UZE').read_bytes(); fixture=bytearray(rom)
# SRAM-only routines need C startup, but no video or asset loading. Stop at
# main before its prologue, using a private ICALL/loop trampoline there.
fixture[512+sym['main']:516+sym['main']]=bytes([9,149,254,207])
record=sym['row']&65535
recorder=b''.join(struct.pack('<HH',0x9200|(reg<<4),record+i) for i,reg in enumerate((24,22,20,18,17,1)))+struct.pack('<H',0x9508)
# The C adapter shares its surrounding assembly region with private helpers.
# Redirect only its entry JMP, keeping all neighboring code intact.
size=struct.unpack_from('<I',fixture,8)[0];recorder_pc=(size+1)&~1
assert recorder_pc+len(recorder)<=61440
fixture[512+recorder_pc:512+recorder_pc+len(recorder)]=recorder
fixture[512+sym['RowOverlay']:516+sym['RowOverlay']]=struct.pack('<HH',0x940c,recorder_pc//2)
size=recorder_pc+len(recorder);struct.pack_into('<I',fixture,8,size)
struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+size])&0xffffffff)
(D/'MORTALK1.UZE').unlink(missing_ok=True); (D/'MORTALK1.UZE').write_bytes(fixture)
copy_fixture(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe')
with socket.socket() as sock: sock.bind(('127.0.0.1',0)); port=sock.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\nAudioMasterVolume=0\n')
startup=startup_info()
api=proc=None; report=dict(passed=False,rom_sha256=hashlib.sha256(rom).hexdigest())
try:
    proc=subprocess.Popen([str(D/'cuzebox.exe'),str(O/'MORTALK1.UZE')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    for _ in range(125):
        try: api=Api(port,False); break
        except OSError: time.sleep(.2)
    assert api
    # The API connection can arrive after main has executed its trampoline.
    # Reload paused so C startup and the breakpoint always begin from reset.
    api.command('LOAD_ROM WAIT '+str(D/'MORTALK1.UZE'))
    def write(address,data):
        result=api.command(f'WRITE_MEM SRAM {address&4095} '+' '.join(map(str,data)))
        assert result['written']==len(data),result
    def run(name): api.command('STEP_INTO'); api.command(f'RUN_TO {sym[name]//2}'); api.wait()
    run('main')
    for name in ('walk_ready','mk_audio_loaded','mk_net_active'): write(sym[name],[0])
    calls=AvrCalls(api,sym)
    edges=[(0,0),(160,160),(0,2),(158,160),(0,160),(16,32),(96,128)]
    cases=[]
    for delta in (-128,-96,-48,-2,0,2,48,96,127):
        for i,old in enumerate(edges):
            cases.append((10+(i*17)%116,61+i%2,1,(1,1),(edges[(i+2)%7],edges[(i+3)%7]),(old,edges[(i+1)%7]),delta))
    for bank,valid,dirty,delta in itertools.product((61,62),(0,1),((0,0),(0,1),(1,0),(1,1)),(-96,48,96)):
        cases.append((83,bank,valid,dirty,((16,32),(96,128)),((0,160),(158,160)),delta))
    for line in (0,9,126,127,255):cases.append((line,61,1,(1,1),((0,160),(16,32)),((158,160),(0,160)),96))
    rng=random.Random(2816)
    def pair():
        left=rng.randrange(81); return left*2,rng.randrange(left,81)*2
    for _ in range(128):
        cases.append((rng.choice((9,10,83,125,126)),rng.choice((61,62)),rng.randrange(2),(rng.randrange(2),rng.randrange(2)),(pair(),pair()),(pair(),pair()),rng.randrange(-128,128)))
    # Empty current bounds expose overflow in either shifted endpoint; a
    # visible current span can otherwise hide the erroneous interval union.
    cases += [(83,bank,1,(1,1),((0,0),(160,160)),((158,160),(0,160)),delta)
              for bank in (61,62) for delta in (96,127)]
    for case in cases:
        line,bank,valid,dirty,current,old,delta=case
        for name,data in [('line',[line]),('back',[bank]),('valid',[valid,valid]),('dirty_actor',dirty),('scroll_delta',[delta&255])]:write(sym[name],data)
        row=max(0,min(115,line-10))
        for actor in range(2):
            write(sym['bounds']+928+actor*232+row*2,current[actor])
            write(sym['bounds']+(bank-61)*464+actor*232+row*2,old[actor])
        calls.call('RowDamage',{17:109})
        expected=[]
        for actor in range(2):
            lo,hi=160,0
            if 10<=line<126 and dirty[actor]:
                if current[actor][0]!=current[actor][1]:lo,hi=current[actor]
                if valid and old[actor][0]!=old[actor][1]:
                    lo=min(lo,max(0,old[actor][0]+delta))
                    hi=max(hi,min(160,old[actor][1]+delta))
            expected += [lo,hi]
        actual=api.memory('SRAM',record&4095,6)
        assert actual==bytes(expected+[109,0]),(case,list(actual),expected)
    report.update(passed=True,cases=len(cases),both_buffers=True,dirty_and_valid_flags=True,outside_actor_rows=True,signed_scroll_extremes=True,positive_256_clamps=True,callee_saved_delta=True,zero_register_restored=True)
finally:
    if api: api.close()
    if proc and proc.poll() is None: proc.terminate(); proc.wait(timeout=10)
    (D/'MORTALK1.UZE').unlink(missing_ok=True)
    (O/'row-damage-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
