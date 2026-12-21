"""Compare assembly hero palette tables with the original codec lookup."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/hero-color'
out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
# Compile the actual private codec section without unrelated raster dependencies.
source=(root/'video-init.S').read_text()
start=source.index('.section .text.PairEncodeR22,')
end=source.index('.section ',start+1)
(out/'codec.S').write_text(source[start:end])
elf=base+'/build/hero-color/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/hero_tables_test.c',base+'/foreground.S',base+'/build/hero-color/codec.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
 '-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u\\n", (unsigned char)passed, (unsigned short)failure'],
 text=True,capture_output=True,timeout=60)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,palette_tables=65536,output_bytes=65536*64,
 all_four_color_combinations=True,input_preserved=True,output_guards=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
