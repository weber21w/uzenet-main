"""Exhaustive signed-coordinate camera comparison on the real AVR core."""
from pathlib import Path
import json,os,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
out=root/'tests/build/camera';out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True)
(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
flags=['-mmcu=atmega644','-Os','-fsigned-char','-mcall-prologues','-ffunction-sections','-fdata-sections']
elf=out/'camera.elf';blob=out/'camera.bin'
run(['avr-gcc',*flags,'-Wl,--gc-sections',root/'tests/avr_camera_test.c',root/'tests/avr_core_abi.S',root/'gameplay/jnb_camera.S','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
symbols={a[2]:int(a[0],16) for line in run(['avr-nm',elf]).splitlines() if len(a:=line.split())==3}
sources=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c']
runner=out/'runner'
run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(src),root/'tests/avr_core_runner.c',*[src/n for n in sources],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-camera-sd-') as sd:
    report=json.loads(run([runner,blob,*[hex(symbols[n]) for n in ('core_result','core_cases','core_clocks')]],cwd=sd))
assert report['result']==165 and report['cases']==65793,report
assert report['clocks'][0]<report['clocks'][1],report
assert report['clocks'][2]<report['clocks'][3],report
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
