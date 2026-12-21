"""AVR backing-tile restoration equivalence and exact row/stamp call trace."""
from pathlib import Path
import argparse,subprocess,re,json
parser=argparse.ArgumentParser()
parser.add_argument('--default',dest='optimized',action='store_true',help='Check selected-row reads; otherwise check TAS read order.')
args=parser.parse_args()
root=Path(__file__).resolve().parents[1];out=root/('build/restore-reads/unit' if args.optimized else 'build/restore-part')
out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text();start=source.index('.section .text.LevelRestorePart,')
end=source.index('.section ',start+1);(out/'kernel.S').write_text(source[start:end])
relative=out.relative_to(root).as_posix();elf=base+'/'+relative+'/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-DGAUNTLET_TAS_COMPAT='+str(int(not args.optimized)),
 '-DGAUNTLET_RESTORE_SKIP_TEST='+str(int(args.optimized)),
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/restore_part_test.c',base+'/'+relative+'/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
 '-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases'],
 text=True,capture_output=True,timeout=90)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
count=16384 if args.optimized else 129024
assert re.search(rf'RESULT 1 0 {count}\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,tas_compat=not args.optimized,cases=count,all_coordinate_bytes=not args.optimized,all_redraw_masks=True,
 all_mask_bytes_at_y255=True,zero_mask_still_reads=not args.optimized,y255_second_row_is_256=True,
 exact_selected_row_and_tile_trace=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
