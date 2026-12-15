"""Generic blitter instructions/relocations must remain identical with the flag off."""
from pathlib import Path
import hashlib,json,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
reference=root/'tests/build/asm61-reference60/m18_blit.s'
candidate=root/'videoModeRcProAm/m18_blit.s'
def run(a):return subprocess.check_output([str(v) for v in a],text=True)
with tempfile.TemporaryDirectory(prefix='jnb-source61-fallback-') as tmp:
    images=[]
    for name,path in [('before',reference),('after',candidate)]:
        obj=Path(tmp)/(name+'.o')
        run(['avr-gcc','-mmcu=atmega644','-DM18_ALIGNED_MATERIAL_PALETTES=1','-DM18_BYTE_STEP_RAM_ROWS=1','-DM18_BYTE_STEP_SOURCE_ROWS=0','-x','assembler-with-cpp','-c',path,'-o',obj])
        dump=run(['avr-objdump','-dr',obj])
        images.append(dump[dump.index('Disassembly of section'):])
    assert images[0]==images[1],'Generic instructions or relocations changed'
report={'passed':True,'optimization_disabled_instructions_and_relocations_byte_identical':True,
        'reference_sha256':hashlib.sha256(reference.read_bytes()).hexdigest(),
        'production_sha256':hashlib.sha256(candidate.read_bytes()).hexdigest()}
(root/'tests/build/source61-fallback.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS generic source-pointer fallback: original instructions and relocations unchanged')
