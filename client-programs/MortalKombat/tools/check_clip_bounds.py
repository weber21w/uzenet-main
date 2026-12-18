"""Exercise the production AVR bounds clipper with signed offscreen positions."""
import hashlib,json,random,socket,struct,subprocess,time,zlib
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from avr_call_fixture import AvrCalls

R=Path(__file__).resolve().parents[1]; O=R/'build/actors'; D=O/'clip-bounds-test'; D.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rom=(O/'MORTALK1.UZE').read_bytes(); fixture=bytearray(rom)
fixture[512+sym['main']:516+sym['main']]=bytes([9,149,254,207])
size=struct.unpack_from('<I',fixture,8)[0]
struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+size])&0xffffffff)
(D/'MORTALK1.UZE').unlink(missing_ok=True); (D/'MORTALK1.UZE').write_bytes(fixture)
copy_fixture(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe')
with socket.socket() as sock: sock.bind(('127.0.0.1',0)); port=sock.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\nAudioMasterVolume=0\n')
startup=startup_info()
api=proc=None; report=dict(passed=False,rom_sha256=hashlib.sha256(rom).hexdigest())
try:
    # Boot production; the private ICALL trampoline requires API-initialized Z.
    proc=subprocess.Popen([str(D/'cuzebox.exe'),str(O/'MORTALK1.UZE')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    for _ in range(125):
        try: api=Api(port,False); break
        except OSError: time.sleep(.2)
    assert api
    # The API connection can arrive after main has executed its trampoline.
    # Reload paused so C startup and the breakpoint always begin from reset.
    api.command('LOAD_ROM WAIT '+str(D/'MORTALK1.UZE'))
    def write(address,data):
        # The emulator caps each write at 256 bytes, including SRAM writes.
        for start in range(0,len(data),128):
            chunk=data[start:start+128]
            result=api.command(f'WRITE_MEM SRAM {(address+start)&4095} '+' '.join(map(str,chunk)))
            assert result['written']==len(chunk),result
    def run(name): api.command('STEP_INTO'); api.command(f'RUN_TO {sym[name]//2}'); api.wait()
    # These helpers use SRAM only; run after C startup without loading art.
    run('main')
    for name in ('walk_ready','mk_audio_loaded','mk_net_active'): write(sym[name],[0])
    calls=AvrCalls(api,sym)
    points=[0,1,2,79,80,159,160,200,255]
    pairs=[(a,b) for a in points for b in points if a<=b]
    address=(sym['bounds']&4095)+2
    offsets=[-512,-256,-161,-160,-159,-80,-1,0,1,79,159,160,161,255,256,512]
    for x in offsets:
        data=bytes(v for pair in pairs for v in pair)
        write(address-2,b'\xa5\x5a'+data+b'\x5a\xa5')
        calls.call('ClipBounds',{24:address&255,25:address>>8,22:x&255,23:(x>>8)&255,20:len(pairs)})
        expected=bytes(v for a,b in pairs for v in ((a,b) if a==b else (max(0,min(160,a+x)),max(0,min(160,b+x)))))
        assert api.memory('SRAM',address-2,len(data)+4)==b'\xa5\x5a'+expected+b'\x5a\xa5',x
    for count in range(117):
        write(address-2,b'\xa5'*236)
        calls.call('ClearBounds',{24:address&255,25:address>>8,22:count})
        expected=b'\xa5'*2+bytes(count*2)+b'\xa5'*(234-count*2)
        assert api.memory('SRAM',address-2,236)==expected,('clear',count)
    source=(sym['bounds']&4095)+928
    for blocks in (1,29,58):
        length=blocks*8
        data=bytes((i*37+19)&255 for i in range(length))
        write(source,data); write(address-2,b'\xa5'*(length+4))
        calls.call('CopyBounds',{24:address&255,25:address>>8,22:source&255,23:source>>8,20:blocks})
        assert api.memory('SRAM',address-2,length+4)==b'\xa5'*2+data+b'\xa5'*2,('copy',blocks)
        assert api.memory('SRAM',source,length)==data,('copy source',blocks)
    patterns=[[],[]]+[[(actor,row)] for actor in range(2) for row in range(116)]
    rng=random.Random(1667)
    patterns += [[(rng.randrange(2),rng.randrange(116)) for _ in range(rng.randrange(1,30))] for _ in range(64)]
    for pattern,occupied in enumerate(patterns):
        data=bytearray([160 if pattern&1 else 0]*464)
        for actor,row in occupied:data[actor*232+row*2:actor*232+row*2+2]=bytes([16,32])
        write(source,data)
        calls.call('ActorRange')
        actual=(api.memory('SRAM',sym['current_top']&4095,1)[0],api.memory('SRAM',sym['current_bottom']&4095,1)[0])
        expected=(min(row for _,row in occupied)+10,max(row for _,row in occupied)+11) if occupied else (128,0)
        assert actual==expected,('actor range',occupied,actual,expected)
    report.update(passed=True,signed_offsets=offsets,rows_checked=len(pairs)*len(offsets),empty_rows_preserved=True,buffer_guards=True,clear_row_counts=117,copy_blocks=[1,29,58],copy_source_preserved=True,actor_range_cases=len(patterns))
finally:
    if api: api.close()
    if proc and proc.poll() is None: proc.terminate(); proc.wait(timeout=10)
    (D/'MORTALK1.UZE').unlink(missing_ok=True)
    (O/'clip-bounds-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
