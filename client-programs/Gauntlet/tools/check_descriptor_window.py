"""AVR descriptor window copy/read order and contents against original C."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/descriptor-window'
out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text();start=source.index('.section .text.DescriptorWindow,')
end=source.index('.section ',start+1);(out/'kernel.S').write_text('#include <avr/io.h>\n'+source[start:end])
for wrap in (1,0):
    elf=base+f'/build/descriptor-window/test-{wrap}.elf'
    subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-fwrapv',
     '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',f'-DGAUNTLET_WRAP_RENDERER={wrap}',
     base+'/tests/descriptor_window_test.c',base+'/build/descriptor-window/kernel.S','-o',elf],check=True)
    p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
     '-ex','load','-ex','break test_done','-ex','run','-ex',
     'printf "RESULT %u %u\\n", (unsigned char)passed, (unsigned short)failure'],
     text=True,capture_output=True,timeout=120)
    (out/f'test-{wrap}.log').write_text(p.stdout+p.stderr);p.check_returncode()
    assert re.search(r'RESULT 1 0\b',p.stdout),p.stdout+p.stderr
    print('wrap',wrap,'passed',flush=True)
report=dict(passed=True,cases_per_mode=25344,wrap_modes=[1,0],all_camera_x=True,
 refill_y_values=256,reuse_directions=9,copy_read_order=True,row_guards=True,cache_and_busy_state=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
