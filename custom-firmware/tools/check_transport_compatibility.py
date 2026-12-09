"""Compare default clients with the captured, already-updated cancellation baseline."""
from pathlib import Path
import hashlib,json,subprocess,tarfile
root=Path(__file__).resolve().parents[1];out=root/'build/stream-expansion'
baseline=out/'baseline-client';baseline.mkdir(exist_ok=True)
with tarfile.open(out/'baseline.tar.gz') as archive:
    for member in archive.getmembers():
        parts=Path(member.name).parts
        if len(parts)<3 or parts[0]!='custom-firmware' or parts[1] not in ('client','include','tests'):continue
        if not member.isfile() or not member.name.endswith(('.c','.h','.S')):continue
        target=baseline/Path(*parts[1:]);target.parent.mkdir(parents=True,exist_ok=True)
        target.write_bytes(archive.extractfile(member).read())
results={}
for backend in ('c','asm'):
    for profile in ('standard','sfa2'):
        samples={}
        for name,tree in [('baseline',baseline),('current',root)]:
            elf=out/(name+'-'+backend+'-'+profile+'.elf')
            flags=['-mmcu=atmega644','-Os','-std=gnu99','-flto','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
                   '-I'+str(tree/'client'),'-I'+str(tree/'include')]
            if profile=='sfa2':flags+=['-finline-limit=2','-mcall-prologues','-Wl,--relax']
            sources=[tree/'client/un_minimal_avr.S'] if backend=='asm' else [tree/'client/un_minimal.c',tree/'src/un_wire.c']
            # The codec is unchanged; the initial snapshot stores src/ separately.
            if backend=='c' and name=='baseline':
                with tarfile.open(out/'baseline.tar.gz') as archive:
                    p=tree/'src/un_wire.c';p.parent.mkdir(exist_ok=True)
                    p.write_bytes(archive.extractfile('custom-firmware/src/un_wire.c').read())
            subprocess.run(['avr-gcc',*flags,*map(str,sources),str(tree/'tests/avr_minimal_probe.c'),'-o',str(elf)],check=True)
            values=subprocess.check_output(['avr-size',str(elf)],text=True).splitlines()[-1].split()
            binary=elf.with_suffix('.bin');subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(elf),str(binary)],check=True)
            samples[name]=dict(flash=int(values[0])+int(values[1]),sram=int(values[1])+int(values[2]),sha256=hashlib.sha256(binary.read_bytes()).hexdigest())
        assert samples['current']['flash']<=samples['baseline']['flash'],samples
        assert samples['current']['sram']==samples['baseline']['sram'],samples
        results[backend+'_'+profile]=samples
        print('PASS default',backend,profile,'flash/SRAM preserved:',samples['current']['flash'],samples['current']['sram'])
(out/'default-client-compatibility.json').write_text(json.dumps(dict(passed=True,results=results),indent=2)+'\n')
