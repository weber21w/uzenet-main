"""Linked RowCamera instruction cost; optional flat-scroll ROM for A/B profiling."""
import hashlib,json,os,re,struct,zlib,sys
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_FIFO='1')
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'SpiRamTiles/tools'))
import audio_avr_model as model
from walk_config import row_camera
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
model.artifact=lambda profile,suffix:O/('SFA2-walk'+suffix)
sym={a[-1]:int(a[0],16)&65535 for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
cpu=model.AVR('scroll');rom=(O/'SFA2-walk.bin').read_bytes();cpu.flash[:len(rom)]=rom
cycles=[]
for camera in range(0,241,2):
 for y in range(16,128):
  cpu.r=[0]*32;cpu.r[24]=camera;cpu.r[22]=y;cpu.cycles=0;cpu.c=cpu.z=0;cpu.mem[sym['super_bg']]=0
  cpu.run(sym['RowCamera'],-1)
  assert cpu.r[24]==row_camera(camera,y),(camera,y,cpu.r[24])
  cycles.append(cpu.cycles+4) # Model exits before counting the top-level RET.
cutoff=int(re.search(r'WALK_FLOOR_START (\d+)',(O/'stage_scroll.h').read_text())[1]);calls=2+3*(127-cutoff)
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),verified_arguments=len(cycles),function_cycles=[min(cycles),max(cycles)],floor_rows=127-cutoff,max_calls_per_steady_scene=calls,max_function_and_call_cycles=calls*(max(cycles)+4),max_function_and_call_ms=calls*(max(cycles)+4)/28636.36,note='Arithmetic and CALL/RET only; excludes caller setup/branching and any changed dirty-span overlap. Scanout and per-row SPI byte count are unchanged.')
(O/'scroll-cost-checks.json').write_text(json.dumps(report,indent=2));print(report)
# A/B variant only: RET returns the camera argument in r24, keeping symbols and all other code identical.
uze=bytearray((O/'SFA2.uze').read_bytes());uze[512+sym['RowCamera']:514+sym['RowCamera']]=b'\x08\x95'
struct.pack_into('<I',uze,334,zlib.crc32(uze[512:512+len(rom)])&0xffffffff)
(O/'flat-scroll-test.uze').write_bytes(uze)
