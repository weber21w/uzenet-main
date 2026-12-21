"""Execute the production BL5 byte adapter against fragmented API fixtures."""
from pathlib import Path
import subprocess,re,json,os,sys
root=Path(__file__).resolve().parents[1];out=root/'build/bl5'
color256='--color-256' in sys.argv
if color256:out=out/'color-256'
out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
elf=base+'/'+out.relative_to(root).as_posix()+'/file-test.elf'
source=(root/'foreground.S').read_text();sections=[]
for name in ('BootFsAvailable','BootFsSpiSpeed'):
    start=source.index('.section .text.'+name+',');end=source.index('.section ',start+1)
    sections.append(source[start:end])
# Exercise the exact comparison instructions exhaustively using mutable RAM
# bytes; the production LPM/hard-address entry is also tested by MockBoot and
# by CUzeBox's actual resident image.
check=sections[0].replace('BootFsAvailable','BootFsAvailableTest').replace('.Lbl_available','.Lbl_test_available')
check=check.replace('lo8(0xf002)','lo8(test_signature)').replace('hi8(0xf002)','hi8(test_signature)').replace('lpm ','ld ')
(out/'boot-kernels.S').write_text('#include <avr/io.h>\n'+'\n'.join(sections+[check]))
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-std=gnu99',
 '-DF_CPU=28636360UL','-DGAUNTLET_BL5=1','-DGAUNTLET_COLOR_WORDS='+str(int(color256)),'-I'+base+'/../../kernel',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Wl,--section-start=.mockboot=0xf000',
 '-Wl,--undefined=MockBoot','-Wl,--undefined=MockInit','-Wl,--undefined=MockRead','-Wl,--undefined=MockNext',
 '-Wl,--undefined=MockReset','-Wl,--undefined=MockRoot','-Wl,--undefined=MockSelect','-Wl,--undefined=MockCluster',
 base+'/tests/bl5_file_test.c',base+'/tests/bl5_mock.S',base+'/bootfs.c',base+'/bootfs-io.S',base+'/'+out.relative_to(root).as_posix()+'/boot-kernels.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
 '-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u\\n", (unsigned char)passed, (unsigned short)failure'],
 text=True,capture_output=True,timeout=90)
(out/'file-test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0\b',p.stdout),p.stdout+p.stderr
guard=out/'pack-guard';guard.mkdir(exist_ok=True)
(guard/'probe.bin').write_bytes(bytes([255])*61441)
env=dict(os.environ,GAUNTLET_ALLOW_OVERSIZE='1')
for bl5 in (1,0):
    (guard/'.bl5-config').write_text(str(bl5)+'\n')
    target=guard/f'probe-{bl5}.uze';target.unlink(missing_ok=True)
    pack=subprocess.run([sys.executable,str(root/'tools/make_support.py'),'pack',str(guard/'probe.bin'),str(target),'Gauntlet'],env=env,text=True,capture_output=True)
    assert (pack.returncode!=0 and not target.exists()) if bl5 else (pack.returncode==0 and target.stat().st_size==61441+512),pack.stderr
report=dict(passed=True,cartridge='GAUNT256.UZE' if color256 else 'GAUNT128.UZE',other_cartridge_ignored=True,
 read_seek_cases=12530,signature_cases=66560,spi_setup_cases=65536,fragmented_backend=True,high_cluster_bits=True,
 bundle_directory_advance=True,sector_cache_invalidation=True,aligned_buffer_alias=True,
 eof_and_null_reads=True,internal_uppercase_names=True,errors_restore_spi_clock=True,boot_section_protected=True,
 scope='Production byte adapter on AVR with fixed-address synthetic BL5 API; not a bootloader FAT implementation test')
(out/'file-test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
