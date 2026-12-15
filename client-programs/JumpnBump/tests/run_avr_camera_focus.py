"""Focus policy differential checks in both player layouts and all transports."""
from pathlib import Path
import json,os,shutil,subprocess,tempfile
root=Path(__file__).resolve().parents[1];out=root/'tests/build/camera-focus';out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);stub=out/'stub';(stub/'SDL2').mkdir(parents=True,exist_ok=True)
(stub/'SDL2/SDL.h').write_text('/* CPU only */\n');shutil.copyfile(root/'tests/stubs/uzebox.h',stub/'uzebox.h')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
sources=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c']
runner=out/'runner'
run(['cc','-O2','-w','-I'+str(stub),'-I'+str(src),root/'tests/avr_core_runner.c',*[src/n for n in sources],'-o',runner])
reports=[]
for audio in (0,1):
    for name,net,cable,role in [('local',0,0,0),('uzenet',1,0,0),('cable-p1',0,1,0),('cable-p2',0,1,1)]:
        elf=out/f'{name}-{audio}.elf';blob=elf.with_suffix('.bin')
        flags=['-mmcu=atmega644','-Os','-fsigned-char','-mcall-prologues','-ffunction-sections','-fdata-sections','-DJNB_REAL_BUTTONS=1',
               f'-DJNB_AUDIO={audio}',f'-DJNB_UZENET={net}',f'-DJNB_LINK_CABLE={cable}',f'-DJNB_LINK_ROLE={role}','-I'+str(stub),'-I'+str(root)]
        run(['avr-gcc',*flags,'-Wl,--gc-sections',root/'tests/avr_camera_focus_test.c',root/'tests/avr_core_abi.S',root/'gameplay/jnb_camera.S','-o',elf])
        run(['avr-objcopy','-O','binary',elf,blob])
        syms={a[2]:int(a[0],16) for line in run(['avr-nm',elf]).splitlines() if len(a:=line.split())==3}
        with tempfile.TemporaryDirectory(prefix='jnb-focus-sd-') as sd:
            report=json.loads(run([runner,blob,*[hex(syms[n]) for n in ('core_result','core_cases','core_clocks')]],cwd=sd))
        assert report['result']==165 and report['cases']==(132097 if net else 1281),report
        assert report['clocks'][0]<=report['clocks'][1],report
        report.update(audio_layout=audio,mode=name);reports.append(report);print(json.dumps(report),flush=True)
(out/'results.json').write_text(json.dumps(reports,indent=2)+'\n')
